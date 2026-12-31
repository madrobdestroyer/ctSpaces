#include "BackupEngine.h"
#include "RestoreIoPath.h"
#include "version.h"
#include "ClientNotes.h"
#include "FirefoxPreferences.h"
#include "NotesMarkdown.h"

#include <aclapi.h>
#include <windows.h>
#include <winioctl.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
namespace {

unsigned checks = 0;

void Require(bool condition, const char *description) {
  if (!condition)
    throw std::runtime_error(description);
  ++checks;
  std::cout << "PASS " << description << '\n';
}

struct Handle {
  HANDLE value = INVALID_HANDLE_VALUE;
  ~Handle() {
    if (value != INVALID_HANDLE_VALUE && value != nullptr)
      CloseHandle(value);
  }
};

struct LocalMemory {
  HLOCAL value = nullptr;
  ~LocalMemory() {
    if (value)
      LocalFree(value);
  }
};

std::vector<BYTE> CurrentUser() {
  Handle token;
  Require(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.value),
          "Read the current Windows user token");
  DWORD length = 0;
  GetTokenInformation(token.value, TokenUser, nullptr, 0, &length);
  Require(length > 0, "Measure the current user SID");
  std::vector<BYTE> data(length);
  Require(GetTokenInformation(token.value, TokenUser, data.data(), length,
                              &length),
          "Read the current user SID");
  return data;
}

class DenyFixtureAccess {
public:
  DenyFixtureAccess(const fs::path &path, PSID sid, DWORD access)
      : path_(path.native()) {
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const DWORD saved =
        GetNamedSecurityInfoW(path_.data(), SE_FILE_OBJECT,
                             DACL_SECURITY_INFORMATION, nullptr, nullptr,
                             &original_, nullptr, &descriptor);
    originalDescriptor_.value = descriptor;
    Require(saved == ERROR_SUCCESS && original_,
            "Read the private fixture's original discretionary ACL");
    EXPLICIT_ACCESSW entry{};
    entry.grfAccessPermissions = access;
    entry.grfAccessMode = DENY_ACCESS;
    entry.grfInheritance = NO_INHERITANCE;
    BuildTrusteeWithSidW(&entry.Trustee, sid);
    PACL changed = nullptr;
    const DWORD prepared = SetEntriesInAclW(1, &entry, original_, &changed);
    LocalMemory newAcl{changed};
    Require(prepared == ERROR_SUCCESS && changed,
            "Prepare a non-inheriting permission denial on the exact fixture");
    Require(SetNamedSecurityInfoW(
                path_.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                nullptr, nullptr, changed, nullptr) == ERROR_SUCCESS,
            "Deny the selected right on the independent test object");
    changed_ = true;
  }

  DenyFixtureAccess(const DenyFixtureAccess &) = delete;
  DenyFixtureAccess &operator=(const DenyFixtureAccess &) = delete;

  void Restore() {
    if (!changed_)
      return;
    Require(ResetAcl() == ERROR_SUCCESS, "Restore the fixture's original ACL");
  }

  ~DenyFixtureAccess() {
    if (changed_)
      ResetAcl();
  }

private:
  DWORD ResetAcl() {
    const DWORD status = SetNamedSecurityInfoW(
        path_.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
        nullptr, nullptr, original_, nullptr);
    if (status == ERROR_SUCCESS)
      changed_ = false;
    return status;
  }

  std::wstring path_;
  PACL original_ = nullptr;
  LocalMemory originalDescriptor_;
  bool changed_ = false;
};

void Put(const fs::path &path, const std::string &bytes) {
  fs::create_directories(path.parent_path());
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  stream << bytes;
  stream.close();
  Require(static_cast<bool>(stream), "Write a private plain-text fixture");
}

std::string Read(const fs::path &path) {
  std::ifstream stream(path, std::ios::binary);
  Require(static_cast<bool>(stream), "Read the exact private fixture bytes");
  return {std::istreambuf_iterator<char>(stream), {}};
}

void ProveAccessDenied(const fs::path &path, DWORD access, bool directory) {
  Handle denied{CreateFileW(
      path.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
      nullptr, OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0),
      nullptr)};
  const DWORD error = GetLastError();
  Require(denied.value == INVALID_HANDLE_VALUE && error == ERROR_ACCESS_DENIED,
          "Windows independently denies the exact required access");
}

std::size_t Entries(const fs::path &folder) {
  return static_cast<std::size_t>(std::distance(fs::directory_iterator(folder), {}));
}

CtBackup::Result BackUp(const fs::path &sites, const fs::path &destination) {
  CtBackup::BackupOptions selection;
  selection.selectedClientNames = std::vector<std::wstring>{L"Alpha"};
  return CtBackup::CreateValidated7zBackup(sites, destination,
                                           CTSPACES_VERSION_TEXT, nullptr,
                                           nullptr, selection);
}

void CheckPreflight(const fs::path &sites, const fs::path &destination,
                    const char *scenario, bool before) {
  const auto result = CtBackup::ValidateBackupDestination(sites, destination);
  std::cout << "BACKUP_PERMISSION " << scenario
            << " preflightAccepted=" << result.ok() << " code=0x" << std::hex
            << static_cast<unsigned long>(result.code) << std::dec << '\n';
  const bool expected =
      before ? result.ok()
             : result.code == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) &&
                   !result.details.empty();
  Require(expected, before ? "Reproduce unwriteable backup accepted by preflight"
                           : "Preflight refuses denied access with a reason");
}

void Cases(const fs::path &root, bool before) {
  auto user = CurrentUser();
  const auto sid = reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
  const auto sites = root / L"data/Sites";
  const auto note = sites / L"Alpha/fixture.txt";
  Put(note, "baseline evidence");

  const auto readOnlyFolder = root / L"browse-only";
  const auto newArchive = readOnlyFolder / L"new.7z";
  fs::create_directory(readOnlyFolder);
  Require(CtBackup::ValidateBackupDestination(sites, newArchive).ok(),
          "Unoccupied output in an ordinary writable folder passes preflight");
  {
    DenyFixtureAccess noCreate(readOnlyFolder, sid, FILE_ADD_FILE);
    Require(fs::is_directory(readOnlyFolder) && Entries(readOnlyFolder) == 0,
            "The folder is still browsable and empty");
    ProveAccessDenied(readOnlyFolder, FILE_ADD_FILE, true);
    CheckPreflight(sites, newArchive, "folder", before);
    const auto failed = BackUp(sites, newArchive);
    Require(!failed.ok() && Entries(readOnlyFolder) == 0 &&
                Read(note) == "baseline evidence",
            "The real denied backup fails without temporary litter or source changes");
    noCreate.Restore();
  }
  Require(BackUp(sites, newArchive).ok(),
          "Restoring normal folder permissions permits a verified backup");

  const auto replaceFolder = root / L"replace";
  const auto previous = replaceFolder / L"prior.7z";
  fs::create_directory(replaceFolder);
  Require(BackUp(sites, previous).ok(), "Create a real verified prior destination");
  const std::string previousBytes = Read(previous);
  Put(note, "new content for replacement");
  {
    DenyFixtureAccess noDeleteChild(replaceFolder, sid, FILE_DELETE_CHILD);
    DenyFixtureAccess noDeleteFile(previous, sid, DELETE);
    const DWORD attributes = GetFileAttributesW(previous.c_str());
    Require(attributes != INVALID_FILE_ATTRIBUTES &&
                !(attributes & FILE_ATTRIBUTE_READONLY),
            "An ACL restriction is independent of the read-only flag");
    ProveAccessDenied(previous, DELETE, false);
    CheckPreflight(sites, previous, "existing-file", before);
    const auto failed = BackUp(sites, previous);
    Require(!failed.ok() && Read(previous) == previousBytes &&
                Entries(replaceFolder) == 1 &&
                Read(note) == "new content for replacement",
            "The denied replacement preserves the previous archive and input");
    noDeleteFile.Restore();
    noDeleteChild.Restore();
  }
  Require(CtBackup::ValidateBackupDestination(sites, previous).ok() &&
              BackUp(sites, previous).ok() && Read(previous) != previousBytes,
          "The same earlier destination works after restoring permissions");
  CtBackup::StagedRestore staged;
  Require(CtBackup::StageValidated7zRestore(previous, root / L"verified", nullptr,
                                            nullptr, staged).ok() &&
              staged.profileCount == 1 &&
              Read(staged.payloadDir / L"Alpha/fixture.txt") ==
                  "new content for replacement",
          "The successful retry stages the exact selected new data");
}

constexpr std::array roundLabels{
    "unicode-normalization-peers", "empty-explicit-client-only",
    "zero-byte-between-binary-peers", "all-client-uneven-layout",
    "selected-client-order-isolation", "republish-removes-stale-subtree",
    "exact-name-shared-prefix", "empty-live-recovery", "large-member-with-tail",
    "portable-copy-renamed"};

void RoundBackup(const fs::path &sites, const fs::path &archive,
                 std::optional<std::vector<std::wstring>> selected) {
  CtBackup::BackupOptions options;
  options.selectedClientNames = std::move(selected);
  Require(CtBackup::ValidateBackupDestination(sites, archive).ok(),
          "The ordinary archive destination passes preflight");
  const auto result = CtBackup::CreateValidated7zBackup(
      sites, archive, CTSPACES_VERSION_TEXT, nullptr, nullptr, options);
  if (!result.ok() || !result.details.empty())
    std::wcerr << L"Backup result: " << result.details << L'\n';
  Require(result.ok() && result.details.empty(),
          "The production writer verifies and publishes the archive cleanly");
  Require(Entries(archive.parent_path()) == 1,
          "No temporary output is left beside the published archive");
}

CtBackup::StagedRestore RoundStage(const fs::path &archive, const fs::path &stage,
                                   unsigned long long profiles) {
  CtBackup::StagedRestore staged;
  const auto result =
      CtBackup::StageValidated7zRestore(archive, stage, nullptr, nullptr, staged);
  if (!result.ok())
    std::wcerr << L"Staging result: " << result.details << L'\n';
  Require(result.ok() && staged.validation && staged.profileCount == profiles &&
              Entries(staged.payloadDir) == profiles,
          "The restore validator seals exactly the expected number of clients");
  return staged;
}

void RoundCase(const fs::path &root, unsigned round) {
  const auto sites = root / L"data/Sites";
  const auto archive = root / L"out/backup.7z";
  const auto stage = root / L"stage";
  const auto alpha = std::vector<std::wstring>{L"Alpha"};
  fs::create_directory(archive.parent_path());
  std::cout << "BACKUP_ROUND_CASE " << roundLabels[round - 1] << '\n';

  switch (round) {
  case 1: {
    const fs::path composed = L"Alpha/Caf\u00e9.txt";
    const fs::path decomposed = L"Alpha/Cafe\u0301.txt";
    Put(sites / composed, "precomposed spelling");
    Put(sites / decomposed, "combining character spelling");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Entries(staged.payloadDir / L"Alpha") == 2 &&
                Read(staged.payloadDir / composed) == "precomposed spelling" &&
                Read(staged.payloadDir / decomposed) == "combining character spelling",
            "Canonically equivalent Unicode filenames remain distinct with exact bytes");
    break;
  }
  case 2: {
    fs::create_directories(sites / L"Alpha/empty/deeper");
    fs::create_directories(sites / L"Alpha/another");
    Put(sites / L"Beta/not-selected.txt", "unselected regular file");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Entries(staged.payloadDir / L"Alpha") == 2 &&
                fs::is_empty(staged.payloadDir / L"Alpha/empty/deeper") &&
                fs::is_empty(staged.payloadDir / L"Alpha/another"),
            "An explicitly selected client with only empty directories restores its full tree");
    break;
  }
  case 3: {
    const std::string first{"A\x00\xff", 3};
    const std::string last{"\x80\x00Z", 3};
    Put(sites / L"Alpha/a/state.dat", first);
    Put(sites / L"Alpha/b/state.dat", "");
    Put(sites / L"Alpha/c/state.dat", last);
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/a/state.dat") == first &&
                Read(staged.payloadDir / L"Alpha/b/state.dat").empty() &&
                Read(staged.payloadDir / L"Alpha/c/state.dat") == last,
            "An empty member stays separate between binary members with the same basename");
    break;
  }
  case 4: {
    Put(sites / L"Alpha/state.txt", "alpha state");
    Put(sites / L"Beta/Browsers/chrome/Profile/state.txt", "beta state");
    fs::create_directories(sites / L"Gamma/empty");
    RoundBackup(sites, archive, std::nullopt);
    const auto staged = RoundStage(archive, stage, 3);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "alpha state" &&
                Read(staged.payloadDir / L"Beta/Browsers/chrome/Profile/state.txt") == "beta state" &&
                fs::is_empty(staged.payloadDir / L"Gamma/empty"),
            "All-client backup preserves each client's distinct directory shape and data");
    break;
  }
  case 5: {
    Put(sites / L"Alpha/state.txt", "first client");
    Put(sites / L"Beta/state.txt", "omitted middle client");
    Put(sites / L"Gamma/state.txt", "third client");
    RoundBackup(sites, archive, std::vector<std::wstring>{L"Gamma", L"Alpha"});
    const auto staged = RoundStage(archive, stage, 2);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "first client" &&
                Read(staged.payloadDir / L"Gamma/state.txt") == "third client" &&
                !fs::exists(staged.payloadDir / L"Beta"),
            "A reverse-ordered nonadjacent selection restores only the chosen clients");
    break;
  }
  case 6: {
    const auto removed = sites / L"Alpha/former/old.txt";
    Put(removed, "first generation");
    Put(sites / L"Alpha/unchanged.txt", "same content");
    RoundBackup(sites, archive, alpha);
    const auto old = RoundStage(archive, root / L"first", 1);
    Require(Read(old.payloadDir / L"Alpha/former/old.txt") == "first generation",
            "The original archive contains the former subtree");
    Require(fs::remove(removed) && fs::remove(removed.parent_path()),
            "Remove the exact test-owned obsolete file and its empty directory");
    Put(sites / L"Alpha/current/new.txt", "second generation");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(!fs::exists(staged.payloadDir / L"Alpha/former") &&
                Read(staged.payloadDir / L"Alpha/current/new.txt") == "second generation" &&
                Read(staged.payloadDir / L"Alpha/unchanged.txt") == "same content",
            "Replacing a backup drops the entire obsolete subtree and retains the current one");
    break;
  }
  case 7: {
    Put(sites / L"Alpha/state.txt", "exact client");
    Put(sites / L"Alpha 2/state.txt", "other client");
    Put(sites / L"Alpha Research/state.txt", "another other client");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "exact client" &&
                !fs::exists(staged.payloadDir / L"Alpha 2") &&
                !fs::exists(staged.payloadDir / L"Alpha Research"),
            "Selecting a client does not include similarly named clients with its prefix");
    break;
  }
  case 8: {
    Put(sites / L"Alpha/state.txt", "restored state");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    const auto live = root / L"live/Sites";
    const auto recovery = root / L"live/recovery";
    fs::create_directories(live);
    bool recovered = false;
    const auto result =
        CtBackup::CommitStagedRestore(staged, live, recovery, nullptr, nullptr, &recovered);
    Require(result.ok() && result.details.empty() && recovered &&
                fs::is_directory(recovery) && fs::is_empty(recovery) &&
                !fs::exists(stage) && Read(live / L"Alpha/state.txt") == "restored state",
            "Restore retains an existing empty Sites as recovery and installs the verified payload");
    break;
  }
  case 9: {
    std::string payload(256 * 1024 + 17, '\0');
    for (std::size_t index = 0; index < payload.size(); ++index)
      payload[index] = static_cast<char>((index * 37 + index / 256) & 0xff);
    Put(sites / L"Alpha/a-leading.txt", "before");
    Put(sites / L"Alpha/b-payload.bin", payload);
    Put(sites / L"Alpha/c-trailing.txt", "after");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/a-leading.txt") == "before" &&
                Read(staged.payloadDir / L"Alpha/b-payload.bin") == payload &&
                Read(staged.payloadDir / L"Alpha/c-trailing.txt") == "after",
            "The full binary member round trips across block boundaries without affecting neighbor files");
    break;
  }
  case 10: {
    Put(sites / L"Alpha/state.txt", "portable backup state");
    RoundBackup(sites, archive, alpha);
    const auto relocated = root / L"Imported backups/Client's November backup.7z";
    fs::create_directory(relocated.parent_path());
    const auto publishedBytes = Read(archive);
    Require(fs::copy_file(archive, relocated), "Copy the ordinary backup into a different named folder");
    Put(sites / L"Alpha/state.txt", "source changed after copying");
    const auto staged = RoundStage(relocated, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "portable backup state" &&
                Read(relocated) == publishedBytes && Read(archive) == publishedBytes &&
                Read(sites / L"Alpha/state.txt") == "source changed after copying",
            "Restore reads the portable archive by its new name while leaving both archives and current source exact");
    break;
  }
  }
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK,
          "The published archive remains CRC-valid after the round");
}

constexpr std::array roundWLabels{
    "unreadable-valid-archive-retry", "read-only-archive-restores",
    "browse-only-archive-folder-restores", "recovery-folder-acl-retry",
    "mixed-case-archive-extension", "replace-with-fewer-clients-recovery",
    "separate-live-recovery-parents", "independent-stages-distinct-generations",
    "metadata-only-open-archive-reader", "manifest-reconciles-version-selection"};

void RestoreUnreadableArchive(const fs::path &root, const fs::path &archive,
                              bool expectOldDiagnostic) {
  const auto bytes = Read(archive);
  const auto refusedStage = root / L"refused";
  auto user = CurrentUser();
  const auto sid = reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
  {
    DenyFixtureAccess noRead(archive, sid, FILE_READ_DATA);
    Require(fs::is_regular_file(archive), "The denied backup remains a visible ordinary archive");
    ProveAccessDenied(archive, FILE_READ_DATA, false);
    CtBackup::StagedRestore staged;
    const auto result = CtBackup::StageValidated7zRestore(archive, refusedStage, nullptr, nullptr, staged);
    const bool damaged = result.details.find(L"damaged") != std::wstring::npos;
    const bool permission = result.details.find(L"permission") != std::wstring::npos;
    std::cout << "RESTORE_SOURCE_PERMISSION code=0x" << std::hex
              << static_cast<unsigned long>(result.code) << std::dec
              << " damaged=" << damaged << " permission=" << permission << '\n';
    Require(result.code == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) &&
                !staged.validation && staged.stagingRoot.empty() && !fs::exists(refusedStage),
            "Read refusal leaves no sealed output or temporary stage");
    Require(expectOldDiagnostic ? (damaged && !permission) : (permission && !damaged),
            expectOldDiagnostic ? "Reproduce a valid unreadable archive described as damaged"
                                : "Report the Windows read permission failure accurately");
    noRead.Restore();
  }
  const auto staged = RoundStage(archive, root / L"retry", 1);
  Require(Read(staged.payloadDir / L"Alpha/state.txt") == "available after retry" && Read(archive) == bytes,
          "Restoring read permission allows the same exact archive to be staged");
}

void RoundWCase(const fs::path &root, unsigned round, bool expectOldDiagnostic = false) {
  const auto sites = root / L"data/Sites";
  const auto output = root / L"out";
  const auto archive = output / (round == 5 ? L"Client backup.7Z" : L"backup.7z");
  const auto stage = root / L"stage";
  const auto alpha = std::vector<std::wstring>{L"Alpha"};
  fs::create_directory(output);
  std::cout << "BACKUP_ROUND_W_CASE " << roundWLabels[round - 1] << '\n';
  Put(sites / L"Alpha/state.txt", round == 1 ? "available after retry" : "incoming client state");
  if (round == 6 || round == 10)
    Put(sites / L"Bravo/state.txt", "different client state");
  if (round == 10)
    Put(sites / L"Charlie/state.txt", "excluded third client state");
  const auto selected = (round == 6 || round == 10)
      ? std::vector<std::wstring>{L"Alpha", L"Bravo"} : alpha;
  RoundBackup(sites, archive, selected);

  switch (round) {
  case 1:
    RestoreUnreadableArchive(root, archive, expectOldDiagnostic);
    break;
  case 2: {
    const auto bytes = Read(archive);
    const DWORD attributes = GetFileAttributesW(archive.c_str());
    Require(attributes != INVALID_FILE_ATTRIBUTES &&
                SetFileAttributesW(archive.c_str(), attributes | FILE_ATTRIBUTE_READONLY),
            "Mark the verified private archive read-only as in an immutable backup copy");
    const auto staged = RoundStage(archive, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state" &&
                (GetFileAttributesW(archive.c_str()) & FILE_ATTRIBUTE_READONLY) && Read(archive) == bytes,
            "Restore reads a read-only archive and preserves its attributes and bytes");
    Require(SetFileAttributesW(archive.c_str(), attributes), "Restore the archive fixture's original attributes");
    break;
  }
  case 3: {
    auto user = CurrentUser();
    const auto sid = reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
    DenyFixtureAccess noCreate(output, sid, FILE_ADD_FILE);
    ProveAccessDenied(output, FILE_ADD_FILE, true);
    const auto staged = RoundStage(archive, stage, 1);
    Require(Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state" && Entries(output) == 1,
            "Restoring needs no write access beside the archived input");
    noCreate.Restore();
    break;
  }
  case 4: {
    const auto staged = RoundStage(archive, stage, 1);
    const auto live = root / L"live/Sites";
    const auto recovery = root / L"recovery/previous";
    Put(live / L"Prior/state.txt", "old live bytes");
    fs::create_directory(recovery.parent_path());
    auto user = CurrentUser();
    const auto sid = reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
    bool moved = true;
    {
      DenyFixtureAccess noRecovery(recovery.parent_path(), sid, FILE_ADD_FILE);
      ProveAccessDenied(recovery.parent_path(), FILE_ADD_FILE, true);
      const auto refused = CtBackup::CommitStagedRestore(staged, live, recovery, nullptr, nullptr, &moved);
      Require(refused.code == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) && !moved &&
                  !fs::exists(recovery) && Read(live / L"Prior/state.txt") == "old live bytes" &&
                  Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state",
              "A recovery folder permission refusal leaves live and sealed data in their original locations");
      noRecovery.Restore();
    }
    const auto committed = CtBackup::CommitStagedRestore(staged, live, recovery, nullptr, nullptr, &moved);
    Require(committed.ok() && committed.details.empty() && moved && !fs::exists(stage) &&
                Read(live / L"Alpha/state.txt") == "incoming client state" &&
                Read(recovery / L"Prior/state.txt") == "old live bytes",
            "The same verified stage can be committed after restoring write permissions");
    break;
  }
  case 5: {
    const auto staged = RoundStage(archive, stage, 1);
    Require(fs::directory_iterator(output)->path().filename() == L"Client backup.7Z" &&
                Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state",
            "Backup and restore accept an uppercase extension without changing the chosen filename");
    break;
  }
  case 6: {
    const auto original = RoundStage(archive, root / L"first", 2);
    Require(Read(original.payloadDir / L"Bravo/state.txt") == "different client state",
            "The earlier backup really contains the client that will now be omitted");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    const auto live = root / L"live/Sites";
    const auto recovery = root / L"live/previous";
    Put(live / L"Bravo/state.txt", "current omitted client bytes");
    const auto committed = CtBackup::CommitStagedRestore(staged, live, recovery);
    Require(committed.ok() && committed.details.empty() && !fs::exists(live / L"Bravo") &&
                Read(live / L"Alpha/state.txt") == "incoming client state" &&
                Read(recovery / L"Bravo/state.txt") == "current omitted client bytes" &&
                Read(original.payloadDir / L"Bravo/state.txt") == "different client state",
            "A replacement backup with fewer clients preserves the omitted live client in recovery");
    break;
  }
  case 7: {
    const auto staged = RoundStage(archive, stage, 1);
    const auto live = root / L"current/Sites";
    const auto recovery = root / L"keep/previous";
    Put(live / L"Prior/state.txt", "old live bytes");
    Put(live.parent_path() / L"beside.txt", "live sibling evidence");
    Put(recovery.parent_path() / L"beside.txt", "recovery sibling evidence");
    const auto committed = CtBackup::CommitStagedRestore(staged, live, recovery);
    Require(committed.ok() && committed.details.empty() && !fs::exists(stage) &&
                Read(live / L"Alpha/state.txt") == "incoming client state" &&
                Read(recovery / L"Prior/state.txt") == "old live bytes" &&
                Read(live.parent_path() / L"beside.txt") == "live sibling evidence" &&
                Read(recovery.parent_path() / L"beside.txt") == "recovery sibling evidence" &&
                Entries(live.parent_path()) == 2 && Entries(recovery.parent_path()) == 2,
            "A restore across separate parent folders preserves distinct sibling files and leaves no guards");
    break;
  }
  case 8: {
    const auto first = RoundStage(archive, root / L"first", 1);
    const auto firstArchive = Read(archive);
    const auto secondArchive = root / L"new/backup.7z";
    fs::create_directory(secondArchive.parent_path());
    Put(sites / L"Alpha/state.txt", "newer generation state");
    RoundBackup(sites, secondArchive, alpha);
    const auto second = RoundStage(secondArchive, stage, 1);
    const auto live = root / L"live/Sites";
    Put(live / L"Prior/state.txt", "previous live state");
    const auto committed = CtBackup::CommitStagedRestore(second, live, root / L"live/previous");
    Require(committed.ok() && committed.details.empty() &&
                Read(live / L"Alpha/state.txt") == "newer generation state" &&
                Read(first.payloadDir / L"Alpha/state.txt") == "incoming client state" && Read(archive) == firstArchive &&
                _7zTest7z(secondArchive.c_str(), nullptr, nullptr) == S_OK,
            "Committing the newer distinct archive leaves the earlier independent stage and archive intact");
    break;
  }
  case 9: {
    Handle reader{CreateFileW(archive.c_str(), FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    Require(reader.value != INVALID_HANDLE_VALUE, "Hold a compatible metadata-only archive reader");
    const auto staged = RoundStage(archive, stage, 1);
    BY_HANDLE_FILE_INFORMATION info{};
    Require(GetFileInformationByHandle(reader.value, &info) &&
                Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state",
            "Restore stages exact content while a compatible metadata-only reader remains valid");
    break;
  }
  case 10: {
    const auto staged = RoundStage(archive, stage, 2);
    const auto manifest = Read(staged.stagingRoot / L"ctSpacesBackup.manifest");
    Require(manifest.starts_with("format=ctSpaces-backup\nformatVersion=1\nappVersion=" CTSPACES_VERSION_TEXT "\n") &&
                manifest.find("\ncreatedUtc=") != std::string::npos &&
                manifest.ends_with("\nprofileCount=2\npayload=Sites\n") &&
                Read(staged.payloadDir / L"Alpha/state.txt") == "incoming client state" &&
                Read(staged.payloadDir / L"Bravo/state.txt") == "different client state" &&
                !fs::exists(staged.payloadDir / L"Charlie"),
            "The committed manifest format and selected client count match the exact restorable archive");
    break;
  }
  }
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK,
          "The round leaves its primary archive independently CRC-valid");
}

#include "BackupRestoreRoundXCases.inl"
#include "BackupRestoreRoundYCases.inl"
#include "BackupRestoreRoundZCases.inl"
#include "BackupRestoreEdgeCases.inl"
#include "NotebookBackupWorkflows.inl"
#include "PairedClientRestore.inl"
#include "RestoreChainCases.inl"

unsigned RoundNumber(std::wstring_view option, std::wstring_view prefix) {
  if (!option.starts_with(prefix))
    return 0;
  option.remove_prefix(prefix.size());
  if (option == L"10")
    return 10;
  if (option.size() == 1 && option.front() >= L'1' && option.front() <= L'9')
    return static_cast<unsigned>(option.front() - L'0');
  return 0;
}

void RequireSafeRoot(const fs::path &root) {
  const auto expected = fs::current_path() / L"build";
  const auto relative = root.lexically_relative(expected);
  Require(root == root.lexically_normal() && !relative.empty() &&
              relative != L"." &&
              std::none_of(relative.begin(), relative.end(),
                           [](const fs::path &part) { return part == L".."; }),
          "Use a new fixture below the assigned workspace sandbox");
  const fs::path marker = fs::current_path() / L"tests/BackupDestinationPermissionsTests.vcxproj";
  Require(fs::is_regular_file(marker), "Run this fixture at its project workspace root");
  for (auto parent = root.parent_path();; parent = parent.parent_path()) {
    const DWORD attributes = GetFileAttributesW(parent.c_str());
    Require(attributes != INVALID_FILE_ATTRIBUTES &&
                (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !(attributes & FILE_ATTRIBUTE_REPARSE_POINT),
            "The fixture ancestor is a real ordinary directory");
    if (parent == parent.root_path())
      break;
  }
  Require(fs::create_directory(root), "Create a fresh isolated fixture root");
}

} // namespace

int wmain(int argc, wchar_t **argv) {
  const auto option = argc == 3 ? std::wstring_view(argv[1]) : std::wstring_view{};
  const unsigned round = RoundNumber(option, L"--round-");
  const unsigned roundW = RoundNumber(option, L"--round-w-");
  const unsigned roundX = RoundNumber(option, L"--round-x-");
  const unsigned roundY = RoundNumber(option, L"--round-y-");
  const unsigned roundZ = RoundNumber(option, L"--round-z-");
  const unsigned edge = RoundNumber(option, L"--backup-edge-");
  const unsigned workflow = RoundNumber(option, L"--notebook-backup-");
  const unsigned chain = RoundNumber(option, L"--restore-chain-");
  const bool chainPilot = option==L"--restore-chain-pilot";
  const unsigned pair = RoundNumber(option, L"--paired-restore-");
  const bool pilot = option == L"--paired-restore-pilot";
  const bool restoreAclBefore = option == L"--restore-input-acl-before";
  const bool sourceLockBefore = option == L"--backup-source-lock-before";
  if (!round && !roundW && !roundX && !roundY && !roundZ && !edge && !workflow && !chain && !chainPilot && !pair && !pilot && !restoreAclBefore && !sourceLockBefore &&
      option != L"--before" && option != L"--after") {
    std::cerr << "Use --before, --after, --round-N, --round-w-N, --round-x-N, --round-y-N, --round-z-N, --backup-edge-N, --notebook-backup-N, --paired-restore-N, --restore-chain-N, "
                 "--restore-input-acl-before, or --backup-source-lock-before with an unused private fixture path.\n";
    return 2;
  }
  try {
    const auto root = fs::absolute(fs::path(argv[2]));
    RequireSafeRoot(root);
    _7zSetHInstance(GetModuleHandleW(nullptr));
    if (chain || chainPilot) {
      RestoreChain(root,chain);
      std::cout << "Restore chain: " << checks << " checks, 0 failures.\n";
    } else if (pair || pilot) {
      PairedClientRestore(root,pair);
      std::cout << "Paired restore: " << checks << " checks, 0 failures.\n";
    } else if (workflow) {
      NotebookBackupWorkflow(root, workflow);
      std::cout << "Notebook backup: " << checks << " checks, 0 failures.\n";
    } else if (edge) {
      BackupEdgeCase(root, edge);
      std::cout << "Backup edge: " << checks << " checks; 1 private case; 0 failures.\n";
    } else if (roundZ) {
      RoundZCase(root, roundZ);
      std::cout << "Backup round Z: " << checks << " checks; 1 private case; 0 failures.\n";
    } else if (roundY) {
      RoundYCase(root, roundY);
      std::cout << "Backup round Y: " << checks << " checks; 1 private case; 0 failures.\n";
    } else if (roundX || sourceLockBefore) {
      RoundXCase(root, sourceLockBefore ? 1 : roundX, sourceLockBefore);
      std::cout << "Backup round X: " << checks << " checks; 1 private case; 0 failures.\n";
    } else if (roundW || restoreAclBefore) {
      RoundWCase(root, restoreAclBefore ? 1 : roundW, restoreAclBefore);
      std::cout << "Backup round W: " << checks << " checks; 1 private case; 0 failures.\n";
    } else if (round) {
      RoundCase(root, round);
      std::cout << "Backup round: " << checks << " checks; 1 private case; 0 failures.\n";
    } else {
      Cases(root, option == L"--before");
      std::cout << "Backup destination permissions: " << checks
                << " checks; 2 private cases; 0 failures.\n";
    }
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
}
