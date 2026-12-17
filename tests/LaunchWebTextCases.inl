// Match copied links and shortcut destinations using only the production
// URL validator, the native argument parser and a private message-only HWND.
static void RunWebsiteTextChecks() {
  struct Example { const char *label; const wchar_t *text; bool expected; };
  constexpr Example samples[] = {
      {"space-in-host",L"https://sales team.test/path",false},
      {"empty-host-before-query",L"https://?n=5",false},
      {"empty-host-before-fragment",L"http://#section",false},
      {"tabs-in-authority",L"http://one\ttwo.test",false},
      {"two-copied-addresses",L"https://one.test https://two.test",false},
      {"markdown-address",L"https://example.test/read>more",false},
      {"html-before-path",L"https://example.test/<br>",false},
      {"pasted-tab-in-path",L"https://example.test/one\ttwo",false},
      {"address-plus-caption",L"https://example.test/docs click here",false},
      {"missing-host-with-port",L"https://:443/page",false},
      {"scheme-plus-slashes",L"https:///page",false},
      {"backslash-in-host",L"http://host\\another.test/a",false},
      {"escaped-space",L"https://example.test/sales%20team",true},
      {"numeric-loopback",L"http://127.0.0.1:8080/#a",true},
      {"ipv6-loopback",L"http://[::1]:8080/docs",true},
      {"uppercase-url",L"HTTPS://EXAMPLE.TEST/a?b=%2F",true},
      {"unicode-host",L"https://\u6771\u4eac.test/a",true},
      {"intranet-single-host",L"http://w/services",true},
      {"query-only",L"https://example.test?a=1&b=2",true},
  };
  for (const auto &sample : samples) {
    const bool accepted=IsValidWebUrl(sample.text);
    std::cout<<"WEB_TEXT "<<sample.label<<" accepted="<<accepted<<" expected="<<sample.expected<<'\n';
    Check(accepted==sample.expected,"Only a complete single website can be used for an open-link action");
  }
  Check(!g_hGui && !launchRequests && !presentationRequests && !forbiddenPaint,
        "Website validation makes no presentation or launch requests");
  std::cout<<"Website validation: "<<checks<<" checks, "<<failures<<" failures.\n";
}
static void RunShortcutPair(unsigned index) {
  struct Input {const char *label; const wchar_t *client,*target;BrowserKind browser;};
  constexpr Input inputs[]={
    {"pilot-switch",L"Browser One",L"https://example.test/a?x=123",BrowserKind::Edge},
    {"client-prefix",L"--edge",L"https://example.test/q?client=--browser",BrowserKind::Chrome},
    {"customer-equals",L"Sales=A + B",L"http://office:8000/help#=",BrowserKind::Edge},
    {"international-intranet",L"\u5317\u4eac",L"https://\u6771\u4eac.test/\u5de5\u4f5c",BrowserKind::Firefox},
    {"customer-in-brackets",L"Billing [M]",L"https://example.test/filter?prefix=%5B",BrowserKind::Brave},
    {"supplementary-name",L"Ship \U0001f680",L"https://example.test/new#\U0001f680",BrowserKind::Edge},
    {"combining-spelling",L"Que\u0301bec",L"https://example.test/q?a=&b=a+b",BrowserKind::Chrome},
    {"custom-port",L"West - 01",L"http://[::1]:9080/docs?q=a%20b",BrowserKind::Firefox},
    {"single-host",L"A",L"http://a/tickets?number=0001",BrowserKind::Brave},
    {"customer-switch-text",L"QA --client=North",L"https://example.test/?a=--client=1",BrowserKind::Chrome},
    {"slash-encoded",L"O'Neil",L"HTTPS://EXAMPLE.TEST/one%2Ftwo#three",BrowserKind::Edge},
  };
  if(index>=std::size(inputs)) throw std::runtime_error("Unknown shortcut case");
  const auto &row=inputs[index];
  const std::wstring c=L"--CLIENT"+std::wstring(index%2 ? L"=":L" ")+QuoteCommandLineArgument(row.client);
  const std::wstring u=L"--Url"+std::wstring(index%3 ? L" ":L"=")+QuoteCommandLineArgument(row.target);
  const std::wstring b=L"--Browser="+std::wstring(GetBrowserId(row.browser));
  const std::wstring good=(index%2?u+L" "+c+L" "+b:b+L" "+c+L" "+u);
  const std::wstring ambiguous=good+(index%3==0?L" --client Other":index%3==1?L" --BROWSER firefox":L" --URL=https://other.test");
  const auto parsed=ParseClientLaunchRequest(good);
  Check(parsed && parsed->clientName==row.client && parsed->browser==row.browser &&
        parsed->url==row.target && IsValidWebUrl(parsed->url),"Preserve the exact quoted client, browser and address");
  Check(!ParseClientLaunchRequest(ambiguous),"Refuse the same shortcut with two conflicting options");
  shortcutReceiver=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"Private multi-option test",WS_POPUP,
                                  0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
  RequireOwned(shortcutReceiver);
  g_hGui=shortcutReceiver;
  const auto receive=[](const std::wstring &text){
    COPYDATASTRUCT data{0x43545350,static_cast<DWORD>((text.size()+1)*sizeof(wchar_t)),const_cast<wchar_t *>(text.c_str())};
    return WndProc(shortcutReceiver,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&data))!=FALSE;
  };
  Check(!receive(ambiguous) && shortcutPosts.empty() && !g_pendingClientShortcut,
        "A rejected shortcut leaves the pending slot free");
  Check(receive(good) && shortcutPosts.size()==1 && g_pendingClientShortcut==good,
        "A corrected retry succeeds immediately");
  Check(!receive(good) && shortcutPosts.size()==1 && g_pendingClientShortcut==good,
        "Duplicate delivery cannot evict a valid pending request");
  Check(!IsWindowVisible(shortcutReceiver) && !launchRequests && !presentationRequests && !forbiddenPaint &&
        closeTargets.empty() && waitTargets.empty(),"No visible window, launch, wait or process action");
  std::cout<<"SHORTCUT_PAIR "<<row.label<<"\nShortcut pair: "<<checks<<" checks, "<<failures<<" failures.\n";
  g_pendingClientShortcut.reset();
  shortcutPosts.clear();
  DestroyWindow(shortcutReceiver);
  shortcutReceiver=nullptr;
  g_hGui=nullptr;
}
