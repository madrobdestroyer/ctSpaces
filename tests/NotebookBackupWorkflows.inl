// Compose production notebook, Markdown, browser preference, and ordinary
// backup/restore code. The source and live trees are fresh private siblings.
static void NotebookBackupWorkflow(const fs::path &root, unsigned round) {
  struct Sample {
    const char *label;
    const wchar_t *client;
    const wchar_t *page;
    size_t bytes;
  };
  static constexpr Sample samples[] = {
      {"french-pinned-empty-payload", L"Bureau Qu\u00e9bec", L"Facturation", 0},
      {"japanese-sibling-same-leaf", L"\u6771\u4eac", L"\u8a18\u9332", 1},
      {"apostrophe-and-path-snippet", L"O'Brien", L"Today", 255},
      {"combining-accent-and-storage", L"Cafe\u0301", L"Dossier", 256},
      {"supplementary-character-and-tags", L"Team \U0001f680", L"Update \U0001f642", 4095},
      {"dotted-name-and-ticket-link", L"Ops.2", L"Next steps", 4096},
      {"space-and-parentheses-archive", L"West (test)", L"Details", 4097},
      {"ampersand-and-unicode-history", L"A & B", L"R\u00e9sum\u00e9", 65535},
      {"dash-prefix-and-firefox", L"-Projects", L"Support", 65536},
      {"international-mixed-scripts", L"Office \u0414\u043e\u043c", L"\u0394\u03bf\u03ba\u03b9\u03bc\u03ae", 65537},
  };
  const auto &sample = samples[round - 1];
  std::cout << "NOTEBOOK_BACKUP_WORKFLOW " << sample.label << '\n';
  const auto sites = root / L"data/Sites";
  const auto source = sites / sample.client;
  const auto archive = root / L"out/notes.7z";
  const auto live = root / L"now/Sites";
  const auto prior = root / L"now/previous";
  const auto active = live / sample.client;
  const auto profile = fs::path(L"Browsers/firefox/Profile");
  const auto path = profile / L"storage/default/sample.bin";
  fs::create_directories(archive.parent_path());
  std::string payload(sample.bytes, '\0');
  unsigned state = 0x635000u + round;
  for (auto &byte : payload) {
    state = state * 1664525u + 1013904223u;
    byte = static_cast<char>(state >> 24);
  }
  Put(source / path, payload);
  Put(sites / L"Other" / path, "other profile");
  Put(sites / L"Excluded" / path, "never selected");
  const std::string user = (round % 2 ? "\xef\xbb\xbf" : "") +
      std::string("user_pref(\"example.id\", ") + std::to_string(round) +
      ");" + (round % 3 == 0 ? "\r\n" : round % 3 == 1 ? "\n" : "");
  std::string managed;
  Require(firefox_preferences::UpdateTabLayoutPreferenceText(user, round % 2 == 0, managed),
          "Create a Firefox preference beside user-owned content");
  Put(source / profile / L"user.js", managed);
  const auto draft = std::wstring(L"# ") + sample.page + L"\r\n- [x] **Done** `C:\\Test\\`\r\n";
  const auto parsed = notes_markdown::Parse(draft);
  const auto rich = notes_markdown::Render(parsed.document);
  Require(parsed.ok && rich.ok && rich.plain.find(L"C:\\Test\\") != std::wstring::npos &&
              client_notes::ValidRichText(rich.rtf), "Convert Markdown into usable native note content");
  std::vector<client_notes::NotePage> pages{
      {sample.page, true, rich.rtf, {}}, {L"History", true, "{\\rtf1\\ansi Earlier}", {}}};
  auto &page = pages[0];
  page.id = 10 + round;
  pages[1].id = 100 + round;
  page.pinned = round % 2 != 0;
  page.active = true;
  page.tags = {L"Follow up", L"\u6771\u4eac"};
  page.ticket = L"QA-" + std::to_wstring(round);
  page.ticketUrl = L"https://example.test/task/" + std::to_wstring(round);
  page.status = round % 5;
  client_notes::RememberRevision(page, "{\\rtf1\\ansi Original}", true);
  pages[1].archived = round % 3 == 1;
  pages[1].deleted = round % 3 == 2;
  pages[1].open = !pages[1].archived && !pages[1].deleted;
  Require(client_notes::WriteNotebook(source, pages, client_notes::ReadNotebook(source)),
          "Save a real two-page notebook with revision and ticket information");
  const auto original = Read(source / client_notes::kNotebookFileName);
  Put(active / path, "prior profile");
  auto oldPages = pages;
  oldPages.front().name = L"Prior local page";
  Require(client_notes::WriteNotebook(active, oldPages, client_notes::ReadNotebook(active)),
          "Give the live client its own earlier notebook");
  const auto old = client_notes::ReadNotebook(active);
  Require(old.status == client_notes::ReadStatus::Ok && old.pages.front().name == L"Prior local page",
          "Retain an independent open-document snapshot");
  const bool withOther = round % 2 == 0;
  std::vector<std::wstring> selected{sample.client};
  if (withOther) selected.insert(selected.begin(), L"Other");
  RoundBackup(sites, archive, selected);
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK, "Verify the ordinary archive CRC");
  const auto sealed = RoundStage(archive, root / L"stage", selected.size());
  Require(Read(sealed.payloadDir / sample.client / client_notes::kNotebookFileName) == original &&
              Read(sealed.payloadDir / sample.client / path) == payload,
          "Stage a byte-exact notebook and browser file under the intended client");
  bool moved = false;
  Require(CtBackup::CommitStagedRestore(sealed, live, prior, nullptr, nullptr, &moved).ok() && moved,
          "Promote the verified collection and retain the previous one");
  Require(Read(active / path) == payload && Read(prior / sample.client / path) == "prior profile" &&
              Read(sites / L"Excluded" / path) == "never selected" && !fs::exists(live / L"Excluded") &&
              (withOther ? Read(live / L"Other" / path) == "other profile" : !fs::exists(live / L"Other")),
          "Restored, excluded and previous profiles keep their owners");
  std::string released;
  Require(firefox_preferences::UpdateTabLayoutPreferenceText(Read(active / profile / L"user.js"),
              std::nullopt, released) && released == user, "Release the restored Firefox override byte-for-byte");
  Require(!client_notes::WriteNotebook(active, oldPages, old) &&
              Read(active / client_notes::kNotebookFileName) == original,
          "A stale pre-restore editor cannot write through to the new notebook");
  const auto restored = client_notes::ReadNotebook(active);
  Require(restored.status == client_notes::ReadStatus::Ok && restored.pages.size() == 2,
          "Reopen both restored tabs");
  const auto &saved = restored.pages[0];
  Require(saved.id == page.id && saved.name == page.name && saved.rtf == page.rtf &&
              saved.status == page.status && saved.tags == page.tags && saved.pinned == page.pinned &&
              saved.ticket == page.ticket && saved.ticketUrl == page.ticketUrl &&
              saved.history.size() == 1 && saved.history[0].rtf == page.history[0].rtf &&
              restored.pages[1].deleted == pages[1].deleted &&
              restored.pages[1].archived == pages[1].archived, "Restore RTF, history, metadata and tab state");
  auto fresh = restored.pages;
  fresh[0].name = L"After restore";
  Require(client_notes::WriteNotebook(active, fresh, restored) &&
              client_notes::ReadNotebook(active).pages.at(0).name == fresh[0].name &&
              client_notes::ReadNotebook(prior / sample.client).pages.at(0).name == L"Prior local page" &&
              Read(source / client_notes::kNotebookFileName) == original,
          "Fresh edits commit only to the restored client");
}
