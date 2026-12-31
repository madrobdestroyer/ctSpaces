// Exercises the production release parser and archive decoder without contacting
// GitHub or trusting a fixture key in shipped builds. Run tests/Test-Updates.ps1.
#define NOMINMAX
#include "../3p/7zip/CPP/Common/MyInitGuid.h"
#include "../UpdateService.cpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace ctspaces_update;

static unsigned assertions;
static void Require(bool success, const char *name) {
  if (!success) throw std::runtime_error(name);
  ++assertions;
}

static Bytes Read(const fs::path &path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("missing update fixture");
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

static std::string Text(const fs::path &path) {
  auto b = Read(path);
  return {b.begin(), b.end()};
}

static std::string DigestOf(const Bytes &b) {
  Digest hash{};
  Require(Sha256(b, hash), "hash test fixture");
  constexpr char digits[] = "0123456789abcdef";
  std::string s;
  for (auto v : hash) {
    s.push_back(digits[v >> 4]);
    s.push_back(digits[v & 15]);
  }
  return s;
}

static void Run(const fs::path &folder) {
  const auto key = Text(folder / "test-point.txt");
  const auto json = Text(folder / "release.json");
  const auto zip = Read(folder / "package.zip");
  const auto app = Read(folder / "dist/x64/Release/ctSpaces.exe");
  constexpr auto before = "0.0.0.1";
  Require(key.size() == 128 && key != SigningPoint, "test identity must be separate");
  Require(Newer("6.10.0.0", "6.9.999.0") && Newer("7.0.0.0", "6.65535.0.1"), "numeric versions");
  for (auto invalid : {"6.5", "7.0.1.2.3", "07.0.0.0", "7..0.1", "v7.0.0.0",
                       "7.0.65536.0", "7.-1.0.0", "7.0.0.0 ", "7.0.0.0-beta", "", "6.5.0.0"})
    Require(!Newer(invalid, "6.5.0.0"), "reject invalid version or replay");
  Require(!Newer("7.0.0.0", "unknown"), "require installed version");

  auto inspect = [&](std::string_view data, std::string_view installed = "0.0.0.1") {
    auto local = [&](bool asset, const Offer &, Bytes &result, std::stop_token) {
      Require(!asset, "no ZIP before acceptance");
      result.assign(data.begin(), data.end());
      return true;
    };
    return FindLatest({}, installed, key, local);
  };
  const auto release = inspect(json);
  Require(release.status == Status::Available, "trusted release");
  const auto &offer = release.offer;
  Require(offer.version == CTSPACES_VERSION_TEXT, "version must match");
  Require(inspect(json, CTSPACES_VERSION_TEXT).status == Status::Current, "current");
  Require(inspect(json, "65535.0.0.0").status == Status::Current, "no downgrade");
  Offer unused;
  Require(!Authenticate(offer.receipt, unused), "production verifier must reject test signature");
  Require(!ParseReceipt(offer.receipt + ":extra", key, unused), "trailing fields");
  Require(!ParseReceipt(offer.receipt.substr(1), key, unused), "wrong protocol");
  for (size_t i = 0; i < offer.receipt.size(); ++i) {
    auto damaged = offer.receipt;
    damaged[i] = damaged[i] == '0' ? '1' : '0';
    Require(!ParseReceipt(damaged, key, unused), "single-character tamper");
  }
  for (const auto &bad : {std::string{}, std::string("non-json"), std::string("{}"),
                          std::string(512 * 1024 + 1, 'a'), json + '\0', json.substr(0, json.size()/2)})
    Require(inspect(bad).status == Status::Invalid, "malformed release");
  auto change = [&](const std::string &needle, const std::string &replacement) {
    auto invalid = json;
    auto pos = invalid.find(needle);
    Require(pos != invalid.npos, "expected manifest field");
    invalid.replace(pos, needle.size(), replacement);
    Require(inspect(invalid).status == Status::Invalid, "reject changed metadata");
  };
  change("\"draft\":false", "\"draft\":true");
  change("\"prerelease\":false", "\"prerelease\":true");
  change("\"tag_name\":\"v", "\"tag_name\":\"x");
  change("\"assets\":[", "\"assets\":[{},");
  change("https://github.com/", "https://example.invalid/");
  change("/releases/download/", "/different/");
  change("sha256:", "other:");
  change("\"name\":\"ctSpaces", "\"name\":\"different");
  change("\"size\":", "\"size\":9");
  change("\"uploaded\"", "\"pending\"");
  change("<!-- ", " ");
  change(" -->", " -->ctspaces-update-v1:");
  change(offer.receipt, "");
  std::wstring host, path;
  Require(AssetRedirect(L"https://release-assets.githubusercontent.com/file?a=1&b=2", host, path) &&
          host == L"release-assets.githubusercontent.com" && path == L"/file?a=1&b=2", "allowed CDN");
  for (auto url : {L"https://example.invalid/file", L"http://release-assets.githubusercontent.com/file",
                   L"https://objects.githubusercontent.com@invalid/file",
                   L"https://objects.githubusercontent.com.invalid/file",
                   L"https://objects.githubusercontent.com:1234/file",
                   L"https://objects.githubusercontent.com//file",
                   L"https://objects.githubusercontent.com/\\foo",
                   L"https://objects.githubusercontent.com/file#fragment",
                   L"https://objects.githubusercontent.com/file\r\nX-Foo: header"})
    Require(!AssetRedirect(url, host, path), "reject untrusted redirect");
  unsigned calls = 0;
  bool broken = false;
  auto send = [&](bool asset, const Offer &item, Bytes &result, std::stop_token) {
    Require(asset && item.receipt == offer.receipt, "GET constrained to approved release");
    ++calls;
    result = zip;
    if (broken) result[result.size()/2] ^= 1;
    return true;
  };
  auto offline = [](bool, const Offer &, Bytes &, std::stop_token) { return false; };
  Require(FindLatest({}, before, key, offline).status == Status::Unavailable, "offline check");
  Bytes output{123};
  std::stop_source stopped;
  stopped.request_stop();
  Require(Check(stopped.get_token()).status == Status::Cancelled, "cancel check");
  Require(Download(offer.receipt, output, stopped.get_token()) == Status::Cancelled &&
          output.empty(), "cancel download");
  Require(FetchVerified(offer.receipt, output, {}, before, key, offline) == Status::Unavailable, "offline download");
  Require(FetchVerified(offer.receipt, output, {}, offer.version, key, send) == Status::Invalid &&
          !calls, "reject replay before download");
  Require(Download(offer.receipt, output, {}) == Status::Invalid && output.empty(), "foreign key blocked");
  Require(FetchVerified(offer.receipt, output, {}, before, key, send) == Status::Available &&
          calls == 1 && output == app, "verified archive round trip");
  broken = true;
  Require(FetchVerified(offer.receipt, output, {}, before, key, send) == Status::Invalid &&
          output.empty(), "changed archive blocked");
  auto different = offer;
  different.exeHash[0] = different.exeHash[0] == '0' ? '1' : '0';
  Require(!Extract(zip, different, output), "wrong executable hash");
  auto invalidZip = [&](const Bytes &bytes) {
    Offer altered = offer;
    altered.zipBytes = static_cast<uint32_t>(bytes.size());
    altered.zipHash = DigestOf(bytes);
    Require(!Extract(bytes, altered, output) && output.empty(), "reject invalid ZIP structure");
  };
  invalidZip(Bytes(100));
  for (auto at : std::array<size_t, 15>{0, 6, 8, 18, 22, 26, 28, 30, zip.size()-1, zip.size()-6,
                                        zip.size()-10, zip.size()-14, zip.size()-22, zip.size()-23, zip.size()-80}) {
    auto invalid = zip;
    invalid[at] ^= 1;
    invalidZip(invalid);
  }
  auto invalid = zip;
  invalid[30] = '.';
  invalid[31] = '.';
  invalid[32] = '/';
  invalidZip(invalid);
  invalid = zip;
  invalid.push_back(0);
  invalidZip(invalid);
  Require(Extract(zip, offer, output) && output == app, "decoder remains usable");
}

int wmain(int argc, wchar_t **argv) {
  try {
    if (argc != 2) throw std::runtime_error("Run through Test-Updates.ps1");
    winrt::init_apartment();
    Run(argv[1]);
    winrt::uninit_apartment();
    std::cout << "PASS " << assertions << " update service checks\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "FAIL after " << assertions << " checks: " << e.what() << '\n';
    return 1;
  } catch (...) {
    std::cerr << "FAIL unexpected decoder or Windows error\n";
    return 1;
  }
}
