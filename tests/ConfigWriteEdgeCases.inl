// Test the same grouped Windows profile writes used by launcher preferences.
void RunConfigWriteEdge(unsigned index) {
  static constexpr const char *labels[] = {
      "value-null", "key-null-on-delete", "section-null-on-delete",
      "value-unpaired-high", "value-unpaired-low", "value-line-break",
      "key-line-break-first-save", "valid-unicode-and-punctuation",
      "empty-and-delete", "unicode-key-and-section"};
  TemporaryDirectory temporary;
  const auto config = temporary.path() / L"config.ini";
  const std::string original =
      "[user]\r\ntheme=2\r\nbrowser=firefox\r\n[opaque]\r\nkeep=unchanged\r\n";
  if (index != 7)
    WriteBytes(config, original);
  unsigned checks = 0;
  const auto check = [&](bool result, const char *label) {
    Expect(result, label);
    ++checks;
  };
  const std::wstring value = L"\U0001F6E0 caf\u00E9; A=B \u6771\u4EAC";
  const std::wstring nul(1, L'\0');
  std::vector<IniMutation> changes = {{L"user", L"theme", L"1"}};
  switch (index) {
  case 1: changes.push_back({L"user", L"browser", L"edge" + nul + L"tail"}); break;
  case 2: changes.push_back({L"user", L"browser" + nul + L"tail", std::nullopt}); break;
  case 3: changes.push_back({L"opaque" + nul + L"tail", std::nullopt, std::nullopt}); break;
  case 4: changes.push_back({L"user", L"browser", L"edge" + std::wstring(1, 0xd83d)}); break;
  case 5: changes.push_back({L"user", L"browser", std::wstring(1, 0xdc00) + L"edge"}); break;
  case 6: changes.push_back({L"user", L"browser", L"edge\r\nother=unexpected"}); break;
  case 7: changes.push_back({L"user", L"b\nrowser", L"edge"}); break;
  case 8: changes.push_back({L"pinned", L"client0", value}); break;
  case 9:
    changes.push_back({L"user", L"browser", std::nullopt});
    changes.push_back({L"pinned", L"client0", L""});
    break;
  case 10: changes.push_back({L"pr\u00E9f\u00E9rences", L"\u6771\u4EAC", value}); break;
  default: throw std::runtime_error("Unexpected configuration write case");
  }
  std::wstring error;
  const bool saved = config_persistence::ApplyIniMutationsAtomically(config, changes, &error);
  if (index <= 7) {
    std::cout << "WRITE_PROBE saved=" << saved << " intact="
              << (index == 7 ? !fs::exists(config) : ReadBytes(config) == original)
              << " diagnostic=" << !error.empty() << std::endl;
    check(!saved && !error.empty(), "Malformed INI fields must fail with an explanation");
    check(index == 7 ? !fs::exists(config) : ReadBytes(config) == original,
          "A bad field committed part of a settings batch");
    check(config_persistence::ApplyIniMutationsAtomically(
              config, {{L"user", L"browser", L"edge"}}, &error),
          "A corrected settings retry failed");
    check(ReadIniValue(config, L"user", L"browser") == L"edge", "The retry was lost");
    check(ReadIniValue(config, L"user", L"theme") == (index == 7 ? L"<missing>" : L"2"),
          "A rejected earlier field survived the retry");
  } else {
    check(saved, "A valid INI settings batch failed");
    check(ReadIniValue(config, L"user", L"theme") == L"1", "The first change was lost");
    if (index == 8)
      check(ReadIniValue(config, L"pinned", L"client0") == value, "Unicode value changed");
    if (index == 9) {
      check(ReadIniValue(config, L"user", L"browser") == L"<missing>", "Key deletion failed");
      check(ReadIniValue(config, L"pinned", L"client0").empty(), "Empty value became deletion");
    }
    if (index == 10)
      check(ReadIniValue(config, L"pr\u00E9f\u00E9rences", L"\u6771\u4EAC") == value,
            "Unicode field name changed");
  }
  if (index != 7)
    check(ReadIniValue(config, L"opaque", L"keep") == L"unchanged", "Unrelated section changed");
  ExpectUtf16LeIni(config);
  ExpectNoStagingFiles(temporary.path());
  std::cout << "CONFIG_WRITE_EDGE " << labels[index - 1] << '\n'
            << "Config write edge: " << checks << " checks, 0 failures.\n";
}
