static void Edge(unsigned index) {
  using namespace notes_markdown;
  struct Example {
    const char *label;
    const wchar_t *source;
    const wchar_t *plain;
    const wchar_t *code;
    const wchar_t *link;
    bool warning;
  };
  static constexpr Example examples[] = {
    {"directory-ending-backslash", L"Use `C:\\Temp\\` today", L"Use C:\\Temp\\ today", L"C:\\Temp\\", L"", false},
    {"longer-run-inside-code", L"A `x``y` test", L"A x``y test", L"x``y", L"", false},
    {"comparison-inside-code", L"Try `a < b` here", L"Try a < b here", L"a < b", L"", false},
    {"image-example-inside-code", L"See `![sample](path)` here", L"See ![sample](path) here", L"![sample](path)", L"", false},
    {"table-example-inside-code", L"A `| --- |` token", L"A | --- | token", L"| --- |", L"", false},
    {"reference-inside-code", L"Try `[ref]: text` first", L"Try [ref]: text first", L"[ref]: text", L"", false},
    {"markup-outside-code", L"`a` <b>label</b>", L"`a` <b>label</b>", L"", L"", true},
    {"escaped-tick-and-path", L"\\` then ``x`y`` [Go](https://example.test/a_(1))", L"` then x`y Go", L"x`y", L"Go", false},
    {"unicode-checklist-link", L"+ [X] \U0001f680 `fn()` [\u6771\u4eac](https://example.test/a_(1))\r\n", L"\u2611\u2003\U0001f680 fn() \u6771\u4eac\r", L"fn()", L"\u6771\u4eac", false},
    {"unclosed-code-literal", L"Try ``start` end", L"Try ``start` end", L"", L"", false},
  };
  const auto &example = examples[index - 1];
  const auto parsed = Parse(example.source);
  Check(parsed.ok && parsed.document.blocks.size() == 1, "A single Markdown line parses");
  const auto rendered = Render(parsed.document);
  Check(rendered.ok && client_notes::ValidRichText(rendered.rtf), "The rendered RTF is usable");
  Check(rendered.plain == example.plain, "The note shows the complete expected text");
  Check(!parsed.warnings.empty() == example.warning, "Warnings distinguish code from actual markup");
  std::wstring code;
  for (const auto &span : parsed.document.blocks[0].spans)
    if (span.style & Code)
      code += span.text;
  Check(code == example.code, "Inline code keeps its exact contents and style");
  Check(rendered.links.size() == (*example.link ? 1u : 0u), "Only the intended web link is active");
  if (*example.link) {
    const auto &link = rendered.links.front();
    Check(link.url == L"https://example.test/a_(1)" && link.label == example.link &&
              rendered.plain.substr(link.first, link.last - link.first) == link.label,
          "The link label, UTF-16 offsets and parenthesized URL survive together");
  }
  std::wstring saved, error;
  Check(Write(parsed.document, saved, error) && error.empty(), "Canonical export succeeds");
  const auto again = Parse(saved);
  Check(again.ok && Canonical(again.document) == Canonical(parsed.document),
        "Reimport preserves literal text, inline code and links");
  std::cout << "MARKDOWN_EDGE " << example.label << '\n'
            << "Markdown edge: " << checks << " checks, 0 failures.\n";
}
