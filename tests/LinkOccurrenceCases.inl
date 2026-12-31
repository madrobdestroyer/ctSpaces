// Markdown link identity belongs to the complete caption, independent of
// formatting runs. Corresponding RichEdit tests exercise native conversion.
static void LinkOccurrences() {
  const std::wstring target = L"https://example.test/page?v=2&a=3";
  const std::wstring second = L"https://example.test/page?v=4";
  const auto link = [](const std::wstring &label, const std::wstring &url) {
    return L"[" + label + L"](" + url + L")";
  };
  struct Example { const char *name; const wchar_t *markup, *plain; };
  const Example captions[] = {
    {"styled-middle",L"Go **here** now",L"Go here now"},
    {"styled-start",L"*Read* more",L"Read more"},
    {"styled-end",L"See ~~closed~~",L"See closed"},
    {"styled-code",L"Use `Ctrl+S` first",L"Use Ctrl+S first"},
    {"styled-switch",L"**Left** and *right*",L"Left and right"},
    {"styled-supplementary",L"\U0001f4c1 **r\u00e9sum\u00e9** \u6771\u4eac",L"\U0001f4c1 r\u00e9sum\u00e9 \u6771\u4eac"},
    {"styled-escaped",L"A \\[x\\] and **B**",L"A [x] and B"},
    {"styled-brackets",L"Part [I] `v(1)`",L"Part [I] v(1)"},
    {"bold-caption",L"**all**",L"all"},
    {"plain-caption",L"Plain",L"Plain"}
  };
  for(const auto &c:captions) {
    Case(c.name);
    const std::wstring prefix=L"Visit \U0001f680 ", label=c.plain;
    const auto result=md::Parse(prefix+link(c.markup,target)+L".");
    const auto shown=md::Render(result.document);
    Check(result.ok && result.warnings.empty() && shown.ok && shown.plain==prefix+label+L".",
          "Render the exact text with no formatting characters left behind");
    Check(shown.links.size()==1 && shown.links[0].first==prefix.size() &&
          shown.links[0].last==prefix.size()+label.size() && shown.links[0].label==label &&
          shown.links[0].url==target,"Mixed text styles in one label still represent one clickable occurrence");
    std::wstring saved,error;
    const bool ok=md::Write(result.document,saved,error);
    const auto loaded=md::Parse(saved);
    const auto next=md::Render(loaded.document);
    Check(ok && loaded.ok && md::Canonical(result.document)==md::Canonical(loaded.document) &&
          next.links.size()==1 && next.links[0].label==label && next.links[0].url==target,
          "Markdown export and reimport keep a single binding, style changes and target");
  }
  const Example adjacent[]={
    {"adjacent-same-target",L"First",L"Second"},
    {"adjacent-same-label",L"go",L"go"},
    {"adjacent-supplementary",L"\U0001f680",L"\U0001f681"},
    {"adjacent-combining",L"Caf\u00e9",L"Cafe\u0301"},
    {"adjacent-different-targets",L"one",L"two"}};
  for(const auto &c:adjacent) {
    Case(c.name);
    const std::wstring a=c.markup, b=c.plain;
    const auto &other=(&c==&adjacent[std::size(adjacent)-1])?second:target;
    const auto result=md::Parse(link(a,target)+link(b,other));
    const auto verify=[&](const md::Rendered &shown) {
      return shown.ok && shown.plain==a+b && shown.links.size()==2 &&
          shown.links[0].label==a && shown.links[0].url==target && shown.links[0].first==0 &&
          shown.links[0].last==a.size() && shown.links[1].label==b && shown.links[1].url==other &&
          shown.links[1].first==a.size() && shown.links[1].last==a.size()+b.size();
    };
    Check(result.ok && verify(md::Render(result.document)), "Keep adjacent link occurrences independently addressable");
    std::wstring saved,error;
    Check(md::Write(result.document,saved,error) && verify(md::Render(md::Parse(saved).document)),
          "Reimport preserves both adjacent occurrences even if their URLs match");
  }
  const Example blank[]={
    {"empty-label",L"",L""},{"space-label",L" ",L""},{"tab-label",L"\t",L""},{"empty-label-between",L"",L"x "},
    {"blank-label-between",L"   ",L"before "}};
  for(const auto &c:blank) {
    Case(c.name);
    const std::wstring source=std::wstring(c.plain)+link(c.markup,target)+L" next "+link(L"read",second);
    const auto result=md::Parse(source);
    const auto shown=md::Render(result.document);
    Check(result.ok && !result.warnings.empty() && shown.ok &&
          shown.plain==std::wstring(c.plain)+link(c.markup,target)+L" next read",
          "An invisible link label preserves the pasted Markdown and reports the unsupported link");
    Check(shown.links.size()==1 && shown.links.front().label==L"read" && shown.links.front().url==second &&
          shown.links.front().last==shown.plain.size(),"Only the visible link has a clickable range");
  }
}
