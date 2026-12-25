#pragma once

#include <filesystem>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace config_persistence {

enum class ConfigFileState {
  Missing,
  Regular,
  Unavailable,
};

struct IniMutation {
  std::wstring section;
  std::optional<std::wstring> key;
  std::optional<std::wstring> value;
};

using IniStageMutation = std::function<bool(
    const std::filesystem::path &stagedPath, std::wstring &errorDetails)>;

ConfigFileState InspectConfigFile(const std::filesystem::path &configPath,
                                  unsigned long *windowsError = nullptr);

// Read a saved 0/1 flag, including legacy zero padding. Missing, truncated
// and malformed values return the caller's normal default.
bool ReadIniBoolean(const std::filesystem::path &configPath,
                    const wchar_t *section, const wchar_t *key,
                    bool fallback = false);

// The staged file is normalized to UTF-16LE with a byte-order mark before the
// callback runs, allowing the Windows wide-character profile APIs to preserve
// every valid client name. BOM-marked UTF-8 is decoded strictly as UTF-8;
// otherwise legacy text is decoded in the active Windows ANSI code page.
// Malformed or unsupported input is rejected without changing the original.
// A source that changes existence, file identity or contents during staging is
// rejected. The final original-file read handle and real ancestor bindings are
// retained through atomic ReplaceFile publication. The displaced object's
// identity/bytes are checked; a competing file is conditionally restored or
// retained with its exact recovery location. No deliberate two-rename gap is
// introduced. This is not a cross-process filesystem compare-and-swap: another
// same-user ReplaceFile/advanced rename may bypass sharing restrictions, and a
// writer which deliberately targets the private native backup name inside
// ReplaceFile itself can overwrite that slot. Recovery paths are private
// transaction artifacts, not safe shared writer destinations.
bool MutateIniFileAtomically(const std::filesystem::path &configPath,
                             const IniStageMutation &mutation,
                             std::wstring *errorDetails = nullptr);

// Reuses the same snapshot, ancestor and displaced-file recovery protections
// for byte-preserving formats. Both the input and staged output are bounded.
// An existing directory writer can coexist on NTFS only while a verified
// direct child prevents redirection. Delete sharing is never granted on the
// pinned directories. A missing target is created only when allowCreate is true.
// For a first save, callers may supply known direct sibling names that can
// bridge the shared parent to its guard file. By default only the target
// itself is eligible. Busy or invalid existing files never use a sibling.
bool MutateRawFileAtomically(const std::filesystem::path &path,
                             const IniStageMutation &mutation,
                             size_t maximumBytes, bool allowCreate,
                             std::wstring *errorDetails = nullptr,
                             std::span<const std::wstring_view> creationAnchors = {});

// Rejects the entire batch before staging if a field contains a line break,
// embedded NUL or incomplete UTF-16 character. Names cannot be empty or
// padded. A key containing '=' or starting with ';' or '[' cannot be used.
// Empty values remain distinct from deletion (a missing value).
bool ApplyIniMutationsAtomically(
    const std::filesystem::path &configPath,
    const std::vector<IniMutation> &mutations,
    std::wstring *errorDetails = nullptr);

#ifdef CTSPACES_CONFIG_TEST_HOOKS
// The auxiliary path is the backup slot except at BeforeNativePublication,
// where it is the exact staged source pathname handed to the native API.
enum class IniPublicationBoundary { AfterStageCopy, BeforePublish, BeforeNativePublication, AfterPublish, BeforeRollback };
using IniPublicationHook=void(*)(const std::filesystem::path& config,
    const std::filesystem::path& backup,IniPublicationBoundary boundary,void* user);
void SetIniPublicationHookForTest(IniPublicationHook hook,void* user);
enum class IniPublicationFailure { None, OldDisplaced, Installed };
void FailIniPublicationForTest(IniPublicationFailure failure);
#endif

enum class DirectChildDirectoryState {
  MissingOrInvalid,
  Present,
  Indeterminate,
};

// Resolve disk casing, but reject aliases of another client directory.
DirectChildDirectoryState ProbeDirectChildDirectory(
    const std::filesystem::path &parentPath, const std::wstring &childName,
    std::wstring &resolvedName, unsigned long *windowsError = nullptr);

} // namespace config_persistence
