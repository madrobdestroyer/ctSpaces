// Each seed exercises the same client label across real Windows settings,
// shortcut truncation, title rewrites, Notes and private Firefox preferences.
// Case zero is a smoke run. Seeds one through ten are reserved for full rounds.
void RunClientWorkflowSamples(unsigned seed) {
  static constexpr const wchar_t *labels[] = {
      L"Pilot", L"Z\u00fcrich", L"\u6771\u4eac", L"Team \U0001f6e0", L"O'Brien",
      L"West (day)", L"Ops = Blue", L"Alpha - Beta", L"R&D", L"Unit;A", L"e\u0301quipe"};
  static constexpr const wchar_t *parts[] = {
      L"Test", L"\U0001f680", L"\u65e5\u672c", L" - ", L"A+B", L"\u00e9", L"_X", L" 2",
      L"\u03a9", L"=0", L"\u0411", L"A&B", L"\u0301", L"'", L"~", L"(QA)"};
  static constexpr const wchar_t *browsers[] = {L"edge", L"chrome", L"brave", L"firefox"};
  TemporaryDirectory temporary;
  const auto config = temporary.path() / L"config.ini";
  WriteBytes(config, "[preserved]\r\nprivate=keep\r\n");
  unsigned state = 0x635019u + seed * 104729u;
  const auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
  unsigned checks = 0;
  const auto check = [&](bool ok, const char *label) {
    Expect(ok, label);
    ++checks;
  };
  for (unsigned i = 0; i < 24; ++i) {
    std::wstring client = labels[seed];
    for (unsigned j = 0; j < 10; ++j)
      client += parts[next() % std::size(parts)];
    client += std::to_wstring(i);
    if (i % 3 == 0) client = L"'" + client + L"'";
    const auto browser = browsers[(seed + i) % std::size(browsers)];
    std::cout << "SAMPLE seed=" << seed << " index=" << i << std::endl;
    const auto input = client_preference_encoding::ForIni(client);
    std::wstring error;
    check(config_persistence::ApplyIniMutationsAtomically(config,
        {{L"pinned", std::nullopt, std::nullopt}, {L"pinned", L"count", L"1"},
         {L"pinned", L"client0", input}, {L"user", L"browser", browser}}, &error),
        "Cannot save the generated preference batch");
    check(ReadIniValue(config, L"pinned", L"client0") == client &&
              ReadIniValue(config, L"user", L"browser") == browser &&
              ReadIniValue(config, L"preserved", L"private") == L"keep",
          "Settings changed the client identity, browser or an unrelated field");
    const size_t limit = 21 + next() % 26;
    const auto file = client_shortcut_name::Build(client, L".lnk", limit);
    check(!file.empty() && file.size() <= limit && file.ends_with(L".lnk") &&
              notes_markdown::ValidText(file) && file == client_shortcut_name::Build(client, L".lnk", limit),
          "The shortcut filename is unstable, invalid UTF-16 or outside the path budget");
    check(file != client_shortcut_name::Build(client + L" next", L".lnk", limit),
          "Different client suffixes collided after shortcut truncation");
    const std::wstring title = client + L" - Dashboard - " + client;
    browser_title::AppliedTitleState history;
    for (const bool first : {true, false, true}) {
      const auto formatted = browser_title::Format(title, client, L"ctSpaces", first);
      history.RememberApplied(title, formatted, client, L"ctSpaces", i % 4 == 0);
      check(history.Resolve(formatted, client, L"ctSpaces", i % 4 == 0) == title,
            "Changing the title order lost part of the original page title");
    }
    const auto line = i % 3 == 0 ? "\r\n" : i % 3 == 1 ? "\n" : "\r";
    const std::string owned = (i % 2 ? "\xef\xbb\xbf" : "") + std::string("// ") +
        std::to_string(state) + line + "user_pref('qa.value'," + std::to_string(i) + ");" +
        (i % 4 == 0 ? line : "");
    std::string initial, changed, released;
    check(firefox_preferences::UpdateTabLayoutPreferenceText(owned, i % 2 == 0, initial) &&
              firefox_preferences::UpdateTabLayoutPreferenceText(initial, i % 2 != 0, changed) &&
              firefox_preferences::UpdateTabLayoutPreferenceText(changed, std::nullopt, released) &&
              owned == released, "Toggling both tab layouts failed to restore original preference bytes");
    const std::wstring folder = L"C:\\Work\\" + client + L"\\";
    const auto source = L"Open `" + folder + L"`, then [portal](https://example.test/" +
                        std::to_wstring(next()) + L").";
    const auto parsed = notes_markdown::Parse(source);
    const auto rendered = notes_markdown::Render(parsed.document);
    check(parsed.ok && parsed.warnings.empty() && rendered.ok &&
              rendered.plain == L"Open " + folder + L", then portal." && rendered.links.size() == 1,
          "A generated path or subsequent web link changed in the note");
    std::wstring saved;
    check(notes_markdown::Write(parsed.document, saved, error) &&
              notes_markdown::Canonical(notes_markdown::Parse(saved).document) ==
                  notes_markdown::Canonical(parsed.document),
          "Generated note did not survive canonical Markdown export");
  }
  ExpectNoStagingFiles(temporary.path());
  std::cout << "CLIENT_WORKFLOW_SAMPLE seed=" << seed << " records=24\n"
            << "Client workflow sample: " << checks << " checks, 0 failures.\n";
}
