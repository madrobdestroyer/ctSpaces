// Exercise the same text at the three entry points. No browser, network or
// desktop clipboard is used.
static void RunAddressComponents(bool checkPasted) {
  struct Input { const char *label;const wchar_t *url;bool valid; };
  const Input inputs[]={
    {"missing-site",L"http://:8000/",false},
    {"absent-host",L"https://:443",false},
    {"negative-port",L"http://intranet:-80",false},
    {"port-typo",L"https://example.test:8O/path",false},
    {"first-oversize-port",L"https://example.test:65536/path",false},
    {"oversize-port",L"http://host:12345678/",false},
    {"two-ports",L"https://example.test:88:43/x",false},
    {"missing-bracket",L"https://[::1/path",false},
    {"empty-brackets",L"https://[]/index",false},
    {"after-bracket",L"http://[::1]abc",false},
    {"bracket-port-typo",L"http://[::1]:8o/",false},
    {"stray-bracket",L"https://example.test]/a",false},
    {"server-without-name",L"https://user@/start",false},
    {"single-letter",L"http://w",true},
    {"single-letter-https",L"https://w",true},
    {"max-port",L"https://intranet:65535",true},
    {"port-with-zeros",L"http://w:000000080/home",true},
    {"ipv6",L"http://[::1]:8000",true},
    {"ipv6-full",L"https://[2001:db8:0:1:2:3:4:5]:65535/docs",true},
    {"ipv6-and-query",L"https://[2001:db8::1]?next=http://a:1234",true},
    {"colon-fragment",L"https://example.test#section:12",true},
    {"colon-query",L"https://example.test?x=1:80&bar=2",true},
    {"colon-path",L"https://example.test/a:456/extra",true},
    {"international",L"http://\u4e1c\u4eac.test:8080/docs",true}
  };
  const Input pasted[]={
    {"copied-nbsp",L"https://west\u00a0office.test/",false},
    {"copied-thin-space",L"https://desk.test/a\u2009b",false},
    {"copied-wide-space",L"https://\u3000/",false},
    {"copied-narrow-space",L"http://west\u202foffice.test/page",false},
    {"copied-figure-space",L"http://\u2007:8000/a",false},
    {"copied-line-separator",L"https://first.test/\u2028https://second.test/",false},
    {"copied-paragraph-separator",L"http://site.test/?x=a\u2029b",false},
    {"copied-next-line",L"http://office.test/a\u0085b",false},
    {"copied-em-space",L"http://host\u2003name.test/",false},
    {"copied-medium-space",L"https://a.test/\u205ftext",false},
    {"copied-zero-width-host",L"http://\u200b:8080/",false},
    {"copied-isolate-host",L"http://\u2066\u2069:80/home",false},
    {"copied-joiner-host",L"https://\u2060/",false},
    {"copied-bom-host",L"https://\ufeff/",false},
    {"copied-encoded",L"https://a.test/alpha%C2%A0bravo",true},
    {"copied-kana",L"https://site.test/\u30c6\u30b9\u30c8",true},
    {"copied-emoji",L"https://desk.test/\U0001f469\u200d\U0001f4bb",true},
    {"copied-accent",L"https://h/cafe\u0301",true}
  };
  const auto examine=[&](const Input &row) {
    const std::wstring text=row.url;
    const bool action=IsValidWebUrl(text), note=ValidNotesUrl(text), markdown=notes_markdown::SafeUrl(text);
    const auto parsed=notes_markdown::Parse(L"[Help]("+text+L")");
    const auto view=notes_markdown::Render(parsed.document);
    const bool mapped=parsed.ok && view.ok && (row.valid?
      view.plain==L"Help" && view.links.size()==1 && view.links[0].url==text :
      view.plain==L"[Help]("+text+L")" && view.links.empty() && !parsed.warnings.empty());
    std::cout<<"COMPONENT "<<row.label<<" url="<<action<<" note="<<note<<" markdown="<<markdown
             <<" literalOrMapped="<<mapped<<" expected="<<row.valid<<"\n";
    Check(action==row.valid,"Shortcut and copied link address components");
    Check(note==row.valid,"Link and ticket text components");
    Check(markdown==row.valid && mapped,"Import accepted links or preserve the literal spelling");
  };
  if(checkPasted) {for(const auto &row:pasted)examine(row);}
  else {for(const auto &row:inputs)examine(row);}
  Check(!g_hGui && !launchRequests && !presentationRequests && !forbiddenPaint,
        "Testing address components makes no launch, paint or presentation requests");
  std::cout<<"Address components: "<<checks<<" checks, "<<failures<<" failures.\n";
}
