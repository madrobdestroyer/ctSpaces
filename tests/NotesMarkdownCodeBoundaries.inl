// Inline punctuation is part of the code sample, including inside a
// formatted run or a link label. Check what the user sees and can reopen.
static void CodeBoundaries() {
  using namespace notes_markdown;
  struct Example {
    const char *name;
    const wchar_t *input;
    const wchar_t *code;
    unsigned style;
    bool linked;
  };
  static constexpr Example samples[] = {
    {"bold-wildcard", L"**`src/**/page`**", L"src/**/page", Bold, false},
    {"italic-product", L"*`x*y`*", L"x*y", Italic, false},
    {"strike-example", L"~~`a~~b`~~", L"a~~b", Strike, false},
    {"bold-italic-example", L"***`a***b`***", L"a***b", Bold|Italic, false},
    {"italic-underscore", L"_`name_1_x_2_.txt`_", L"name_1_x_2_.txt", Italic, false},
    {"bold-underscore", L"__`a__+b`__", L"a__+b", Bold, false},
    {"link-example", L"[`](sample)`](https://example.test/help)", L"](sample)", 0, true},
    {"multitick-bold", L"**``x`**z``**", L"x`**z", Bold, false},
    {"nested-link-format", L"[**`a**b`**](https://example.test/help)", L"a**b", Bold, true},
    {"backslash-before-close", L"*`C:\\one\\*.*\\`*", L"C:\\one\\*.*\\", Italic, false},
    {"ordinary-linked-code", L"[`go()`](https://example.test/help)", L"go()", 0, true},
    {"unicode-bold", L"**`\U0001F680 notes`**", L"\U0001F680 notes", Bold, false}
  };
  for (const auto &sample : samples) {
    std::cout << "MARKDOWN_BOUNDARY " << sample.name << std::endl;
    const std::wstring url = sample.linked ? L"https://example.test/help" : L"";
    const auto parsed = Parse(sample.input);
    const auto rendered = Render(parsed.document);
    Check(parsed.ok && parsed.warnings.empty() && rendered.ok && rendered.plain == sample.code,
          "A nested code sample shows exactly its literal text");
    const Span expected{sample.code, url, sample.style | Code};
    Check(parsed.document.blocks.size() == 1 && parsed.document.blocks[0].spans.size() == 1 &&
              parsed.document.blocks[0].spans[0] == expected,
          "The outer emphasis and the code style apply to the complete sample");
    Check(sample.linked ? (rendered.links.size() == 1 && rendered.links[0].url == url &&
              rendered.links[0].label == sample.code && rendered.links[0].first == 0 &&
              rendered.links[0].last == expected.text.size()) : rendered.links.empty(),
          "A link around code keeps its target, label and character offsets");
    Document doc;
    doc.blocks.emplace_back().spans.push_back(expected);
    std::wstring output, error;
    const bool written = Write(doc, output, error);
    const auto reopened = Parse(output);
    Check(written && error.empty() && reopened.ok && Canonical(doc) == Canonical(reopened.document),
          "Exported code with emphasis or a link reopens with its original formatting");
  }
}
