// Part of ctSpaces.cpp. The verified new application acts as its own short-lived
// installer. No scripts, elevated process, arbitrary destinations or services.
namespace launcher_update {
using ctspaces_update::Offer;
using ctspaces_update::Bytes;
constexpr std::wstring_view StagePrefix = L".ctSpaces-update-";
constexpr std::wstring_view ApplyPrefix = L"--ctspaces-apply=";
constexpr std::wstring_view FinishPrefix = L"--ctspaces-finish=";

static bool ValidId(std::wstring_view id) {
  return id.size() == 32 && id.find_first_not_of(L"0123456789abcdef") == id.npos;
}

static std::wstring MakeId() {
  GUID guid{};
  if (FAILED(CoCreateGuid(&guid))) return {};
  std::wstring id;
  for (auto b : std::as_bytes(std::span{&guid, 1}))
    id += std::format(L"{:02x}", std::to_integer<unsigned>(b));
  return id;
}

static fs::path StagePath(const std::wstring &id) {
  if (!ValidId(id)) return {};
  return g_sDataDir / (std::wstring(StagePrefix) + id + L".exe");
}

static bool ExactPath(const fs::path &a, const fs::path &b) {
  return !a.empty() && !b.empty() && _wcsicmp(a.c_str(), b.c_str()) == 0;
}

static bool InstalledHere(const fs::path &running) {
  std::wstring error;
  return !g_bQaInstance && ExactPath(running, g_sDataDir / L"ctSpaces.exe") &&
         ValidateInstalledExecutablePath(running, false, error);
}

// Keep all parent directories from being redirected during publication.
class DirectoryLocks {
  std::vector<std::unique_ptr<ScopedKernelHandle>> handles_;
public:
  bool Acquire() {
    if (!g_sDataDir.is_absolute() || g_sDataDir.root_name().native().size() != 2) return false;
    auto path = g_sDataDir.root_path();
    for (const auto &name : g_sDataDir.relative_path()) {
      if (name.empty() || name == L"." || name == L"..") return false;
      path /= name;
      auto lock = std::make_unique<ScopedKernelHandle>(CreateFileW(
          path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
      BY_HANDLE_FILE_INFORMATION info{};
      if (!*lock || !GetFileInformationByHandle(lock->get(), &info) ||
          (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) !=
              FILE_ATTRIBUTE_DIRECTORY) return false;
      handles_.push_back(std::move(lock));
    }
    return !handles_.empty();
  }
};

static HANDLE LockFileForCheck(const fs::path &path, bool forRemoval = false) {
  return CreateFileW(path.c_str(), GENERIC_READ | (forRemoval ? DELETE : 0),
                     FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                     FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
}

static bool Regular(HANDLE file, SafeRegularFileSignature &signature) {
  BY_HANDLE_FILE_INFORMATION info{};
  return GetFileInformationByHandle(file, &info) && info.nNumberOfLinks == 1 &&
         ReadSafeRegularFileSignature(file, signature);
}

static bool VerifyFile(HANDLE file, const Offer &expected) {
  SafeRegularFileSignature signature{};
  if (!Regular(file, signature) || signature.fileSizeHigh ||
      signature.fileSizeLow != expected.exeBytes || expected.exeBytes > ctspaces_update::MaxApplication)
    return false;
  Bytes b(expected.exeBytes);
  DWORD got = 0;
  return ReadFile(file, b.data(), expected.exeBytes, &got, nullptr) && got == expected.exeBytes &&
         ctspaces_update::MatchesApplication(b, expected);
}

static bool RemoveStage(const std::wstring &id, const Offer &offer) {
  if (!ValidId(id)) return false;
  ScopedKernelHandle file(LockFileForCheck(StagePath(id), true));
  if (!file || !VerifyFile(file.get(), offer)) return false;
  FILE_DISPOSITION_INFO disposition{TRUE};
  return SetFileInformationByHandle(file.get(), FileDispositionInfo, &disposition,
                                    sizeof(disposition)) != FALSE;
}

static bool WriteStage(const fs::path &path, const Bytes &bytes) {
  InstallerStageLease stage;
  stage.file = CreateFileW(path.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_WRITE_THROUGH, nullptr);
  if (stage.file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  if (!WriteFile(stage.file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
      written != bytes.size() || !FlushFileBuffers(stage.file)) return false;
  stage.published = true;
  return true;
}

static std::string NarrowAscii(std::wstring_view value) {
  std::string result;
  result.reserve(value.size());
  for (auto ch : value) {
    if (ch > 127) return {};
    result.push_back(static_cast<char>(ch));
  }
  return result;
}

static bool ParseProof(std::wstring_view text, Offer &offer) {
  if (text.empty() || text.size() > 384 ||
      text.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-.:") != text.npos)
    return false;
  return ctspaces_update::Authenticate(NarrowAscii(text), offer);
}

static HANDLE StartProcess(const fs::path &executable, const std::wstring &options) {
  std::wstring command = L"\"" + executable.wstring() + L"\" " + options;
  STARTUPINFOW start{sizeof(STARTUPINFOW)};
  PROCESS_INFORMATION child{};
  if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                      g_sDataDir.c_str(), &start, &child)) return nullptr;
  CloseHandle(child.hThread);
  return child.hProcess;
}

static std::wstring EventName(const std::wstring &id) {
  return L"Local\\ctSpaces-update-" + id;
}

// Parent keeps the single-instance mutex and a read-only, non-delete-sharing
// handle until the child has verified its own image and opened the parent.
static bool HandOff(const Offer &expected, const Bytes &bytes) {
  Offer offer;
  DirectoryLocks locks;
  const auto here = GetCurrentExecutablePath();
  if (!ctspaces_update::Authenticate(expected.receipt, offer) ||
      !ctspaces_update::Newer(offer.version, CTSPACES_VERSION_TEXT) ||
      !ctspaces_update::MatchesApplication(bytes, offer) || !locks.Acquire() ||
      !InstalledHere(here) || GetExeVersion(here) != CTSPACES_VERSION_WTEXT) return false;
  const auto id = MakeId();
  if (!ValidId(id)) return false;
  const auto stage = StagePath(id);
  const auto event = EventName(id);
  ScopedKernelHandle ready(CreateEventW(nullptr, TRUE, FALSE, event.c_str()));
  if (!ready || GetLastError() == ERROR_ALREADY_EXISTS) return false;
  ScopedKernelHandle proceed(CreateEventW(nullptr, TRUE, FALSE, (event + L"-go").c_str()));
  if (!proceed || GetLastError() == ERROR_ALREADY_EXISTS) return false;
  if (!WriteStage(stage, bytes)) return false;
  bool accepted = false;
  {
    ScopedKernelHandle file(LockFileForCheck(stage));
    if (file && VerifyFile(file.get(), offer) && GetExeVersion(stage) == offer.DisplayVersion()) {
      const std::wstring proof(offer.receipt.begin(), offer.receipt.end());
      const auto parameters = std::format(L"{}{}.{}", ApplyPrefix, GetCurrentProcessId(), proof);
      ScopedKernelHandle helper(StartProcess(stage, parameters));
      if (helper) {
        HANDLE handles[] = {ready.get(), helper.get()};
        accepted = WaitForMultipleObjects(2, handles, FALSE, 30000) == WAIT_OBJECT_0 &&
                   SetEvent(proceed.get());
      }
    }
  }
  if (!accepted) RemoveStage(id, offer);
  return accepted;
}

// After both processes agree, take over the existing mutex, publish with the
// normal checked installer and relaunch only a verified new or unchanged file.
static int Apply(const fs::path &running, std::wstring_view value, const wchar_t *mutexName) {
  const auto dot = value.find(L'.');
  if (dot == value.npos || !dot || dot > 10 ||
      value.substr(0, dot).find_first_not_of(L"0123456789") != value.npos) return 1;
  const auto number = std::stoull(std::wstring(value.substr(0, dot)));
  if (!number || number > MAXDWORD || number == GetCurrentProcessId()) return 1;
  const auto pid = static_cast<DWORD>(number);
  Offer offer;
  if (!ParseProof(value.substr(dot + 1), offer) || offer.version != CTSPACES_VERSION_TEXT) return 1;
  const auto name = running.filename().wstring();
  if (!name.starts_with(StagePrefix) || name.size() != StagePrefix.size() + 36) return 1;
  const auto id = name.substr(StagePrefix.size(), 32);
  DirectoryLocks locks;
  if (!ValidId(id) || !ExactPath(StagePath(id), running) || !locks.Acquire()) return 1;
  const auto installed = g_sDataDir / L"ctSpaces.exe";
  ScopedKernelHandle source(LockFileForCheck(running));
  ScopedKernelHandle parent(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
  fs::path parentPath;
  if (!source || !VerifyFile(source.get(), offer) || GetExeVersion(running) != offer.DisplayVersion() ||
      !parent || !GetProcessImagePath(pid, parentPath) || !InstalledHere(parentPath)) return 1;
  const auto previous = GetExeVersion(installed);
  if (!ctspaces_update::Newer(offer.version, NarrowAscii(previous))) return 1;
  SafeRegularFileSignature before{};
  {
    ScopedKernelHandle original(LockFileForCheck(installed));
    if (!original || !Regular(original.get(), before)) return 1;
  }
  const auto event = EventName(id);
  ScopedKernelHandle ready(OpenEventW(EVENT_MODIFY_STATE, FALSE, event.c_str()));
  ScopedKernelHandle proceed(OpenEventW(SYNCHRONIZE, FALSE, (event + L"-go").c_str()));
  ScopedKernelHandle mutex(OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, mutexName));
  if (!ready || !proceed || !mutex || !SetEvent(ready.get()) ||
      WaitForSingleObject(proceed.get(), 35000) != WAIT_OBJECT_0 ||
      WaitForSingleObject(parent.get(), 30000) != WAIT_OBJECT_0) return 1;
  const DWORD acquired = WaitForSingleObject(mutex.get(), 10000);
  if (acquired != WAIT_OBJECT_0 && acquired != WAIT_ABANDONED) return 1;
  struct ReleaseGuard {
    HANDLE handle;
    ~ReleaseGuard() { ReleaseMutex(handle); }
  } guard{mutex.get()};
  auto isOriginal = [&] {
    ScopedKernelHandle original(LockFileForCheck(installed));
    SafeRegularFileSignature now{};
    return original && Regular(original.get(), now) && SameSafeRegularFileSignature(before, now);
  };
  std::wstring error;
  if (isOriginal()) CopyFileWithRetry(running, installed, &error);
  ScopedKernelHandle published(LockFileForCheck(installed));
  const bool updated = published && VerifyFile(published.get(), offer) &&
                       GetExeVersion(installed) == offer.DisplayVersion();
  if (!updated && (!published || !isOriginal())) {
    MessageBoxW(nullptr, L"The installed copy changed during the update. Please reopen ctSpaces "
                         L"from a trusted copy.", L"Update stopped", MB_OK | MB_ICONERROR);
    return 1;
  }
  if (!updated)
    MessageBoxW(nullptr, L"Windows could not replace ctSpaces. Your previous version will reopen. "
                         L"Try again from Help when the file is available.",
                L"Update stopped", MB_OK | MB_ICONWARNING);
  const std::wstring proof(offer.receipt.begin(), offer.receipt.end());
  auto args = std::format(L"{}{}.{} --wait-for-pid={}", FinishPrefix, id, proof, GetCurrentProcessId());
  ScopedKernelHandle app(StartProcess(installed, args));
  if (app && WaitForSingleObject(app.get(), 0) == WAIT_TIMEOUT) return updated ? 0 : 1;
  MessageBoxW(nullptr, L"Windows could not reopen the launcher. Please open ctSpaces from your "
                       L"usual shortcut.", L"Restart ctSpaces", MB_OK | MB_ICONWARNING);
  return 1;
}

static void Finish(const fs::path &here, std::wstring_view value) {
  const auto proof = value.substr(0, value.find(L' '));
  if (proof.size() <= 33 || proof[32] != L'.') return;
  std::wstring id(proof.substr(0, 32));
  Offer offer;
  DirectoryLocks locks;
  if (ValidId(id) && ParseProof(proof.substr(33), offer) && locks.Acquire() && InstalledHere(here))
    RemoveStage(id, offer);
}

static std::optional<int> Startup(const fs::path &here, std::wstring &args, const wchar_t *mutexName) {
  const bool applying = args.starts_with(ApplyPrefix);
  const bool finishing = args.starts_with(FinishPrefix);
  if (!applying && !finishing) return std::nullopt;
  try {
    PWSTR local = nullptr;
    const auto status = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    struct FreeFolder { PWSTR path; ~FreeFolder() { CoTaskMemFree(path); } } folder{local};
    if (FAILED(status) || !local || !*local) return 1;
    g_sDataDir = fs::path(local) / L"InfinitySys" / L"ctSpaces";
    if (applying) return Apply(here, std::wstring_view(args).substr(ApplyPrefix.size()), mutexName);
    Finish(here, std::wstring_view(args).substr(FinishPrefix.size()));
  } catch (...) {
    if (applying) return 1;
  }
  args.clear();
  return std::nullopt;
}
} // namespace launcher_update
