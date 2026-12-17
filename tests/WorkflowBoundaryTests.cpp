// Hidden, native regression checks. File tests only use new child directories
// under the isolated process temp directory supplied by the test controller.
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include "../BrowserPreferencesJson.h"
#include "../BrowserTitle.h"
#include "../ClientActivity.h"
#include "../ClientNameComparison.h"
#include "../ClientNotes.h"
#include "../ClientPreferenceEncoding.h"
#include "../ClientShortcutName.h"
#include "../ClientTabLayout.h"
#include "../ConfigPersistence.h"
#include "../FirefoxPreferences.h"
#include "../GuidedWalkthrough.h"
#include "../NotesMarkdown.h"
#include "../NotesTextTools.h"

namespace {
namespace fs = std::filesystem;
namespace md = notes_markdown;
namespace cp = config_persistence;
namespace bp = browser_preferences;
namespace fx = firefox_preferences;
namespace tab = client_tab_layout;
static int checks, failures, cases;
static void Check(bool ok, const char *what) {
  ++checks;
  if (!ok) ++failures;
  std::cout << (ok ? "PASS " : "FAIL ") << what << std::endl;
}
static void Case(const std::string &name) {
  ++cases;
  std::cout << "WORKFLOW " << name << std::endl;
}
static std::string ReadBytes(const fs::path &p) {
  std::ifstream input(p, std::ios::binary);
  if (!input) throw std::runtime_error("Cannot reopen the fixture");
  return std::string(std::istreambuf_iterator<char>(input), {});
}
static void WriteBytes(const fs::path &p, const std::string &bytes) {
  std::ofstream output(p, std::ios::binary);
  output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  output.close();
  if (!output) throw std::runtime_error("Cannot write fixture");
}
static void Regression(const fs::path &root) {
  struct LinkExample {
    const char *name;
    const wchar_t *delim, *target;
    unsigned style;
  };
  const LinkExample links[] = {
      {"star-url",L"*",L"https://example.test/reports/a*b",md::Italic},
      {"wildcard-url",L"**",L"https://example.test/filter?name=**.txt",md::Bold},
      {"strike-url",L"~~",L"https://example.test/~~archive",md::Strike},
      {"bold-italics-fragment",L"***",L"https://example.test/#***",md::Bold|md::Italic},
      {"underscore-query",L"_",L"https://example.test/jobs?key=report_&n=4",md::Italic},
      {"double-underscore-path",L"__",L"https://example.test/__/docs",md::Bold},
      {"link-parentheses",L"*",L"https://example.test/ticket(a*b)",md::Italic},
      {"ordinary-hyphen",L"**",L"https://example.test/report-12",md::Bold}};
  for (const auto &item : links) {
    Case(item.name);
    const std::wstring syntax = std::wstring(item.delim) + L"See [help](" + item.target + L") today" + item.delim;
    const auto parsed=md::Parse(syntax);
    const auto rendered=md::Render(parsed.document);
    Check(parsed.ok && rendered.ok && parsed.warnings.empty() && rendered.plain==L"See help today",
          "A link address cannot terminate its surrounding emphasis");
    Check(rendered.links.size()==1 && rendered.links[0].url==item.target && rendered.links[0].first==4 &&
          rendered.links[0].last==8 && rendered.links[0].label==L"help", "Preserve exact URL, friendly label and offsets");
    Check(parsed.document.blocks.size()==1 && parsed.document.blocks[0].spans.size()==3 &&
          std::all_of(parsed.document.blocks[0].spans.begin(),parsed.document.blocks[0].spans.end(),
                      [&](const auto &s){return s.style==item.style;}),"All runs keep the surrounding style");
  }
  struct LabelExample {
    const char *name;
    const wchar_t *source,*prefix,*label,*suffix;
    unsigned style;
  };
  const LabelExample labels[]={
    {"ticket-prefix", L"[ticket] see [help](https://example.test)",L"[ticket] see ",L"help",L"",0},
    {"status-prefix", L"[x] [open](https://example.test) now",L"[x] ",L"open",L" now",0},
    {"square-prefix", L"[] [fix](https://example.test)",L"[] ",L"fix",L"",0},
    {"language-prefix", L"[\u65e5\U0001f680] [site](https://example.test)",L"[\u65e5\U0001f680] ",L"site",L"",0},
    {"bracket-in-label", L"[open [english]](https://example.test)",L"",L"open [english]",L"",0},
    {"angle-target", L"[help](<https://example.test>)",L"",L"help",L"",0},
    {"emphasis-in-link", L"*See [**docs**](https://example.test) now*",L"See ",L"docs",L" now",md::Bold|md::Italic},
    {"strike-in-link", L"~~done [~~open~~](https://example.test) now~~",L"done ",L"open",L" now",md::Strike},
    {"escaped-bracket-label",L"[right\\] next](https://example.test)",L"",L"right] next",L"",0},
    {"status-without-link",L"[status] not (a link) [go](https://example.test)",L"[status] not (a link) ",L"go",L"",0}};
  for(const auto &item:labels) {
    Case(item.name);
    const auto parsed=md::Parse(item.source);
    const auto shown=md::Render(parsed.document);
    const auto start=std::wstring_view(item.prefix).size();
    Check(parsed.ok && parsed.warnings.empty() && shown.ok &&
          shown.plain==std::wstring(item.prefix)+item.label+item.suffix,
          "Leave unlinked labels and text around the link alone");
    Check(shown.links.size()==1 && shown.links[0].first==start &&
          shown.links[0].last==start+wcslen(item.label) && shown.links[0].label==item.label &&
          shown.links[0].url==L"https://example.test", "Only the exact link is clickable");
    Check(!parsed.document.blocks.empty() && std::any_of(parsed.document.blocks[0].spans.begin(),
          parsed.document.blocks[0].spans.end(),[&](const auto &s) {
            return s.text==item.label && s.style==item.style && s.url==L"https://example.test";
          }), "Nested styles are preserved on the link label");
  }
  for (const auto ch : {L'\u00a0',L'\u2003',L'\u2009',L'\u202f',L'\u3000',L' ',L'\t'}) {
    Case("word-space-"+std::to_string(static_cast<unsigned>(ch)));
    const std::wstring text = std::wstring(L"one")+ch+ch+L"two"+ch+L"three";
    const auto count=notes_text_tools::Count(text);
    Check(count.words==3, "Pasted word separators count as whitespace");
    Check(count.characters==text.size() && count.lines==1,"Spaces still count as characters and do not wrap logical lines");
  }
  const auto name=std::wstring(L"Sample client");
  if (!fs::create_directory(root/name)) throw std::runtime_error("Fixture client exists");
  const std::wstring aliases[]={name+L".",name+L" ",name+std::wstring(1,L'\0')+L"extra",name+L"...",L"sample CLIENT"};
  for (size_t i=0;i<std::size(aliases);++i) {
    Case("directory-alias-"+std::to_string(i));
    std::wstring resolved;
    const auto state=cp::ProbeDirectChildDirectory(root,aliases[i],resolved);
    const bool exact=i+1==std::size(aliases);
    Check(exact ? state==cp::DirectChildDirectoryState::Present && resolved==name :
          state==cp::DirectChildDirectoryState::MissingOrInvalid && resolved.empty(),
          "Only a genuine case-insensitive child name may select this client");
  }
  struct BadField {const char *name; const wchar_t *section, *key;};
  const BadField fields[]={
    {"embedded-equals",L"settings",L"mode=other"},
    {"comment-key",L"settings",L";mode"},
    {"whitespace-key",L"settings",L"   "},
    {"trimmed-key",L"settings",L"mode "},
    {"whitespace-section",L"   ",L"mode"},
    {"leading-key-space",L"settings",L" mode"},
    {"leading-section-space",L" settings",L"mode"},
    {"trimmed-section",L"settings ",L"mode"},
    {"section-key",L"settings",L"[mode]"}};
  for(const auto &bad:fields) {
    Case(bad.name);
    const auto config=root/(std::string(bad.name)+".ini");
    const std::string original="[settings]\r\nmode=original\r\n[client]\r\nactive=old\r\n";
    WriteBytes(config,original);
    std::wstring error;
    const bool saved=cp::ApplyIniMutationsAtomically(config,{{L"client",L"active",L"new"},{bad.section,bad.key,L"changed"}},&error);
    wchar_t result[128]{};
    GetPrivateProfileStringW(L"settings",L"mode",L"missing",result,128,config.c_str());
    std::cout << "PROFILE saved=" << saved << " original=" << (std::wstring(result)==L"original")
              << " intact=" << (ReadBytes(config)==original) << std::endl;
    Check(!saved && !error.empty(), "Refuse a key or section that cannot be written as a single INI name");
    Check(ReadBytes(config)==original,"A malformed member leaves all settings unchanged");
  }
}
#include "LinkOccurrenceCases.inl"
#include "ActivityCutoffCases.inl"
#include "MarkdownAddressCases.inl"
#include "WorkflowBoundaryRoundCases.inl"
#include "WorkflowTransitions.inl"
} // namespace
int main(int argc,char **argv) {
  try {
    if(argc!=2)throw std::runtime_error("Choose a workflow selector");
    const auto temp=fs::temp_directory_path();
    if (!temp.is_absolute() || !fs::is_directory(temp))
      throw std::runtime_error("No isolated temporary folder");
    const auto path=temp/(L"ctSpaces-workflow-"+std::to_wstring(GetCurrentProcessId()));
    if(!fs::create_directory(path))throw std::runtime_error("Not a new fixture");
    const std::string mode=argv[1];
    if(mode=="regressions")Regression(path);
    else if(mode=="welcome")WelcomeFlags(path);
    else if(mode=="addresses")MarkdownAddresses();
    else if(mode=="occurrences")LinkOccurrences();
    else if(mode=="cutoffs")ActivityCutoffs();
    else if(mode=="invisible")InvisibleCaptions();
    else if(mode.starts_with("flow-"))TransitionCase(mode,path);
    else WorkflowRound(mode,path);
    std::cout << "WORKFLOW_RESULT mode=" << mode << " cases=" << cases << " checks=" << checks
              << " failures=" << failures << std::endl;
    return failures?1:0;
  } catch(const std::exception &error) {
    std::cerr << "Unexpected fixture error: " << error.what() << std::endl;
    return 2;
  }
}
