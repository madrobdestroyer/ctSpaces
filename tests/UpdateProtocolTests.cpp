// In-memory model of the update handoff. The application protocol is included
// directly below. The test has no real file, process, mutex, dialog or network I/O.
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <format>
#include <iostream>
#include <memory>
#include <optional>
#include "../UpdateService.h"
#include "../version.h"
namespace fs = std::filesystem;
using ctspaces_update::Bytes;
using ctspaces_update::Offer;
static unsigned checks;
static void Verify(bool ok, const char *name) {
  if (!ok) {
    std::cerr << "FAIL after " << checks << " checks: " << name << '\n';
    std::exit(1);
  }
  ++checks;
}

// Synthetic tokens, never valid in the application.
static const Offer approved{CTSPACES_VERSION_TEXT, 12, {}, 4, {}, "test-proof:1"};
static const Bytes sample{5, 4, 3, 2};
static const std::wstring nextVersion = CTSPACES_VERSION_WTEXT;
static const std::wstring priorVersion = L"0.0.0.1";
static std::wstring installedVersion;
static std::string currentText;
static std::wstring currentWide;
static constexpr wchar_t mockFolder[] = L"Q:\\sample";
static fs::path g_sDataDir = fs::path(mockFolder) / L"InfinitySys" / L"ctSpaces";
static const auto target = g_sDataDir / L"ctSpaces.exe";
static const std::wstring expectedId(32, L'0');
static const auto staged = g_sDataDir / (L".ctSpaces-update-" + expectedId + L".exe");
static bool g_bQaInstance;
static bool hasStage, childRole, replaced, wrongTarget, parentClosed;
static std::wstring launchOptions;
static unsigned copies, starts, messages;
enum class Fault {
  None, Ancestor, Link, PathChanged, Parent, MissingKey, Busy, NoEvent, NoMutex,
  WrongVersion, Digest, MissingStage, ChildExit, Copy, Ready, Rename, DifferentFile
};
static Fault fault;

namespace ctspaces_update {
bool Authenticate(std::string_view text, Offer &offer) noexcept {
  if (text != approved.receipt || fault == Fault::MissingKey) return false;
  offer = approved;
  return true;
}
bool MatchesApplication(std::span<const unsigned char> b, const Offer &offer) noexcept {
  return offer.receipt == approved.receipt && b.size() == sample.size() &&
         std::equal(sample.begin(), sample.end(), b.begin());
}
bool Newer(std::string_view next, std::string_view prior) noexcept {
  return next == approved.version && prior == "0.0.0.1";
}
}

enum Object : uintptr_t { Parent = 1, Mutex, Event, Process, Folder, Exe, Stage, Thread, Proceed };
static HANDLE Fake(Object kind) { return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(kind)); }
struct ScopedKernelHandle {
  HANDLE h;
  explicit ScopedKernelHandle(HANDLE handle) : h(handle) {}
  HANDLE get() const { return h; }
  explicit operator bool() const { return h && h != INVALID_HANDLE_VALUE; }
};
struct InstallerStageLease {
  HANDLE file = INVALID_HANDLE_VALUE;
  bool published = false;
  ~InstallerStageLease() { if (file == Fake(Stage) && !published) hasStage = false; }
};
struct SafeRegularFileSignature { DWORD fileSizeHigh{}, fileSizeLow{}, identity{}; };
static bool ReadSafeRegularFileSignature(HANDLE file, SafeRegularFileSignature &out) {
  if (file != Fake(Exe) && file != Fake(Stage)) return false;
  out = {0, 4, replaced || (parentClosed && fault == Fault::DifferentFile) ? 8u : 7u};
  return true;
}
static bool SameSafeRegularFileSignature(const SafeRegularFileSignature &a,
                                         const SafeRegularFileSignature &b) {
  return a.identity == b.identity;
}
static bool ValidateInstalledExecutablePath(const fs::path &p, bool, std::wstring &) {
  return p == target && fault != Fault::PathChanged;
}
static fs::path GetCurrentExecutablePath() { return childRole ? staged : target; }
static std::wstring GetExeVersion(const fs::path &p) {
  if (p == target) return installedVersion;
  return p == staged && fault != Fault::WrongVersion ? nextVersion : L"";
}
static bool GetProcessImagePath(DWORD pid, fs::path &p) {
  p = fault == Fault::Parent ? g_sDataDir / L"other.exe" : target;
  return pid == 100;
}
static bool CopyFileWithRetry(const fs::path &from, const fs::path &to, std::wstring *) {
  Verify(parentClosed && from == staged && to == target && childRole, "constrained installation");
  ++copies;
  if (fault == Fault::Copy) return false;
  replaced = true;
  installedVersion = nextVersion;
  return true;
}

static HANDLE FileMock(LPCWSTR path, DWORD access, DWORD share, void *, DWORD mode,
                       DWORD flags, HANDLE) {
  const fs::path p(path);
  Verify((flags & FILE_FLAG_OPEN_REPARSE_POINT) != 0, "inspect links directly");
  if (flags & FILE_FLAG_BACKUP_SEMANTICS) {
    Verify(!(share & FILE_SHARE_DELETE), "directory remains locked");
    return Fake(Folder);
  }
  if (p == target && mode == OPEN_EXISTING && access == GENERIC_READ) return Fake(Exe);
  if (p != staged) { wrongTarget = true; return INVALID_HANDLE_VALUE; }
  if (mode == CREATE_NEW && !hasStage && fault != Fault::Busy) {
    Verify(access == (GENERIC_WRITE | DELETE) && !share, "exclusive creation");
    hasStage = true;
    return Fake(Stage);
  }
  if (mode == OPEN_EXISTING && hasStage && fault != Fault::MissingStage) return Fake(Stage);
  return INVALID_HANDLE_VALUE;
}
static BOOL InfoMock(HANDLE h, BY_HANDLE_FILE_INFORMATION *info) {
  info->nNumberOfLinks = (fault == Fault::Link && h == Fake(Stage)) ? 2u : 1u;
  if (h == Fake(Folder))
    info->dwFileAttributes = FILE_ATTRIBUTE_DIRECTORY |
        (fault == Fault::Ancestor ? FILE_ATTRIBUTE_REPARSE_POINT : 0);
  return TRUE;
}
static BOOL WriteMock(HANDLE h, const void *data, DWORD count, DWORD *written, OVERLAPPED *) {
  Verify(h == Fake(Stage) && count == sample.size() &&
         !std::memcmp(data, sample.data(), count), "only approved bytes");
  *written = count;
  return TRUE;
}
static BOOL ReadMock(HANDLE h, void *out, DWORD count, DWORD *got, OVERLAPPED *) {
  if (count != sample.size() || (h != Fake(Exe) && h != Fake(Stage))) return FALSE;
  std::memcpy(out, sample.data(), count);
  if (fault == Fault::Digest || (h == Fake(Exe) && (!replaced || fault == Fault::Rename)))
    static_cast<unsigned char *>(out)[0] ^= 1;
  *got = count;
  return TRUE;
}
static BOOL RemoveMock(HANDLE h, FILE_INFO_BY_HANDLE_CLASS what, void *record, DWORD size) {
  Verify(h == Fake(Stage) && what == FileDispositionInfo && size == sizeof(FILE_DISPOSITION_INFO) &&
         static_cast<FILE_DISPOSITION_INFO *>(record)->DeleteFile, "remove only checked stage handle");
  hasStage = false;
  return TRUE;
}
static BOOL ProcessMock(LPCWSTR path, LPWSTR line, void *, void *, BOOL inherit, DWORD flags,
                        void *, LPCWSTR dir, STARTUPINFOW *, PROCESS_INFORMATION *info) {
  Verify(!inherit && !flags && fs::path(dir) == g_sDataDir && path == (childRole ? target : staged),
         "exact application target");
  ++starts;
  const std::wstring quoted = L"\"" + std::wstring(path) + L"\" ";
  Verify(std::wstring_view(line).starts_with(quoted), "quoted application name");
  launchOptions = line + quoted.size();
  info->hProcess = Fake(Process);
  info->hThread = Fake(Thread);
  return TRUE;
}
static DWORD WaitMock(HANDLE h, DWORD) {
  if (h == Fake(Parent)) parentClosed = true;
  if (h == Fake(Process)) return WAIT_TIMEOUT;
  return WAIT_OBJECT_0;
}
static HANDLE OpenSignalMock(DWORD, BOOL, LPCWSTR name) {
  if (fault == Fault::NoEvent) return nullptr;
  return Fake(std::wstring_view(name).ends_with(L"-go") ? Proceed : Event);
}
static HRESULT FolderMock(PWSTR *p) { *p = const_cast<PWSTR>(mockFolder); return S_OK; }

#undef CTSPACES_VERSION_TEXT
#undef CTSPACES_VERSION_WTEXT
#define CTSPACES_VERSION_TEXT currentText
#define CTSPACES_VERSION_WTEXT currentWide
#define CoCreateGuid(ptr) (*(ptr) = GUID{}, S_OK)
#define CreateFileW FileMock
#define GetFileInformationByHandle InfoMock
#define ReadFile ReadMock
#define WriteFile WriteMock
#define FlushFileBuffers(h) ((h) == Fake(Stage))
#define SetFileInformationByHandle RemoveMock
#define CreateProcessW ProcessMock
#define CloseHandle(h) ((void)(h))
#define GetLastError() ((DWORD)ERROR_SUCCESS)
#define CreateEventW(...) (Fake(Event))
#define OpenEventW OpenSignalMock
#define OpenMutexW(a,b,name) ((void)(name), fault == Fault::NoMutex ? nullptr : Fake(Mutex))
#define OpenProcess(...) Fake(Parent)
#define GetCurrentProcessId() (childRole ? 200u : 100u)
#define SetEvent(h) ((void)(h), fault != Fault::Ready)
#define ReleaseMutex(h) ((void)(h))
#define WaitForMultipleObjects(n,list,a,ms) ((void)(list),fault == Fault::ChildExit ? 1u : WAIT_OBJECT_0)
#define WaitForSingleObject WaitMock
#define MessageBoxW(...) (++messages)
#define SHGetKnownFolderPath(a,b,c,d) FolderMock(d)
#define CoTaskMemFree(p) ((void)(p))
#include "../UpdateInstaller.inl"

static void Role(bool child) {
  childRole = child;
  currentText = child ? approved.version : "0.0.0.1";
  currentWide = child ? nextVersion : priorVersion;
}

static void Reset(Fault f = Fault::None) {
  fault = f;
  installedVersion = priorVersion;
  launchOptions.clear();
  g_bQaInstance = hasStage = replaced = wrongTarget = parentClosed = false;
  copies = starts = messages = 0;
  Role(false);
}

int main() {
  using namespace launcher_update;
  Reset();
  Verify(ValidId(expectedId) && !ValidId(L"..") && !ValidId(std::wstring(32, '/')), "restricted update name");
  Verify(StagePath(L"..").empty() && StagePath(expectedId) == staged, "name within app folder");
  Offer out;
  Verify(!ParseProof(L"test-proof:1 launchOptions", out) && !ParseProof(L"../", out) &&
         !ParseProof(L"test-proof:2", out), "strict proof syntax");
  const wchar_t *guard = L"test";
  for (const auto value : {L"0.test-proof:1", L"invalid", L"9999999999.test-proof:1",
                           L"100.test-proof:1 --extra", L"-1.test-proof:1", L"1.test-proof:2"}) {
    Verify(Apply(staged, value, guard) == 1 && !copies && !starts, "reject invalid call");
  }
  Verify(!HandOff(approved, Bytes{0}) && !starts && !hasStage, "changed download cannot stage");
  for (auto f : {Fault::Ancestor, Fault::Link, Fault::PathChanged, Fault::MissingKey, Fault::Busy,
                 Fault::WrongVersion, Fault::Digest, Fault::MissingStage, Fault::Ready, Fault::ChildExit}) {
    Reset(f);
    Verify(!HandOff(approved, sample) && !copies && !wrongTarget, "parent rejects unsafe handoff");
    if (f == Fault::Link || f == Fault::Digest)
      Verify(hasStage, "do not remove unverified data");
  }
  for (auto f : {Fault::Ancestor, Fault::Link, Fault::PathChanged, Fault::MissingKey, Fault::Parent,
                 Fault::NoEvent, Fault::NoMutex, Fault::WrongVersion, Fault::Digest,
                 Fault::MissingStage, Fault::Ready, Fault::DifferentFile}) {
    Reset(f);
    Role(true);
    hasStage = true;
    Verify(Apply(staged, L"100.test-proof:1", guard) == 1 && !copies && !starts && !wrongTarget,
           "helper fails closed");
  }
  Reset();
  Role(true);
  hasStage = true;
  installedVersion = nextVersion;
  Verify(Apply(staged, L"100.test-proof:1", guard) == 1 && !copies, "no downgrade or replay");
  Verify(Apply(target, L"100.test-proof:1", guard) == 1 && !copies, "helper location bound");
  Reset(Fault::Copy);
  Role(true);
  hasStage = true;
  Verify(Apply(staged, L"100.test-proof:1", guard) == 1 && copies == 1 && !replaced && starts == 1 &&
         messages == 1, "failed publication reopens unchanged original");
  Reset(Fault::Rename);
  Role(true);
  hasStage = true;
  Verify(Apply(staged, L"100.test-proof:1", guard) == 1 && copies == 1 && !starts && messages == 1,
         "changed publication cannot launch");
  Reset();
  Verify(HandOff(approved, sample) && launchOptions == L"--ctspaces-apply=100.test-proof:1" &&
         starts == 1 && !copies && hasStage, "offer to helper");
  Role(true);
  auto applyCommand = launchOptions;
  const auto applied = Startup(staged, applyCommand, guard);
  Verify(applied && *applied == 0 && parentClosed && replaced && copies == 1 &&
         starts == 2 && !wrongTarget, "accepted handshake");
  Verify(launchOptions == L"--ctspaces-finish=" + expectedId + L".test-proof:1 --wait-for-pid=200",
         "reopening waits for helper");
  Finish(target, expectedId + L".test-proof:2");
  Verify(hasStage, "foreign receipt cannot clean stage");
  fault = Fault::Link;
  Finish(target, expectedId + L".test-proof:1");
  Verify(hasStage, "linked file cannot be removed");
  fault = Fault::None;
  auto finishCommand = launchOptions;
  const auto finished = Startup(target, finishCommand, guard);
  Verify(!finished && finishCommand.empty() && !hasStage && !wrongTarget,
         "only signed stage removed, no client arguments forwarded");
  std::wstring client = L"--client \"--ctspaces-apply=100.test-proof:1\"";
  auto initial = client;
  Verify(!Startup(target, client, guard) && client == initial, "leave client arguments alone");
  std::cout << "PASS " << checks << " in-memory update handoff checks\n";
  return 0;
}
