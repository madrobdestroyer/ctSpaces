#pragma once

#include <cstdint>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace ctspaces_update {

using Bytes = std::vector<unsigned char>;
inline constexpr uint32_t MaxPackage = 64u * 1024 * 1024;
inline constexpr uint32_t MaxApplication = 96u * 1024 * 1024;

struct Offer {
  std::string version;
  uint32_t zipBytes = 0;
  std::string zipHash;
  uint32_t exeBytes = 0;
  std::string exeHash;
  std::string receipt;

  std::wstring DisplayVersion() const { return {version.begin(), version.end()}; }
};

enum class Status { Available, Current, Unavailable, Invalid, Cancelled };
struct Result {
  Status status = Status::Unavailable;
  Offer offer;
};

// Access only the public stable channel. No account token or launcher data.
Result Check(std::stop_token stop) noexcept;
Status Download(std::string_view receipt, Bytes &verifiedExe, std::stop_token stop) noexcept;
bool Authenticate(std::string_view receipt, Offer &offer) noexcept;
bool Newer(std::string_view proposed, std::string_view installed) noexcept;
bool MatchesApplication(std::span<const unsigned char> bytes, const Offer &offer) noexcept;

} // namespace ctspaces_update
