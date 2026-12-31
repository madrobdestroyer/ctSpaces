namespace notes_save_actions {

using notes_workspace_round_cases::ById;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;

static unsigned failures = 0;

static bool Expect(bool condition, const char *description) {
  ++checks;
  std::cout << (condition ? "PASS " : "FAIL_NOTES_SAVE_ACTION ") << description << '\n';
  if (!condition) ++failures;
  return condition;
}

static HANDLE LockNotebook(const fs::path &root) {
  const auto lock = CreateFileW((root / client_notes::kNotebookFileName).c_str(), GENERIC_READ,
      FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  Check(lock != INVALID_HANDLE_VALUE, "Lock the private notebook against replacement");
  return lock;
}

static void RememberUndo(HWND owner) {
  Select(Edit(owner), -1, -1);
  Type(owner, L" and an undoable edit");
  Save(owner);
  Check(SendMessageW(Edit(owner), EM_CANUNDO, 0, 0) != 0, "Current saved note has native Undo");
}

static void ReorderWithLockedNotebook() {
  const auto owner = OpenNotebook(L"Reorder during refused commit",
      {Page(L"First", L"First body"), Page(L"Second", L"Second body"), Page(L"Third", L"Third body")});
  auto &state = State(owner);
  RememberUndo(owner);
  const HWND editor = Edit(owner);
  const auto order = TabIds(state);
  const auto saved = client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  const auto lock = LockNotebook(state.clientRoot);
  const bool reordered = NotesReorderTab(owner, state, 0, 2);
  CloseHandle(lock);
  const bool exact = Expect(!reordered && TabIds(state) == order && state.attachedPageId == 1 &&
      Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0) != 0,
      "Refused reorder keeps the original tab order, active editor and Undo");
  Expect(client_notes::SameSnapshot(saved, client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
      "Refused reorder leaves the notebook on disk byte exact");
  Save(owner);
  Expect(client_notes::SameSnapshot(saved, client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
      "An ordinary save does not silently complete the canceled reorder");
  if (exact) {
    Expect(NotesReorderTab(owner, state, 0, 2) && TabIds(state) == std::vector<uint64_t>{2, 3, 1} &&
        Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0) != 0,
        "Retry reorders only the requested tab and keeps its Undo");
  }
  DestroyWindow(owner);
}

static void ReopenWithLockedNotebook(bool alreadyOpen) {
  auto destination = Page(L"Reopen target", L"Independent saved target");
  destination.open = alreadyOpen;
  const auto owner = OpenNotebook(alreadyOpen ? L"Open tab during refused commit" : L"Reopen during refused commit",
      {Page(L"Active", L"Original active body"), destination, Page(L"Neighbor", L"Neighbor body")});
  auto &state = State(owner);
  RememberUndo(owner);
  const HWND editor = Edit(owner);
  if (!alreadyOpen) state.closedPages = {2};
  const auto closedBefore = state.closedPages;
  const auto order = TabIds(state);
  const auto saved = client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  const auto lock = LockNotebook(state.clientRoot);
  const bool reopened = NotesOpenSavedPage(owner, state, 1);
  CloseHandle(lock);
  const bool exact = Expect(!reopened && TabIds(state) == order && state.closedPages == closedBefore &&
      ById(state.pages, 2).open == alreadyOpen && state.attachedPageId == 1 && Edit(owner) == editor &&
      SendMessageW(editor, EM_CANUNDO, 0, 0) != 0,
      alreadyOpen ? "Refused All notes switch keeps original active editor and Undo" :
                    "Refused reopen keeps original tabs, reopen history, active editor and Undo");
  Expect(client_notes::SameSnapshot(saved, client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
      "Refused page open leaves the notebook on disk byte exact");
  Save(owner);
  Expect(client_notes::SameSnapshot(saved, client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
      "An ordinary save does not silently complete the canceled page open");
  if (exact) {
    if (alreadyOpen) {
      Expect(NotesOpenSavedPage(owner, state, 1) && TabIds(state) == order,
          "Retry selects the already open note without moving its tab");
    } else {
      Command(owner, IDC_NOTES_REOPEN);
      Expect(TabIds(state) == std::vector<uint64_t>{1, 3, 2} && state.closedPages.empty(),
          "Retry restores the intended saved tab and consumes the reopen history once");
    }
    Expect(state.attachedPageId == 2 && NotesWindowText(Edit(owner)) == L"Independent saved target" &&
        state.editors.contains(1) && state.editors.at(1) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0) != 0,
        "Successful retry attaches the correct note with the previous editor still cached");
  }
  DestroyWindow(owner);
}

static void ArchiveDestinationDuringConfirmation(bool moving) {
  const auto owner = OpenNotebook(moving ? L"Move with destination change" : L"Copy with destination change",
      {Page(L"Source note", L"Keep the source note")});
  auto &state = State(owner);
  RememberUndo(owner);
  const HWND editor = Edit(owner);
  const std::wstring destination = moving ? L"Move target becomes archived" : L"Copy target becomes archived";
  Fixture(destination);
  const auto targetRoot = g_sDataDir / L"Sites" / destination;
  auto targetPage = Page(L"Separate note", L"Do not change the destination");
  targetPage.id = 1;
  Check(client_notes::WriteNotebook(targetRoot, {targetPage}, client_notes::ReadNotebook(targetRoot)),
      "Seed a separate private destination notebook");
  const auto sourceBefore = client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  const auto targetBefore = client_notes::ReadNotebook(targetRoot).notebook_snapshot;
  const auto previousArchived = g_archivedClients;
  bool confirmed = false;
  notesDialogObserver = [&](LPCWSTR resource, DLGPROC proc, LPARAM data) -> INT_PTR {
    Check(resource == MAKEINTRESOURCEW(IDD_NOTES_CLIENT_PICKER) && proc == NotesClientPickerProc,
        "Transfer uses the destination picker");
    auto &picker = *reinterpret_cast<NotesClientPicker *>(data);
    Check(picker.moving == moving && picker.source == state.clientName, "Picker receives exact source client");
    picker.selected = destination;
    return IDOK;
  };
  notesNoticeObserver = [&](const wchar_t *caption) {
    if (!wcscmp(caption, L"Confirm destination")) {
      Check(!IsClientArchived(destination), "Destination was available before confirmation");
      // Independently archiving this different client updates the launcher list
      // without moving the client directory, while the Notes owner is disabled.
      g_archivedClients.push_back(destination);
      confirmed = true;
    }
  };
  answers.push_back(IDOK);
  lastNotice.clear();
  Command(owner, moving ? IDC_NOTES_MOVE : IDC_NOTES_TRANSFER);
  notesNoticeObserver = {};
  Check(confirmed && IsClientArchived(destination), "Archive state changed at the confirmation boundary");
  g_archivedClients = previousArchived;
  const bool sourceKept = Expect(client_notes::SameSnapshot(sourceBefore,
      client_notes::ReadNotebook(state.clientRoot).notebook_snapshot) && state.attachedPageId == 1 &&
      ById(state.pages, 1).open && !ById(state.pages, 1).deleted && Edit(owner) == editor &&
      SendMessageW(editor, EM_CANUNDO, 0, 0) != 0,
      "Refused transfer keeps the source bytes, tab, editor and Undo");
  const bool targetKept = Expect(client_notes::SameSnapshot(targetBefore,
      client_notes::ReadNotebook(targetRoot).notebook_snapshot),
      "Transfer refuses to write into a client archived during confirmation");
  Expect(lastNotice.find(L"unarchived") != std::wstring::npos,
      "Transfer explains that the destination is no longer eligible");
  if (sourceKept && targetKept) {
    answers.push_back(IDOK);
    Command(owner, moving ? IDC_NOTES_MOVE : IDC_NOTES_TRANSFER);
    const auto target = client_notes::ReadNotebook(targetRoot);
    const auto source = client_notes::ReadNotebook(state.clientRoot);
    Expect(target.pages.size() == 2 && NotesPlain(target.pages.back()) == L"Keep the source note and an undoable edit" &&
        !target.pages.back().open && ById(source.pages, 1).deleted == moving,
        "Retry against the active destination writes exactly one copy and handles the source correctly");
  }
  notesDialogObserver = {};
  DestroyWindow(owner);
}

static unsigned Run() {
  ReorderWithLockedNotebook();
  ReopenWithLockedNotebook(false);
  ReopenWithLockedNotebook(true);
  ArchiveDestinationDuringConfirmation(false);
  ArchiveDestinationDuringConfirmation(true);
  return failures;
}

}
