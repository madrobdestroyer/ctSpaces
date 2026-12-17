#include "../ConfigPersistence.h"
#include "../BrowserTitle.h"
#include "../ClientPreferenceEncoding.h"
#include "../ClientShortcutName.h"
#include "../FirefoxPreferences.h"
#include "../NotesMarkdown.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <latch>
#include <stdexcept>
#include <exception>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using config_persistence::ConfigFileState;
using config_persistence::DirectChildDirectoryState;
using config_persistence::IniMutation;

namespace {

void Expect(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}

class TemporaryDirectory {
public:
  TemporaryDirectory() {
    wchar_t tempPath[MAX_PATH]{};
    const DWORD length = GetTempPathW(MAX_PATH, tempPath);
    if (length == 0 || length >= MAX_PATH)
      throw std::runtime_error("GetTempPathW failed");

    for (unsigned attempt = 0; attempt < 64; ++attempt) {
      path_ = fs::path(tempPath) /
              (L"ctSpaces-config-test-" +
               std::to_wstring(GetCurrentProcessId()) + L"-" +
               std::to_wstring(GetTickCount64()) + L"-" +
               std::to_wstring(attempt));
      if (CreateDirectoryW(path_.c_str(), nullptr))
        return;
      if (GetLastError() != ERROR_ALREADY_EXISTS)
        break;
    }
    throw std::runtime_error("Could not create a unique test directory");
  }

  ~TemporaryDirectory() {
    if(std::uncaught_exceptions()) {
      std::wcerr<<L"Failed configuration fixture retained: "<<path_<<L'\n';return;
    }
    std::error_code cleanupError;
    fs::remove_all(path_, cleanupError);
  }

  const fs::path &path() const { return path_; }

private:
  fs::path path_;
};

class ScopedHandle {
public:
  explicit ScopedHandle(HANDLE handle) : handle_(handle) {}
  ~ScopedHandle() {
    if (handle_ != INVALID_HANDLE_VALUE)
      CloseHandle(handle_);
  }

  ScopedHandle(const ScopedHandle &) = delete;
  ScopedHandle &operator=(const ScopedHandle &) = delete;

  bool valid() const { return handle_ != INVALID_HANDLE_VALUE; }

private:
  HANDLE handle_ = INVALID_HANDLE_VALUE;
};

void WriteBytes(const fs::path &path, const std::string &contents) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  Expect(static_cast<bool>(output), "Could not create test input");
  output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  output.flush();
  Expect(static_cast<bool>(output), "Could not flush test input");
}

std::string ReadBytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  if(!input)throw std::runtime_error("Could not read test output: "+path.string()+" (Windows error "+std::to_string(GetLastError())+")");
  return std::string(std::istreambuf_iterator<char>(input),
                     std::istreambuf_iterator<char>());
}

bool HasUtf16LeBom(const std::string &contents) {
  return contents.size() >= 2 &&
         static_cast<unsigned char>(contents[0]) == 0xFF &&
         static_cast<unsigned char>(contents[1]) == 0xFE;
}

void ExpectUtf16LeIni(const fs::path &path) {
  const std::string contents = ReadBytes(path);
  Expect(HasUtf16LeBom(contents),
         "The committed configuration is missing its UTF-16LE signature");
  Expect((contents.size() % sizeof(wchar_t)) == 0,
         "The committed UTF-16LE configuration has a partial code unit");
}

std::wstring ReadIniValue(const fs::path &path, const wchar_t *section,
                          const wchar_t *key,
                          const wchar_t *fallback = L"<missing>") {
  wchar_t buffer[512]{};
  GetPrivateProfileStringW(section, key, fallback, buffer,
                           static_cast<DWORD>(std::size(buffer)),
                           path.c_str());
  return buffer;
}

void ExpectNoStagingFiles(const fs::path &directory) {
  for (const auto &entry : fs::directory_iterator(directory)) {
    const std::wstring name = entry.path().filename().wstring();
    Expect(name.find(L".ctspaces-") == std::wstring::npos && !name.starts_with(L"~"),
           "A staged configuration file was leaked");
  }
}

void TestSuccessfulAtomicSectionReplacement() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"config.ini";
  WriteBytes(config,
             "; keep this compatibility data\r\n"
             "[user]\r\n"
             "theme=2\r\n\r\n"
             "[unknown_plugin]\r\n"
             "opaque=keep-me\r\n\r\n"
             "[pinned]\r\n"
             "count=2\r\n"
             "client0=Alpha\r\n"
             "client1=Beta\r\n");

  std::wstring details;
  const bool updated = config_persistence::ApplyIniMutationsAtomically(
      config,
      {{L"pinned", std::nullopt, std::nullopt},
       {L"pinned", std::wstring(L"count"), std::wstring(L"1")},
       {L"pinned", std::wstring(L"client0"), std::wstring(L"Gamma")}},
      &details);
  if (!updated)
    std::wcerr << L"Atomic update detail: " << details << L'\n';
  Expect(updated, "Atomic INI update failed unexpectedly");
  Expect(ReadIniValue(config, L"pinned", L"count") == L"1",
         "Pinned count was not replaced");
  Expect(ReadIniValue(config, L"pinned", L"client0") == L"Gamma",
         "Pinned client was not replaced");
  Expect(ReadIniValue(config, L"pinned", L"client1") == L"<missing>",
         "A stale pinned key survived section replacement");
  Expect(ReadIniValue(config, L"unknown_plugin", L"opaque") == L"keep-me",
         "An unrelated INI section was not preserved");
  Expect(ReadIniValue(config, L"user", L"theme") == L"2",
         "A legacy user key was not preserved");
  ExpectUtf16LeIni(config);
  ExpectNoStagingFiles(temporary.path());
}

void TestUnicodeRoundTripAndAnsiMigration() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"unicode-config.ini";
  WriteBytes(config,
             "; original ANSI configuration\r\n"
             "[unknown_plugin]\r\n"
             "opaque=keep-me\r\n");
  Expect(!HasUtf16LeBom(ReadBytes(config)),
         "The ANSI migration fixture unexpectedly has a Unicode signature");

  const std::wstring unicodeClient =
      L"Client-\u65E5\u672C-\U0001F680";
  std::wstring details;
  const bool updated = config_persistence::ApplyIniMutationsAtomically(
      config,
      {{L"pinned", std::nullopt, std::nullopt},
       {L"pinned", std::wstring(L"count"), std::wstring(L"1")},
       {L"pinned", std::wstring(L"client0"), unicodeClient}},
      &details);
  if (!updated)
    std::wcerr << L"Unicode migration detail: " << details << L'\n';
  Expect(updated, "An ANSI config could not be migrated and updated");
  ExpectUtf16LeIni(config);
  Expect(ReadIniValue(config, L"pinned", L"client0") == unicodeClient,
         "A non-ACP client name did not round-trip through config.ini");
  Expect(ReadIniValue(config, L"unknown_plugin", L"opaque") == L"keep-me",
         "ANSI migration lost an unrelated configuration value");

  Expect(config_persistence::ApplyIniMutationsAtomically(
             config,
             {{L"user", std::wstring(L"client_title_first"),
               std::wstring(L"1")}},
             &details),
         "An existing UTF-16LE config could not be updated again");
  ExpectUtf16LeIni(config);
  Expect(ReadIniValue(config, L"pinned", L"client0") == unicodeClient,
         "A later config update corrupted the Unicode client name");
  Expect(ReadIniValue(config, L"user", L"client_title_first") == L"1",
         "The later UTF-16LE config update stored the wrong value");
  ExpectNoStagingFiles(temporary.path());
}

void TestMalformedUtf16IsRejectedBeforeMutation() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"malformed-unicode.ini";
  std::string original("\xFF\xFE", 2);
  original.append("\x5B\x00\x78", 3);
  WriteBytes(config, original);

  bool callbackRan = false;
  std::wstring details;
  const bool updated = config_persistence::MutateIniFileAtomically(
      config,
      [&callbackRan](const fs::path &, std::wstring &) {
        callbackRan = true;
        return true;
      },
      &details);
  Expect(!updated, "A partial UTF-16 code unit was accepted");
  Expect(!callbackRan, "Mutation ran against malformed UTF-16 input");
  Expect(details.find(L"partial code unit") != std::wstring::npos,
         "Malformed UTF-16 rejection detail was lost");
  Expect(ReadBytes(config) == original,
         "Malformed UTF-16 rejection changed the original bytes");

  const fs::path nullConfig = temporary.path() / L"nul-unicode.ini";
  const std::string embeddedNull("\xFF\xFE\x5B\x00\x00\x00\x5D\x00", 8);
  WriteBytes(nullConfig, embeddedNull);
  callbackRan = false;
  details.clear();
  Expect(!config_persistence::MutateIniFileAtomically(
             nullConfig,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "Embedded UTF-16 null input was accepted");
  Expect(!callbackRan, "Mutation ran against embedded UTF-16 null input");
  Expect(ReadBytes(nullConfig) == embeddedNull,
         "Embedded-null rejection changed the original bytes");
  ExpectNoStagingFiles(temporary.path());
}

void TestUtf8BomMigrationPreservesUnicodeSections() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"utf8-config.ini";
  std::string original("\xEF\xBB\xBF", 3);
  original += "[unknown_plugin]\r\nname=caf";
  original.append("\xC3\xA9", 2);
  original += "\r\n";
  WriteBytes(config, original);

  std::wstring details;
  const bool updated = config_persistence::ApplyIniMutationsAtomically(
      config,
      {{L"user", std::wstring(L"browser"), std::wstring(L"firefox")}},
      &details);
  if (!updated)
    std::wcerr << L"UTF-8 migration detail: " << details << L'\n';
  Expect(updated, "A BOM-marked UTF-8 config could not be migrated");
  ExpectUtf16LeIni(config);
  Expect(ReadIniValue(config, L"unknown_plugin", L"name") ==
             L"caf\u00E9",
         "UTF-8 migration corrupted or hid the first Unicode section");
  Expect(ReadIniValue(config, L"user", L"browser") == L"firefox",
         "The requested mutation was lost during UTF-8 migration");
  ExpectNoStagingFiles(temporary.path());
}

void TestMalformedUtf8AndUtf32AreRejected() {
  TemporaryDirectory temporary;
  const fs::path utf8Config = temporary.path() / L"invalid-utf8.ini";
  std::string invalidUtf8("\xEF\xBB\xBF", 3);
  invalidUtf8 += "[user]\r\nname=";
  invalidUtf8.push_back(static_cast<char>(0xC3));
  WriteBytes(utf8Config, invalidUtf8);

  bool callbackRan = false;
  std::wstring details;
  Expect(!config_persistence::MutateIniFileAtomically(
             utf8Config,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "Malformed BOM-marked UTF-8 was accepted");
  Expect(!callbackRan, "Mutation ran against malformed UTF-8 input");
  Expect(ReadBytes(utf8Config) == invalidUtf8,
         "Malformed UTF-8 rejection changed the original bytes");

  const fs::path utf32Config = temporary.path() / L"utf32.ini";
  const std::string utf32Le("\xFF\xFE\x00\x00[\x00\x00\x00", 8);
  WriteBytes(utf32Config, utf32Le);
  callbackRan = false;
  details.clear();
  Expect(!config_persistence::MutateIniFileAtomically(
             utf32Config,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "UTF-32 input was accepted as UTF-16");
  Expect(!callbackRan, "Mutation ran against unsupported UTF-32 input");
  Expect(ReadBytes(utf32Config) == utf32Le,
         "UTF-32 rejection changed the original bytes");
  ExpectNoStagingFiles(temporary.path());
}

void TestUtf32BigEndianIsRejectedWithoutMutation() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"utf32-big-endian.ini";
  const std::string original("\x00\x00\xFE\xFF\x00\x00\x00\x5B", 8);
  WriteBytes(config, original);

  bool callbackRan = false;
  std::wstring details;
  Expect(!config_persistence::MutateIniFileAtomically(
             config,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "Big-endian UTF-32 input was accepted");
  Expect(!callbackRan, "Mutation ran against big-endian UTF-32 input");
  Expect(details.find(L"unsupported UTF-32 text") != std::wstring::npos,
         "Big-endian UTF-32 rejection detail was lost");
  Expect(ReadBytes(config) == original,
         "Big-endian UTF-32 rejection changed the original bytes");
  ExpectNoStagingFiles(temporary.path());
}

void TestEmbeddedNullTextInputsAreRejectedWithoutMutation() {
  TemporaryDirectory temporary;

  const fs::path utf8Config = temporary.path() / L"nul-utf8.ini";
  std::string utf8Original("\xEF\xBB\xBF", 3);
  utf8Original += "[user]\r\nname=A";
  utf8Original.push_back('\0');
  utf8Original += "B\r\n";
  WriteBytes(utf8Config, utf8Original);

  bool callbackRan = false;
  std::wstring details;
  Expect(!config_persistence::MutateIniFileAtomically(
             utf8Config,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "Embedded-null BOM-marked UTF-8 input was accepted");
  Expect(!callbackRan,
         "Mutation ran against embedded-null BOM-marked UTF-8 input");
  Expect(details.find(L"embedded null character") != std::wstring::npos,
         "Embedded-null UTF-8 rejection detail was lost");
  Expect(ReadBytes(utf8Config) == utf8Original,
         "Embedded-null UTF-8 rejection changed the original bytes");

  const fs::path ansiConfig = temporary.path() / L"nul-ansi.ini";
  std::string ansiOriginal = "[user]\r\nname=A";
  ansiOriginal.push_back('\0');
  ansiOriginal += "B\r\n";
  WriteBytes(ansiConfig, ansiOriginal);

  callbackRan = false;
  details.clear();
  Expect(!config_persistence::MutateIniFileAtomically(
             ansiConfig,
             [&callbackRan](const fs::path &, std::wstring &) {
               callbackRan = true;
               return true;
             },
             &details),
         "Embedded-null ANSI input was accepted");
  Expect(!callbackRan, "Mutation ran against embedded-null ANSI input");
  Expect(details.find(L"embedded null character") != std::wstring::npos,
         "Embedded-null ANSI rejection detail was lost");
  Expect(ReadBytes(ansiConfig) == ansiOriginal,
         "Embedded-null ANSI rejection changed the original bytes");
  ExpectNoStagingFiles(temporary.path());
}

void TestAtomicReplaceSharingViolationPreservesOriginal() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"locked-config.ini";
  const std::string original =
      "[user]\r\nbrowser=edge\r\n\r\n"
      "[unknown]\r\nvalue=byte-exact\r\n";
  WriteBytes(config, original);

  std::wstring details;
  {
    ScopedHandle destinationLock(CreateFileW(
        config.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    Expect(destinationLock.valid(),
           "Could not lock config.ini against atomic replacement");

    const bool updated = config_persistence::ApplyIniMutationsAtomically(
        config,
        {{L"user", std::wstring(L"browser"), std::wstring(L"firefox")}},
        &details);
    Expect(!updated,
           "Atomic config replacement ignored a missing delete share");
    Expect(details.find(L"could not replace config.ini") !=
               std::wstring::npos,
           "Atomic replacement failure detail was lost");
    // MoveFileExW reports a destination that denies FILE_SHARE_DELETE as
    // either ERROR_ACCESS_DENIED or ERROR_SHARING_VIOLATION across supported
    // Windows/filesystem combinations.
    const bool reportedDeleteShareConflict =
        details.find(L"Windows error " +
                     std::to_wstring(ERROR_ACCESS_DENIED)) !=
            std::wstring::npos ||
        details.find(L"Windows error " +
                     std::to_wstring(ERROR_SHARING_VIOLATION)) !=
            std::wstring::npos;
    if (!reportedDeleteShareConflict) {
      std::wcerr << L"Atomic replacement detail: " << details << L'\n';
    }
    Expect(reportedDeleteShareConflict,
           "Atomic replacement did not report the delete-share conflict");
    Expect(ReadBytes(config) == original,
           "A failed atomic replacement changed the original config bytes");
    ExpectNoStagingFiles(temporary.path());
  }

  details.clear();
  Expect(config_persistence::ApplyIniMutationsAtomically(
             config,
             {{L"user", std::wstring(L"browser"),
               std::wstring(L"firefox")}},
             &details),
         "A clean retry failed after the sharing violation was released");
  Expect(ReadIniValue(config, L"user", L"browser") == L"firefox",
         "The clean retry stored the wrong config value");
  Expect(ReadIniValue(config, L"unknown", L"value") == L"byte-exact",
         "The clean retry lost an unrelated config value");
  ExpectUtf16LeIni(config);
  ExpectNoStagingFiles(temporary.path());
}

void TestRejectedMutationPreservesOriginalBytes() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"config.ini";
  const std::string original =
      "[pinned]\r\ncount=1\r\nclient0=Original\r\n\r\n"
      "[unknown]\r\nvalue=untouched\r\n";
  WriteBytes(config, original);

  std::wstring details;
  const bool updated = config_persistence::MutateIniFileAtomically(
      config,
      [](const fs::path &stage, std::wstring &error) {
        const BOOL firstWrite = WritePrivateProfileStringW(
            L"pinned", L"client0", L"Partial", stage.c_str());
        Expect(firstWrite != FALSE, "The injected first write failed");
        error = L"Injected failure after the first staged write.";
        return false;
      },
      &details);
  Expect(!updated, "An explicitly rejected mutation was committed");
  Expect(details.find(L"Injected failure") != std::wstring::npos,
         "The mutation failure detail was lost");
  Expect(ReadBytes(config) == original,
         "A failed transaction changed the original config bytes");
  ExpectNoStagingFiles(temporary.path());
}

void TestMissingFileCreationAndUnsafeTargetRejection() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"new-config.ini";
  Expect(config_persistence::InspectConfigFile(config) ==
             ConfigFileState::Missing,
         "A missing config was not classified as missing");

  std::wstring details;
  Expect(config_persistence::ApplyIniMutationsAtomically(
             config,
             {{L"user", std::wstring(L"browser"),
               std::wstring(L"firefox")}},
             &details),
         "A missing config could not be created atomically");
  Expect(config_persistence::InspectConfigFile(config) ==
             ConfigFileState::Regular,
         "The created config was not a regular readable file");
  Expect(ReadIniValue(config, L"user", L"browser") == L"firefox",
         "The created config has the wrong value");
  ExpectUtf16LeIni(config);

  const fs::path unsafeTarget = temporary.path() / L"unsafe.ini";
  Expect(CreateDirectoryW(unsafeTarget.c_str(), nullptr) != FALSE,
         "Could not create the unsafe target fixture");
  Expect(config_persistence::InspectConfigFile(unsafeTarget) ==
             ConfigFileState::Unavailable,
         "A directory config target was not rejected");
  Expect(!config_persistence::ApplyIniMutationsAtomically(
             unsafeTarget,
             {{L"user", std::wstring(L"theme"), std::wstring(L"1")}},
             &details),
         "An unsafe config target was overwritten");
  Expect(fs::is_directory(unsafeTarget),
         "The unsafe target directory was modified");
  ExpectNoStagingFiles(temporary.path());
}

void TestIndeterminateProbeSupportsAllOrNothingPruning() {
  TemporaryDirectory temporary;
  const fs::path sites = temporary.path() / L"Sites";
  Expect(CreateDirectoryW(sites.c_str(), nullptr) != FALSE,
         "Could not create the Sites fixture");
  Expect(CreateDirectoryW((sites / L"Alpha").c_str(), nullptr) != FALSE,
         "Could not create a client fixture");

  std::wstring resolved;
  Expect(config_persistence::ProbeDirectChildDirectory(
             sites, L"alpha", resolved) ==
             DirectChildDirectoryState::Present,
         "A present client directory was not detected");
  Expect(_wcsicmp(resolved.c_str(), L"Alpha") == 0,
         "The client name was not resolved with disk casing");
  Expect(config_persistence::ProbeDirectChildDirectory(
             sites, L"Missing", resolved) ==
             DirectChildDirectoryState::MissingOrInvalid,
         "A missing client was not classified definitively");

  const fs::path unavailableRoot = temporary.path() / L"SitesUnavailable";
  WriteBytes(unavailableRoot, "not a directory");
  const std::vector<std::wstring> original{L"Alpha", L"KeepOnError"};
  std::vector<std::wstring> pruned = original;
  const auto probe = config_persistence::ProbeDirectChildDirectory(
      unavailableRoot, L"KeepOnError", resolved);
  if (probe != DirectChildDirectoryState::Indeterminate)
    pruned.clear();
  Expect(probe == DirectChildDirectoryState::Indeterminate,
         "An unsafe/unavailable client root was treated as missing");
  Expect(pruned == original,
         "Indeterminate filesystem state was allowed to prune preferences");
}

void TestExternalChangesRejectStaleCommit() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"config.ini";
  const std::string original = "[user]\r\ntheme=2\r\nkeep=Original\r\n";
  const std::string external = "[user]\r\ntheme=2\r\nkeep=External\r\n";
  for (unsigned scenario = 0; scenario < 5; ++scenario) {
    std::error_code ignored; fs::remove(config, ignored);
    if (scenario != 4) WriteBytes(config, original);
    std::wstring details;
    const bool updated = config_persistence::MutateIniFileAtomically(config,
        [&](const fs::path &stage, std::wstring &) {
          Expect(WritePrivateProfileStringW(L"user", L"theme", L"3", stage.c_str()), "Stage conflict fixture mutation");
          if (scenario == 0) WriteBytes(config, external);
          if (scenario == 1) Expect(DeleteFileW(config.c_str()), "Delete existing config during staging");
          if (scenario == 2 || scenario == 3) {
            const fs::path replacement = temporary.path() / L"replacement.ini";
            WriteBytes(replacement, scenario == 2 ? external : original);
            Expect(MoveFileExW(replacement.c_str(), config.c_str(), MOVEFILE_REPLACE_EXISTING), "Replace config identity during staging");
          }
          if (scenario == 4) WriteBytes(config, external);
          return true;
        }, &details);
    Expect(!updated, "A stale config transaction must reject changed existence, identity or contents");
    if (scenario == 1) Expect(!fs::exists(config), "External deletion must not be undone by stale save");
    else Expect(ReadBytes(config) == (scenario == 3 ? original : external), "Rejected stale save preserves exact external bytes");
    ExpectNoStagingFiles(temporary.path());
    Expect(config_persistence::ApplyIniMutationsAtomically(config,
        {{L"user", std::wstring(L"theme"), std::wstring(L"3")}}, &details), "Fresh retry succeeds on the current snapshot");
    Expect(ReadIniValue(config, L"user", L"theme") == L"3", "Fresh retry applies the desired setting");
    if (scenario != 1) Expect(ReadIniValue(config, L"user", L"keep") == (scenario == 3 ? L"Original" : L"External"), "Retry preserves the external unrelated value");
  }
  std::wcout << L"External config snapshot conflict cases passed (5 scenarios).\n";
}

void TestBoundedConfigurationStageNames() {
  TemporaryDirectory temporary;
  const std::string original = "[user]\r\ntheme=2\r\nkeep=Original\r\n";
  for (size_t length : {size_t{249}, size_t{259}}) {
    const fs::path config = temporary.path() /
        (std::wstring(length - temporary.path().native().size() - 5, L'x') + L".ini");
    WriteBytes(config, original);
    std::wstring details;
    Expect(config_persistence::ApplyIniMutationsAtomically(config,
        {{L"user", std::wstring(L"theme"), std::wstring(L"3")}}, &details), "Valid near-MAX_PATH config now stages within its filename budget");
    Expect(ReadIniValue(config, L"user", L"theme") == L"3" && ReadIniValue(config, L"user", L"keep") == L"Original", "Long config update preserves unrelated values");
    ExpectNoStagingFiles(temporary.path());
  }
  const fs::path tiny = temporary.path() / L"x";
  WriteBytes(tiny, original);
  std::wstring details;
  Expect(config_persistence::ApplyIniMutationsAtomically(tiny,
      {{L"user", std::wstring(L"theme"), std::wstring(L"4")}}, &details), "Single-character destination supports a separate bounded stage");
  Expect(ReadIniValue(tiny, L"user", L"theme") == L"4", "Single-character target stores the setting");
  const auto count = std::distance(fs::directory_iterator(temporary.path()), fs::directory_iterator{});
  for (unsigned repeat = 0; repeat < 80; ++repeat)
    Expect(config_persistence::ApplyIniMutationsAtomically(tiny,
        {{L"user", std::wstring(L"theme"), std::to_wstring(repeat)}}, &details), "Repeated tiny filename staging remains collision-safe");
  Expect(std::distance(fs::directory_iterator(temporary.path()), fs::directory_iterator{}) == count,
      "Repeated bounded config commits leave no staging siblings");
  const std::wstring_view alphabet = L"0123456789abcdefghijklmnopqrstuvwxyz_-~";
  for (wchar_t character : alphabet) if (character != L'x')
    WriteBytes(temporary.path() / std::wstring(1, character), "COLLISION SENTINEL");
  const auto originalTiny = ReadBytes(tiny);
  const auto filledCount = std::distance(fs::directory_iterator(temporary.path()), fs::directory_iterator{});
  Expect(!config_persistence::ApplyIniMutationsAtomically(tiny,
      {{L"user", std::wstring(L"theme"), std::wstring(L"999")}}, &details), "Exhausted tiny-name namespace rejects instead of overwriting another file");
  Expect(ReadBytes(tiny) == originalTiny &&
      std::distance(fs::directory_iterator(temporary.path()), fs::directory_iterator{}) == filledCount,
      "Exhausted staging namespace preserves config bytes and every occupied file");
  for (wchar_t character : alphabet) if (character != L'x')
    Expect(ReadBytes(temporary.path() / std::wstring(1, character)) == "COLLISION SENTINEL",
        "Failed stage creation never deletes or alters a collision sentinel");
  std::wcout << L"Bounded config staging cases passed (249/259-character paths and 80 tiny-name commits).\n";
}

#include "ConfigPublicationTests.inl"

std::string UnicodeIniBytes(std::wstring_view text) {
  std::string bytes("\xFF\xFE", 2);
  bytes.append(reinterpret_cast<const char *>(text.data()),
               text.size() * sizeof(wchar_t));
  return bytes;
}

void TestMalformedUtf16Surrogates() {
  TemporaryDirectory temporary;
  const std::wstring malformed[] = {
      std::wstring(1, static_cast<wchar_t>(0xD800)),
      std::wstring(1, static_cast<wchar_t>(0xDC00)),
      std::wstring{static_cast<wchar_t>(0xDBFF), L'A'},
      std::wstring{static_cast<wchar_t>(0xD800), static_cast<wchar_t>(0xDBFF)},
  };
  unsigned checked = 0;
  for (const auto &value : malformed) {
    const auto config = temporary.path() / (L"bad-" + std::to_wstring(checked) + L".ini");
    const auto original = UnicodeIniBytes(L"[user]\r\nkeep=" + value);
    WriteBytes(config, original);
    bool callbackRan = false;
    std::wstring details;
    const bool accepted = config_persistence::MutateIniFileAtomically(
        config, [&](const fs::path &stage, std::wstring &) {
          callbackRan = true;
          return WritePrivateProfileStringW(L"user", L"theme", L"4",
                                             stage.c_str()) != FALSE;
        }, &details);
    const bool unchanged = ReadBytes(config) == original;
    std::cout << "CONFIG_UTF16_SURROGATE case=" << checked + 1
              << " accepted=" << accepted << " callback=" << callbackRan
              << " unchanged=" << unchanged << '\n';
    Expect(!accepted && !callbackRan && unchanged &&
               details.find(L"unpaired surrogate") != std::wstring::npos,
           "An unpaired UTF-16 surrogate must be rejected before mutation");
    ++checked;
  }
  const auto validConfig = temporary.path() / L"paired.ini";
  const std::wstring validValue = L"New \U0001F680 note";
  WriteBytes(validConfig, UnicodeIniBytes(L"[user]\r\nkeep=" + validValue + L"\r\n"));
  Expect(config_persistence::ApplyIniMutationsAtomically(
             validConfig, {{L"user", L"theme", L"4"}}) &&
             ReadIniValue(validConfig, L"user", L"keep") == validValue,
         "A valid UTF-16 surrogate pair must survive a setting update");
  ExpectNoStagingFiles(temporary.path());
  std::cout << "UTF-16 surrogate migration: " << checked + 1 << " cases, 0 failures.\n";
}

void RunConfigRound(unsigned round) {
  constexpr const char *labels[] = {
      "utf8-unicode-section-and-key", "utf16-distinct-unicode-values",
      "long-imported-setting", "empty-utf8-import", "empty-value-and-key-removal",
      "utf8-truncated-four-byte-sequence", "utf8-overlong-sequence",
      "utf16-big-endian-import", "staged-exception-preserves-file",
      "invalid-batch-is-atomic",
  };
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"settings.ini";
  const std::string utf8Bom("\xEF\xBB\xBF", 3);
  const std::string ordinary = "[user]\r\ntheme=2\r\nkeep=Original\r\n";
  std::wstring details;
  unsigned checks = 0;
  const auto check = [&](bool passed, const char *message) {
    Expect(passed, message);
    ++checks;
  };
  const auto update = [&] {
    return config_persistence::ApplyIniMutationsAtomically(
        config, {{L"user", L"theme", L"4"}}, &details);
  };

  switch (round) {
  case 1:
    WriteBytes(config, utf8Bom + "[\xE8\xA8\xAD\xE5\xAE\x9A]\r\n"
                            "\xE5\x90\x8D=\xF0\x9F\x9A\x80\r\n");
    check(update(), "Imported UTF-8 settings remain writable");
    check(ReadIniValue(config, L"\u8A2D\u5B9A", L"\u540D") == L"\U0001F680",
          "Unicode section, key and supplementary value remain readable");
    break;
  case 2:
    WriteBytes(config, UnicodeIniBytes(L"[opaque]\r\nfirst=caf\u00E9\r\nsecond=cafe\u0301\r\n"));
    check(update(), "Imported UTF-16 settings remain writable");
    check(ReadIniValue(config, L"opaque", L"first") == L"caf\u00E9" &&
              ReadIniValue(config, L"opaque", L"second") == L"cafe\u0301",
          "Composed and decomposed Unicode values remain code-unit exact");
    break;
  case 3: {
    const std::string value = std::string(4096, 'x') + "end";
    WriteBytes(config, "[opaque]\r\nvalue=" + value + "\r\n");
    check(update(), "A long unrelated imported setting permits an update");
    std::wstring actual(value.size() + 1, L'\0');
    const auto length = GetPrivateProfileStringW(
        L"opaque", L"value", L"", actual.data(),
        static_cast<DWORD>(actual.size()), config.c_str());
    actual.resize(length);
    check(actual == std::wstring(value.begin(), value.end()),
          "The long imported value survives without truncation");
    break;
  }
  case 4:
    WriteBytes(config, utf8Bom);
    check(update(), "An empty BOM-marked UTF-8 input accepts its first setting");
    check(ReadIniValue(config, L"user", L"keep") == L"<missing>",
          "Empty import does not fabricate any unrelated preference");
    break;
  case 5:
    WriteBytes(config, ordinary + "placeholder=nonempty\r\nobsolete=yes\r\n");
    check(config_persistence::ApplyIniMutationsAtomically(
              config, {{L"user", L"placeholder", L""},
                       {L"user", L"obsolete", std::nullopt},
                       {L"user", L"theme", L"4"}}, &details),
          "Empty value and removal can commit in the same setting update");
    check(ReadIniValue(config, L"user", L"placeholder").empty() &&
              ReadIniValue(config, L"user", L"obsolete") == L"<missing>" &&
              ReadIniValue(config, L"user", L"keep") == L"Original",
          "An empty setting stays present while the removed key is absent");
    break;
  case 6:
  case 7:
  case 8: {
    const auto original = round == 8 ? std::string("\xFE\xFF\x00[\x00u", 6) :
        utf8Bom + "[user]\r\nkeep=" + (round == 6 ? "\xF0\x9F\x9A" : "\xC0\xAF");
    WriteBytes(config, original);
    check(!update(), "The unsupported or malformed import refuses the setting update");
    check(details.find(round == 8 ? L"unsupported big-endian" : L"could not be decoded") != std::wstring::npos,
          "The refusal reports the specific import encoding failure");
    check(ReadBytes(config) == original, "Rejected import bytes remain exact");
    break;
  }
  case 9:
    WriteBytes(config, ordinary);
    check(!config_persistence::MutateIniFileAtomically(
              config, [&](const fs::path &stage, std::wstring &) -> bool {
                check(WritePrivateProfileStringW(L"user", L"theme", L"4", stage.c_str()) != FALSE,
                      "The staged write succeeds before the injected exception");
                throw std::runtime_error("Synthetic settings write exception");
              }, &details),
          "An exception after modifying the stage cancels publication");
    check(details.find(L"standard exception") != std::wstring::npos && ReadBytes(config) == ordinary,
          "The exception preserves the original bytes and reports a retryable failure");
    break;
  case 10:
    WriteBytes(config, ordinary);
    check(!config_persistence::ApplyIniMutationsAtomically(
              config, {{L"user", L"theme", L"4"}, {L"user", L"", L"invalid"}}, &details),
          "A later invalid key rejects the entire settings batch");
    check(details.find(L"invalid INI mutation") != std::wstring::npos,
          "An invalid mutation gives the caller a diagnostic");
    check(ReadBytes(config) == ordinary, "An earlier valid mutation does not partially commit");
    break;
  }

  if (round <= 5) {
    check(ReadIniValue(config, L"user", L"theme") == L"4",
          "The changed setting is visible after publication");
    ExpectUtf16LeIni(config);
  }
  ExpectNoStagingFiles(temporary.path());
  std::cout << "APP_CONFIG_ROUND round=" << round << " case=" << labels[round - 1] << '\n';
  std::cout << "Config round case: " << checks << " checks, 0 failures.\n";
}

void RunConfigRoundZ(unsigned round) {
  constexpr const char *labels[] = {
      "oversized-raw-rewrite-reports-actual-limit",
      "oversized-source-is-refused-before-callback",
      "ansi-expansion-beyond-limit-preserves-original",
      "binary-raw-update-keeps-nontext-bytes",
      "raw-create-requires-explicit-authorization",
      "readonly-settings-preserved-until-retry",
      "ordered-settings-batch-removes-and-recreates-section",
      "utf16-bom-only-accepts-first-setting",
      "silent-mutator-refusal-keeps-last-commit",
      "simultaneous-settings-writes-keep-both-changes",
  };
  TemporaryDirectory temporary;
  const auto config = temporary.path() / L"settings.ini";
  const std::string ini = "[user]\r\ntheme=2\r\nbrowser=firefox\r\n";
  std::wstring details;
  unsigned checks = 0;
  const auto check = [&](bool passed, const char *message) {
    Expect(passed, message);
    ++checks;
  };
  const auto setTheme = [&] {
    return config_persistence::ApplyIniMutationsAtomically(
        config, {{L"user", L"theme", L"4"}}, &details);
  };
  const auto writeRaw = [&](const std::string &value, size_t limit, bool allowCreate) {
    return config_persistence::MutateRawFileAtomically(
        config, [&](const fs::path &stage, std::wstring &) {
          WriteBytes(stage, value);
          return true;
        }, limit, allowCreate, &details);
  };
  const auto limitExplained = [&] {
    return details.find(L"exceeds its supported size") != std::wstring::npos;
  };

  switch (round) {
  case 1: {
    constexpr size_t limit = 16;
    const std::string original = "current setting";
    WriteBytes(config, original);
    const bool refused = !writeRaw(std::string(limit + 1, 'x'), limit, false);
    const bool preserved = ReadBytes(config) == original;
    std::cout << "CONFIG_SIZE_REFUSAL source=staged-output refused=" << refused
              << " preserved=" << preserved << " explained=" << limitExplained() << '\n';
    check(refused && preserved, "Oversized staged bytes must leave the original file exact");
    check(limitExplained(), "An oversized staged output must report the size limit");
    const std::string exactLimit(limit, 'y');
    check(writeRaw(exactLimit, limit, false) && ReadBytes(config) == exactLimit &&
              details.empty(),
          "A bounded retry must save the whole update and clear the previous failure");
    break;
  }
  case 2: {
    constexpr size_t limit = 16;
    const std::string original(limit + 1, 'x');
    WriteBytes(config, original);
    bool called = false;
    const bool refused = !config_persistence::MutateRawFileAtomically(
        config, [&](const fs::path &, std::wstring &) {
          called = true;
          return false;
        }, limit, false, &details);
    const bool preserved = ReadBytes(config) == original;
    std::cout << "CONFIG_SIZE_REFUSAL source=original-input refused=" << refused
              << " preserved=" << preserved << " explained=" << limitExplained() << '\n';
    check(refused && !called && preserved,
          "An oversized original must be refused before attempting a mutation");
    check(limitExplained(), "An oversized original must report the size limit");
    check(writeRaw(std::string(limit, 'z'), limit + 1, false) &&
              ReadBytes(config) == std::string(limit, 'z'),
          "The same input at its permitted boundary supports a subsequent shrink");
    break;
  }
  case 3: {
    constexpr size_t legacySize = 8 * 1024 * 1024;
    const std::string original = ini + ";" + std::string(legacySize - ini.size() - 1, 'x');
    WriteBytes(config, original);
    bool called = false;
    const bool refused = !config_persistence::MutateIniFileAtomically(
        config, [&](const fs::path &stage, std::wstring &) {
          called = true;
          return WritePrivateProfileStringW(L"user", L"theme", L"4", stage.c_str()) != FALSE;
        }, &details);
    const bool preserved = ReadBytes(config) == original;
    std::cout << "CONFIG_SIZE_REFUSAL source=legacy-expansion refused=" << refused
              << " preserved=" << preserved << " explained=" << limitExplained() << '\n';
    check(called && refused && preserved,
          "Legacy ANSI expansion must never publish beyond the normalized bound");
    check(limitExplained(), "A normalized output beyond the bound must report its size");
    break;
  }
  case 4: {
    const std::string original("\xFF\0start\r\n", 9);
    const std::string desired("\0\xFE\xFF\r\nnew\0", 9);
    WriteBytes(config, original);
    check(writeRaw(desired, desired.size(), false),
          "Valid binary output at its boundary must be allowed");
    check(ReadBytes(config) == desired, "The raw publisher must preserve every byte exactly");
    break;
  }
  case 5: {
    check(!writeRaw("private raw payload", 32, false) && !fs::exists(config),
          "A require-existing update must not create a missing file");
    check(writeRaw("private raw payload", 32, true) &&
              ReadBytes(config) == "private raw payload" && details.empty(),
          "An explicitly creatable raw target publishes the complete bytes");
    break;
  }
  case 6: {
    WriteBytes(config, ini);
    check(SetFileAttributesW(config.c_str(), FILE_ATTRIBUTE_READONLY) != FALSE,
          "The private settings fixture supports the Windows read-only flag");
    const bool refused = !setTheme();
    const bool preserved = ReadBytes(config) == ini &&
        (GetFileAttributesW(config.c_str()) & FILE_ATTRIBUTE_READONLY);
    check(SetFileAttributesW(config.c_str(), FILE_ATTRIBUTE_NORMAL) != FALSE,
          "The private settings fixture can be made writable again");
    check(refused && preserved && !details.empty(),
          "A read-only settings file must keep its bytes and attributes on refusal");
    check(setTheme() && ReadIniValue(config, L"user", L"theme") == L"4" &&
              ReadIniValue(config, L"user", L"browser") == L"firefox",
          "The same settings change can be retried after clearing read-only");
    break;
  }
  case 7: {
    WriteBytes(config, ini + "[obsolete]\r\nold=yes\r\n[guide]\r\nrevision=4\r\n");
    const std::vector<IniMutation> changes{
        {L"obsolete", L"old", L"temporary"},
        {L"obsolete", std::nullopt, std::nullopt},
        {L"obsolete", L"new", L"retained"},
        {L"user", L"theme", L"4"},
        {L"user", L"theme", L"6"},
    };
    check(config_persistence::ApplyIniMutationsAtomically(config, changes, &details),
          "Ordered removals and writes can publish together");
    check(ReadIniValue(config, L"obsolete", L"old") == L"<missing>" &&
              ReadIniValue(config, L"obsolete", L"new") == L"retained" &&
              ReadIniValue(config, L"user", L"theme") == L"6",
          "Section recreation and a later overwrite respect batch order");
    check(ReadIniValue(config, L"user", L"browser") == L"firefox" &&
              ReadIniValue(config, L"guide", L"revision") == L"4",
          "Ordered settings publication keeps unrelated preferences");
    break;
  }
  case 8:
    WriteBytes(config, UnicodeIniBytes(L""));
    check(setTheme(), "An existing BOM-only UTF-16 file accepts the first saved setting");
    check(ReadIniValue(config, L"user", L"theme") == L"4" && details.empty(),
          "The first saved setting is readable as a normal Unicode preference");
    ExpectUtf16LeIni(config);
    break;
  case 9: {
    WriteBytes(config, ini);
    check(setTheme(), "The first valid settings transaction commits");
    const auto saved = ReadBytes(config);
    bool wrote = false;
    const bool refused = !config_persistence::MutateIniFileAtomically(
        config, [&](const fs::path &stage, std::wstring &) {
          wrote = WritePrivateProfileStringW(L"user", L"theme", L"6", stage.c_str()) != FALSE;
          return false;
        }, &details);
    check(refused && wrote && ReadBytes(config) == saved,
          "A silently declined later transaction must preserve the prior saved state");
    check(details.find(L"staged configuration update was rejected") != std::wstring::npos,
          "A silent callback refusal supplies an explanatory fallback");
    break;
  }
  case 10: {
    WriteBytes(config, ini);
    std::latch launch(2);
    bool themeSaved = false, browserSaved = false;
    std::jthread updateTheme([&] {
      launch.arrive_and_wait();
      themeSaved = config_persistence::ApplyIniMutationsAtomically(
          config, {{L"user", L"theme", L"4"}});
    });
    launch.arrive_and_wait();
    browserSaved = config_persistence::ApplyIniMutationsAtomically(
        config, {{L"user", L"browser", L"edge"}});
    updateTheme.join();
    check(themeSaved && browserSaved, "Both independent in-process settings writers must save");
    check(ReadIniValue(config, L"user", L"theme") == L"4" &&
              ReadIniValue(config, L"user", L"browser") == L"edge",
          "Serialized writers must preserve both changes from the same starting file");
    break;
  }
  }
  const auto entries = std::distance(fs::directory_iterator(temporary.path()), fs::directory_iterator{});
  check(entries == 1, "The transaction must consume or remove every private staging artifact");
  std::cout << "APP_CONFIG_ROUND_Z round=" << round << " case=" << labels[round - 1] << '\n';
  std::cout << "Config round Z: " << checks << " checks, 0 failures; file-only.\n";
}

#include "ConfigWriteEdgeCases.inl"
#include "ClientWorkflowSamples.inl"

} // namespace

int wmain(int argc, wchar_t **argv) {
  try {
    if (argc == 3 && std::wstring_view(argv[1]) == L"--client-workflow-sample") {
      const std::wstring_view index = argv[2];
      Expect(index == L"10" || (index.size() == 1 && index.front() >= L'0' && index.front() <= L'9'),
             "Client workflow seed must be from 0 to 10");
      RunClientWorkflowSamples(index == L"10" ? 10 : static_cast<unsigned>(index.front() - L'0'));
      return 0;
    }
    if (argc == 3 && std::wstring_view(argv[1]) == L"--config-write-edge") {
      const std::wstring_view index = argv[2];
      Expect(index == L"10" || (index.size() == 1 && index.front() >= L'1' && index.front() <= L'9'),
             "Configuration write case must be from 1 to 10");
      RunConfigWriteEdge(index == L"10" ? 10 : static_cast<unsigned>(index.front() - L'0'));
      return 0;
    }
    if (argc == 3 && std::wstring_view(argv[1]) == L"--config-round-z") {
      const std::wstring_view index = argv[2];
      Expect(index == L"10" || (index.size() == 1 && index.front() >= L'1' && index.front() <= L'9'),
             "Configuration round Z must be from 1 to 10");
      RunConfigRoundZ(index == L"10" ? 10 : static_cast<unsigned>(index.front() - L'0'));
      return 0;
    }
    if (argc == 2) {
      std::wstring_view argument = argv[1];
      if (argument == L"--config-malformed-surrogates") {
        TestMalformedUtf16Surrogates();
        return 0;
      }
      constexpr std::wstring_view prefix = L"--config-round-";
      Expect(argument.starts_with(prefix), "Unknown config test selector");
      argument.remove_prefix(prefix.size());
      if (argument == L"10") {
        RunConfigRound(10);
      } else {
        Expect(argument.size() == 1 && argument.front() >= L'1' && argument.front() <= L'9',
               "Configuration round must be from 1 to 10");
        RunConfigRound(static_cast<unsigned>(argument.front() - L'0'));
      }
      return 0;
    }
    Expect(argc == 1, "Expected no arguments or one config test selector");
    TestSuccessfulAtomicSectionReplacement();
    TestUnicodeRoundTripAndAnsiMigration();
    TestMalformedUtf16IsRejectedBeforeMutation();
    TestUtf8BomMigrationPreservesUnicodeSections();
    TestMalformedUtf8AndUtf32AreRejected();
    TestUtf32BigEndianIsRejectedWithoutMutation();
    TestEmbeddedNullTextInputsAreRejectedWithoutMutation();
    TestAtomicReplaceSharingViolationPreservesOriginal();
    TestRejectedMutationPreservesOriginalBytes();
    TestMissingFileCreationAndUnsafeTargetRejection();
    TestIndeterminateProbeSupportsAllOrNothingPruning();
    TestExternalChangesRejectStaleCommit();
    TestBoundedConfigurationStageNames();
    TestProtectedConfigurationPublication();
    TestPartialConfigurationPublication();
    std::wcout << L"Config persistence tests passed.\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "Config persistence test failure: " << error.what() << '\n';
    return 1;
  }
}
