// Each row couples a different client spelling with a browser title form,
// local link label and punctuation in the target. Row zero is the pilot.
struct WorkflowSample {
  const char *name;
  const wchar_t *client,*brand,*suffix,*label,*delim,*path;
};
static constexpr WorkflowSample samples[]={
    {"pilot-office",L"Office",L"Chrome",L" - Google Chrome",L"pilot",L"*",L"Pilot?team=*"},
    {"precomposed",L"Bureau Qu\u00e9bec",L"Edge",L" - Microsoft Edge",L"L\u2019\u00e9quipe",L"**",L"r(**).aspx"},
    {"combining",L"Cafe\u0301",L"Firefox",L" \u2014 Mozilla Firefox",L"De\u0301tail",L"*",L"wiki(a*b)"},
    {"emoji",L"Site \U0001f680",L"Brave",L" - Brave",L"Board \U0001f9f0",L"~~",L"items/~~archived"},
    {"apostrophe",L"'Support'",L"Edge",L" - Microsoft\u200bEdge",L"O'Brien",L"***",L"x?op=***"},
    {"equals",L"Ops=West",L"Chrome",L" - Google Chrome",L"Status = 1",L"_",L"a/_/b"},
    {"dash",L"-Projects",L"Brave",L" - Brave Browser",L"Task - Run",L"__",L"x?q=__"},
    {"bracket",L"Team [A]",L"Firefox",L" - Mozilla Firefox",L"Help [QA]",L"**",L"v2/**#top"},
    {"ampersand",L"A & B",L"Edge",L" - Microsoft \u200bEdge",L"Check & Go",L"~~",L"r?show=~~&n=9"},
    {"semicolon",L"Desk;North",L"Chrome",L" - Google Chrome",L"A;B",L"*",L"v1/%20?a=*"},
    {"japanese",L"\u6771\u4eac\u652f\u5e97",L"Edge",L" - Microsoft\u200b Edge",L"\u30b5\u30dd\u30fc\u30c8",L"___",L"___sitemap"}
};
#include "GuideWelcomeRounds.inl"
#include "BrowserProfileRounds.inl"
#include "NotebookLinkRounds.inl"
#include "ClientSettingRounds.inl"
static void WorkflowRound(const std::string &mode,const fs::path &root) {
  const auto dash=mode.find('-');
  if(dash==std::string::npos)throw std::runtime_error("Missing workflow number");
  const auto group=mode.substr(0,dash),index=mode.substr(dash+1);
  if (index!="10" && (index.size()!=1 || index.front()<'0' || index.front()>'9'))
    throw std::runtime_error("Unknown workflow number");
  const auto n=static_cast<unsigned>(std::stoul(index));
  const auto &row=samples[n];
  if(group=="activity"){ActivityRound(root,n);return;}
  Case(group+"-"+row.name);
  if(group=="titles")TitleRound(row,n);
  else if(group=="firefox")FirefoxRound(root,row,n);
  else if(group=="chromium")ChromiumRound(root,row,n);
  else if(group=="markdown")MarkdownRound(row,n);
  else if(group=="notebook")NotebookRound(root,row,n);
  else if(group=="guide")GuideRound(root,row,n);
  else if(group=="config")ConfigRound(root,row,n);
  else if(group=="layout")TabLayoutRound(root,row,n);
  else if(group=="shortcuts")ShortcutRound(row,n);
  else throw std::runtime_error("Unknown workflow group");
}
