#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <memory>
#include <utility>
#include "UpdateService.h"
#include "UpdateTrust.h"
#include "version.h"
#include "3p/7zip/CPP/7zip/Common/StreamObjects.h"
#include "3p/7zip/CPP/7zip/Compress/DeflateDecoder.h"

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "windowsapp.lib")

namespace ctspaces_update {
namespace {
using std::string;
using std::string_view;
using std::wstring;
using std::wstring_view;
using Part = std::array<uint32_t, 4>;
using Buffer = std::span<const unsigned char>;
constexpr string_view Prefix = "ctspaces-update-v1:";
constexpr string_view File = "ctSpaces.exe";
constexpr wstring_view Domain = L"github.com";
constexpr wstring_view Project = L"/madrobdestroyer/ctSpaces";
constexpr wstring_view Latest = L"/repos/madrobdestroyer/ctSpaces/releases/latest";

template<size_t Count>
bool Split(string_view text, char delimiter, std::array<string_view, Count> &fields) {
  for (size_t i = 0; i < Count; ++i) {
    const auto pos = text.find(delimiter);
    if ((i == Count - 1) != (pos == text.npos) || pos == 0 || text.empty()) return false;
    fields[i] = text.substr(0, pos);
    if (pos != text.npos) text.remove_prefix(pos + 1);
  }
  return true;
}

bool Number(string_view field, uint32_t limit, uint32_t &value) {
  if (field.empty() || field.size() > 10 || (field.size() > 1 && field[0] == '0')) return false;
  const auto end = field.data() + field.size();
  const auto result = std::from_chars(field.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end && value <= limit;
}

bool Version(string_view name, Part &parts) {
  std::array<string_view, 4> fields{};
  if (!Split(name, '.', fields)) return false;
  for (size_t i = 0; i < fields.size(); ++i)
    if (!Number(fields[i], 65535, parts[i])) return false;
  return true;
}

bool LowerHex(string_view input, size_t expected) {
  return input.size() == expected &&
      input.find_first_not_of("0123456789abcdef") == input.npos;
}

bool FromHex(string_view value, std::span<unsigned char> result) {
  if (value.size() != 2 * result.size()) return false;
  for (auto &out : result) {
    const auto end = value.data() + 2;
    auto r = std::from_chars(value.data(), end, out, 16);
    if (r.ec != std::errc{} || r.ptr != end) return false;
    value.remove_prefix(2);
  }
  return true;
}

using Digest = std::array<unsigned char, 32>;
bool Sha256(Buffer data, Digest &digest) {
  if (data.size() > MAXDWORD) return false;
  BCRYPT_ALG_HANDLE engine{};
  if (BCryptOpenAlgorithmProvider(&engine, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
    return false;
  const auto status = BCryptHash(engine, nullptr, 0, const_cast<PUCHAR>(data.data()),
                                 static_cast<ULONG>(data.size()), digest.data(), 32);
  BCryptCloseAlgorithmProvider(engine, 0);
  return status >= 0;
}

bool Matches(Buffer data, uint32_t size, string_view hex) {
  Digest expected{}, actual{};
  return data.size() == size && size && FromHex(hex, expected) && Sha256(data, actual) &&
         expected == actual;
}

bool Signature(string_view message, string_view signature, string_view point) {
  struct Key { BCRYPT_ECCKEY_BLOB header; std::array<unsigned char, 64> xy; };
  Key key{{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}, {}};
  std::array<unsigned char, 64> raw{};
  Digest digest{};
  if (!FromHex(point, key.xy) || !FromHex(signature, raw) ||
      !Sha256({reinterpret_cast<const unsigned char *>(message.data()), message.size()}, digest))
    return false;
  BCRYPT_ALG_HANDLE engine{};
  if (BCryptOpenAlgorithmProvider(&engine, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) < 0)
    return false;
  BCRYPT_KEY_HANDLE verifier{};
  bool passed = false;
  if (BCryptImportKeyPair(engine, nullptr, BCRYPT_ECCPUBLIC_BLOB, &verifier,
                          reinterpret_cast<PUCHAR>(&key), sizeof(key), 0) >= 0) {
    passed = BCryptVerifySignature(verifier, nullptr, digest.data(), 32, raw.data(), 64, 0) >= 0;
    BCryptDestroyKey(verifier);
  }
  BCryptCloseAlgorithmProvider(engine, 0);
  return passed;
}

bool ParseReceipt(string_view receipt, string_view point, Offer &offer) {
  std::array<string_view, 7> fields{};
  Part version{};
  Offer candidate;
  if (receipt.size() > 384 || !receipt.starts_with(Prefix) || !Split(receipt, ':', fields) ||
      !Version(fields[1], version) || !Number(fields[2], MaxPackage, candidate.zipBytes) ||
      !candidate.zipBytes || !LowerHex(fields[3], 64) ||
      !Number(fields[4], MaxApplication, candidate.exeBytes) || !candidate.exeBytes ||
      !LowerHex(fields[5], 64) || !LowerHex(fields[6], 128) ||
      !Signature(receipt.substr(0, receipt.rfind(':')), fields[6], point))
    return false;
  candidate.version = fields[1];
  candidate.zipHash = fields[3];
  candidate.exeHash = fields[5];
  candidate.receipt = receipt;
  offer = std::move(candidate);
  return true;
}

wstring AssetPath(const Offer &offer) {
  const auto version = offer.DisplayVersion();
  return wstring(Project) + L"/releases/download/v" + version + L"/ctSpaces" + version + L".zip";
}

// All names and paths are derived locally. Never interpret page markup as a URL.
Result InspectRelease(string_view json, string_view installed, string_view point) {
  using namespace winrt::Windows::Data::Json;
  const Result invalid{Status::Invalid, {}};
  if (json.empty() || json.size() > 512 * 1024 || json.find('\0') != json.npos) return invalid;
  JsonObject root{nullptr};
  if (!JsonObject::TryParse(winrt::to_hstring(json), root) || !root ||
      root.GetNamedBoolean(L"draft", true) || root.GetNamedBoolean(L"prerelease", true))
    return invalid;
  const auto tag = winrt::to_string(root.GetNamedString(L"tag_name", L""));
  Part version{};
  if (!tag.starts_with('v') || !Version(string_view(tag).substr(1), version)) return invalid;
  if (!Newer(string_view(tag).substr(1), installed)) return {Status::Current, {}};
  const auto body = winrt::to_string(root.GetNamedString(L"body", L""));
  const auto pos = body.find(Prefix);
  if (pos == body.npos || pos < 5 || body.compare(pos - 5, 5, "<!-- ") ||
      body.find(Prefix, pos + 1) != body.npos) return invalid;
  const auto end = body.find(" -->", pos);
  Offer offer;
  if (end == body.npos ||
      !ParseReceipt(string_view(body).substr(pos, end - pos), point, offer) ||
      tag != "v" + offer.version) return invalid;
  const auto assets = root.GetNamedArray(L"assets", nullptr);
  if (!assets || assets.Size() != 1) return invalid;
  const auto asset = assets.GetObjectAt(0);
  const auto expectedUrl = L"https://" + wstring(Domain) + AssetPath(offer);
  if (asset.GetNamedString(L"state", L"") != L"uploaded" ||
      asset.GetNamedNumber(L"size", 0) != offer.zipBytes ||
      winrt::to_string(asset.GetNamedString(L"name", L"")) != "ctSpaces" + offer.version + ".zip" ||
      winrt::to_string(asset.GetNamedString(L"digest", L"")) != "sha256:" + offer.zipHash ||
      wstring_view(asset.GetNamedString(L"browser_download_url", L"")) != expectedUrl)
    return invalid;
  return {Status::Available, std::move(offer)};
}

uint32_t U16(Buffer data, size_t at) {
  return static_cast<uint32_t>(data[at]) | (static_cast<uint32_t>(data[at + 1]) << 8);
}
uint32_t U32(Buffer data, size_t at) {
  return U16(data, at) | (U16(data, at + 2) << 16);
}

// Accept only the two single-entry ZIP layouts produced by the release packager.
// No extraction paths, data descriptors, extra fields, Zip64 or additional files.
bool Extract(Buffer zip, const Offer &offer, Bytes &out) {
  constexpr size_t local = 30 + File.size(), central = 46 + File.size(), tail = 22;
  if (zip.size() <= local + central + tail || zip.size() > MaxPackage ||
      !offer.exeBytes || offer.exeBytes > MaxApplication ||
      !Matches(zip, offer.zipBytes, offer.zipHash)) return false;
  const auto e = zip.size() - tail, c = e - central;
  const auto compressed = c - local;
  const auto method = U16(zip, 8);
  if (U32(zip, 0) != 0x04034b50 || U32(zip, c) != 0x02014b50 ||
      U32(zip, e) != 0x06054b50 || U32(zip, e + 4) || U16(zip, e + 8) != 1 ||
      U16(zip, e + 10) != 1 || U32(zip, e + 12) != central ||
      U32(zip, e + 16) != c || U16(zip, e + 20) || U32(zip, c + 42) ||
      U16(zip, c + 34) || (U16(zip, 6) & ~0x0806u) ||
      (method != 8 && method != 0) || U32(zip, 18) != compressed ||
      U32(zip, 22) != offer.exeBytes || U16(zip, 26) != File.size() ||
      U16(zip, 28) || U16(zip, c + 32) ||
      std::memcmp(zip.data() + 4, zip.data() + c + 6, 26) ||
      std::memcmp(zip.data() + 30, File.data(), File.size()) ||
      std::memcmp(zip.data() + c + 46, File.data(), File.size()))
    return false;
  Bytes candidate(offer.exeBytes);
  if (method == 0) {
    if (compressed != candidate.size()) return false;
    std::memcpy(candidate.data(), zip.data() + local, compressed);
  } else {
    CMyComPtr<ISequentialInStream> in;
    Create_BufInStream_WithReference(zip.data() + local, compressed, nullptr, &in);
    auto *sink = new CBufPtrSeqOutStream;
    CMyComPtr<ISequentialOutStream> output = sink;
    sink->Init(candidate.data(), candidate.size());
    auto *decoder = new NCompress::NDeflate::NDecoder::CCOMCoder;
    CMyComPtr<ICompressCoder> coder = decoder;
    decoder->Set_NeedFinishInput(true);
    const UInt64 inputBytes = compressed, outputBytes = candidate.size();
    if (coder->Code(in, output, &inputBytes, &outputBytes, nullptr) != S_OK ||
        sink->GetPos() != candidate.size()) return false;
  }
  if (!MatchesApplication(candidate, offer)) return false;
  out.swap(candidate);
  return true;
}


// The release API never redirects. A public asset can redirect once to a GitHub
// download host. Do not parse or follow a URL supplied by release notes.
bool AssetRedirect(wstring_view value, wstring &server, wstring &path) {
  if (!value.starts_with(L"https://") || value.size() > 8192 ||
      value.find_first_of(L"\\#") != value.npos ||
      std::any_of(value.begin(), value.end(), [](wchar_t c) { return c < 33 || c > 126; }))
    return false;
  value.remove_prefix(8);
  const auto slash = value.find(L'/');
  if (slash == value.npos || slash + 1 == value.size() || value[slash + 1] == L'/') return false;
  const auto host = value.substr(0, slash);
  if (host != L"release-assets.githubusercontent.com" &&
      host != L"objects.githubusercontent.com" &&
      host != L"github-releases.githubusercontent.com") return false;
  server.assign(host);
  path.assign(value.substr(slash));
  return true;
}

struct WebCloser {
  void operator()(HINTERNET h) const noexcept { if (h) WinHttpCloseHandle(h); }
};
using WebHandle = std::unique_ptr<void, WebCloser>;
constexpr DWORD MetadataLimit = 512 * 1024;

bool Get(bool asset, const Offer &offer, Bytes &response, std::stop_token stop) {
  const auto start = GetTickCount64();
  auto expired = [&] {
    return stop.stop_requested() || GetTickCount64() - start > (asset ? 120000ull : 15000ull);
  };
  if (expired()) return false;
  WebHandle session(WinHttpOpen(L"ctSpaces", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
  if (!session || !WinHttpSetTimeouts(session.get(), 4000, 5000, 5000, asset ? 15000 : 5000))
    return false;
  auto server = asset ? wstring(Domain) : wstring(L"api.github.com");
  auto path = asset ? AssetPath(offer) : wstring(Latest);
  const DWORD limit = asset ? offer.zipBytes : MetadataLimit;
  for (unsigned attempt = 0; attempt < 2 && !expired(); ++attempt) {
    WebHandle connection(WinHttpConnect(session.get(), server.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) return false;
    WebHandle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH));
    DWORD disabled = WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES |
                     WINHTTP_DISABLE_REDIRECTS;
    DWORD privacy = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    const auto headers = asset ? L"Accept: application/octet-stream\r\n"
                               : L"Accept: application/vnd.github+json\r\n";
    if (!request ||
        !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
        !WinHttpSetOption(request.get(), WINHTTP_OPTION_AUTOLOGON_POLICY, &privacy, sizeof(privacy)) ||
        expired() ||
        !WinHttpSendRequest(request.get(), headers, static_cast<DWORD>(-1L),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        expired() || !WinHttpReceiveResponse(request.get(), nullptr)) return false;
    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
      return false;
    if (asset && !attempt && (status == 302 || status == 307)) {
      std::array<wchar_t, 8193> redirect{};
      DWORD bytes = sizeof(redirect);
      if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                               redirect.data(), &bytes, WINHTTP_NO_HEADER_INDEX) ||
          !AssetRedirect({redirect.data(), bytes / sizeof(wchar_t)}, server, path)) return false;
      continue;
    }
    if (status != 200) return false;
    DWORD length = 0;
    size = sizeof(length);
    if (WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &length, &size, WINHTTP_NO_HEADER_INDEX) &&
        (length > limit || (asset && length != limit))) return false;
    Bytes buffer;
    buffer.reserve(asset ? limit : std::min(length, limit));
    std::array<unsigned char, 32768> block{};
    while (!expired()) {
      DWORD got = 0;
      if (!WinHttpReadData(request.get(), block.data(), static_cast<DWORD>(block.size()), &got) ||
          got > limit - buffer.size()) return false;
      if (!got) {
        if (buffer.empty() || (asset && buffer.size() != limit)) return false;
        response.swap(buffer);
        return true;
      }
      buffer.insert(buffer.end(), block.data(), block.data() + got);
    }
  }
  return false;
}

template<class Transport>
Result FindLatest(std::stop_token stop, string_view current, string_view point, Transport get) {
  Bytes body;
  if (stop.stop_requested()) return {Status::Cancelled, {}};
  if (!get(false, Offer{}, body, stop))
    return {stop.stop_requested() ? Status::Cancelled : Status::Unavailable, {}};
  if (stop.stop_requested()) return {Status::Cancelled, {}};
  try {
    return InspectRelease({reinterpret_cast<const char *>(body.data()), body.size()}, current, point);
  } catch (...) { return {Status::Invalid, {}}; }
}

template<class Transport>
Status FetchVerified(string_view receipt, Bytes &exe, std::stop_token stop,
                     string_view current, string_view point, Transport get) {
  exe.clear();
  if (stop.stop_requested()) return Status::Cancelled;
  Offer approved;
  if (!ParseReceipt(receipt, point, approved) || !Newer(approved.version, current))
    return Status::Invalid;
  Bytes zip, verified;
  if (!get(true, approved, zip, stop))
    return stop.stop_requested() ? Status::Cancelled : Status::Unavailable;
  if (stop.stop_requested()) return Status::Cancelled;
  if (!Extract(zip, approved, verified)) return Status::Invalid;
  if (stop.stop_requested()) return Status::Cancelled;
  exe.swap(verified);
  return Status::Available;
}
} // namespace

bool Newer(std::string_view proposed, std::string_view installed) noexcept {
  Part next{}, previous{};
  return Version(proposed, next) && Version(installed, previous) && next > previous;
}

bool Authenticate(std::string_view receipt, Offer &offer) noexcept {
  try { return ParseReceipt(receipt, SigningPoint, offer); }
  catch (...) { return false; }
}

bool MatchesApplication(std::span<const unsigned char> bytes, const Offer &offer) noexcept {
  return Matches(bytes, offer.exeBytes, offer.exeHash);
}

Result Check(std::stop_token stop) noexcept {
  if (stop.stop_requested()) return {Status::Cancelled, {}};
  try {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    struct EndApartment { ~EndApartment() { winrt::uninit_apartment(); } } cleanup;
    return FindLatest(stop, CTSPACES_VERSION_TEXT, SigningPoint, Get);
  } catch (...) { return {}; }
}

Status Download(std::string_view receipt, Bytes &verifiedExe, std::stop_token stop) noexcept {
  try {
    return FetchVerified(receipt, verifiedExe, stop, CTSPACES_VERSION_TEXT, SigningPoint, Get);
  } catch (...) {
    verifiedExe.clear();
    return Status::Unavailable;
  }
}
} // namespace ctspaces_update
