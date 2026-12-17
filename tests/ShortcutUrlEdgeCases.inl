static void RunShortcutUrlEdge(unsigned index) {
  struct Case {
    const char *name;
    const wchar_t *arguments;
    bool valid;
    const wchar_t *url;
  };
  constexpr Case cases[] = {
      {"missing-url-equals", L"--client Office --url=", false, L""},
      {"missing-url-quoted", L"--client Office --url \"\"", false, L""},
      {"missing-url-before-client", L"--URL=\"\" --client Office --browser firefox", false, L""},
      {"missing-url-after-browser", L"--browser=edge --client=Office --URL=", false, L""},
      {"missing-url-split-before-browser", L"--client Office --url \"\" --browser brave", false, L""},
      {"missing-url-no-value", L"--client Office --url", false, L""},
      {"ordinary-shortcut-without-url", L"--client Office", true, L""},
      {"browser-shortcut-without-url", L"--browser chrome --client Office", true, L""},
      {"query-with-empty-final-value", L"--client Office --url=https://example.test/a?b=", true, L"https://example.test/a?b="},
      {"literal-switch-in-url", L"--url \"https://example.test/?q=--url=\" --client Office", true, L"https://example.test/?q=--url="},
  };
  const auto &item = cases[index - 1];
  shortcutReceiver = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"Private shortcut fixture",
                                    WS_POPUP, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                    GetModuleHandleW(nullptr), nullptr);
  RequireOwned(shortcutReceiver);
  g_hGui = shortcutReceiver;
  const std::wstring arguments = item.arguments;
  const auto parsed = ParseClientLaunchRequest(arguments);
  Check(parsed.has_value() == item.valid, "An explicit empty URL cannot become a profile-only shortcut");
  if (item.valid)
    Check(parsed && parsed->clientName == L"Office" && parsed->url == item.url,
          "The exact client and optional URL are preserved");
  COPYDATASTRUCT request{0x43545350, static_cast<DWORD>((arguments.size() + 1) * sizeof(wchar_t)),
                         const_cast<wchar_t *>(arguments.c_str())};
  const bool accepted = WndProc(shortcutReceiver, WM_COPYDATA, 0,
                                reinterpret_cast<LPARAM>(&request)) != FALSE;
  Check(accepted == item.valid && shortcutPosts.size() == (item.valid ? 1u : 0u),
        "Only a complete shortcut is accepted for deferred dispatch");
  Check(item.valid ? g_pendingClientShortcut == arguments : !g_pendingClientShortcut,
        "Refusal queues no fallback and success retains the exact request");
  Check(!IsWindowVisible(shortcutReceiver) && !presentationRequests && !launchRequests &&
            !forbiddenPaint && closeTargets.empty() && waitTargets.empty(),
        "Parsing and receiving a shortcut cannot launch, present or inspect another process");
  std::cout << "SHORTCUT_URL_EDGE " << item.name << '\n'
            << "SHORTCUT_URL_PROBE parsed=" << parsed.has_value() << " queued=" << shortcutPosts.size() << '\n'
            << "Shortcut URL edge: " << checks << " checks, " << failures << " failures.\n";
  g_pendingClientShortcut.reset();
  shortcutPosts.clear();
  DestroyWindow(shortcutReceiver);
  shortcutReceiver = nullptr;
  g_hGui = nullptr;
}
