static void MarkdownAddresses() {
  struct Input {const char *label; const wchar_t *syntax,*display,*target;};
  constexpr Input rows[]={
    {"ipv6-port",L"[next](https://[::1]:8080/a)",L"next",L"https://[::1]:8080/a"},
    {"ipv6-query",L"[next](http://[2001:db8::1]:80/?x=5)",L"next",L"http://[2001:db8::1]:80/?x=5"},
    {"escaped-exclamation",L"Now\\![next](https://example.test)",L"Now!next",L"https://example.test"},
    {"double-exclamation",L"!!\\![next](https://example.test)",L"!!!next",L"https://example.test"},
    {"angle-unpaired-close",L"[next](<https://example.test/1)2>)",L"next",L"https://example.test/1)2"},
    {"angle-unpaired-open",L"[next](<https://example.test/1(2>)",L"next",L"https://example.test/1(2"},
    {"ordinary-escaped-close",L"[next](https://example.test/1\\)2)",L"next",L"https://example.test/1)2"},
    {"angle-ipv6",L"[next](<https://[::1]:443/a>)",L"next",L"https://[::1]:443/a"},
    {"ordinary-image",L"![alt](https://example.test/a)",nullptr,nullptr},
    {"raw-html-label",L"[<span>alt</span>](https://example.test/a)",nullptr,nullptr},
    {"raw-html-after",L"[next](https://[::1]:8080/a) <b>raw</b>",nullptr,nullptr},
    {"reference-link",L"[title]: https://example.test/a",nullptr,nullptr},
    {"angle-nonweb",L"[next](<ftp://example.test/a>)",nullptr,nullptr},
    {"escaped-slash-image",L"\\\\![alt](https://example.test/a)",nullptr,nullptr}
  };
  for(const auto &row:rows) {
    Case(row.label);
    const auto parsed=md::Parse(row.syntax);
    const auto view=md::Render(parsed.document);
    const bool positive=row.target!=nullptr;
    Check(parsed.ok && view.ok && parsed.warnings.empty()==positive,"Supported links can be distinguished from images and HTML");
    Check(view.plain==(positive?row.display:row.syntax),"The visible label or literal fallback is exact");
    Check(positive ? view.links.size()==1 && view.links.front().url==row.target &&
          view.links.front().label==L"next" && view.links.front().last==view.plain.size() :
          view.links.empty(),"Click targets and fallback boundaries agree");
    if(positive) {
      std::wstring text,error;
      Check(md::Write(parsed.document,text,error) && md::Render(md::Parse(text).document).links.size()==1,
            "The supported destination survives native Markdown export and re-import");
    }
  }
}
