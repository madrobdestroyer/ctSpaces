namespace notes_workspace_round_v_cases {

using notes_save_actions::LockNotebook;
using notes_save_actions::RememberUndo;
using notes_workspace_round_cases::ById;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;

static auto NotebookSnapshot(const fs::path &root) {
  return client_notes::ReadNotebook(root).notebook_snapshot;
}

static void SparseReverseReorder() {
  auto first = Page(L"Pinned first", L"First pinned document");
  auto second = Page(L"Pinned second", L"Second pinned document");
  auto archived = Page(L"Archived gap", L"Keep archived contents");
  auto closed = Page(L"Closed gap", L"Keep closed contents");
  first.pinned = second.pinned = archived.archived = true;
  archived.open = closed.open = false;
  const auto owner = OpenNotebook(L"Reverse sparse tab order",
      {first, archived, second, Page(L"Loose first", L"First unpinned"), closed, Page(L"Loose second", L"Second unpinned")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  const auto saved = NotebookSnapshot(state.clientRoot);
  Check(!NotesReorderTab(owner, state, 1, 2), "Reorder rejects a crossing between pinned and unpinned groups");
  const auto lock = LockNotebook(state.clientRoot);
  const bool firstRefused = !NotesReorderTab(owner, state, 1, 0);
  const bool secondRefused = !NotesReorderTab(owner, state, 1, 0);
  CloseHandle(lock);
  Check(firstRefused && secondRefused && TabIds(state) == std::vector<uint64_t>{1, 3, 4, 6},
      "Two refused reverse reorders leave the original sparse tab order");
  Save(owner);
  Check(client_notes::SameSnapshot(saved, NotebookSnapshot(state.clientRoot)), "Ordinary save does not persist either refused reorder");
  Check(NotesReorderTab(owner, state, 1, 0) && TabIds(state) == std::vector<uint64_t>{3, 1, 4, 6} &&
      Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0), "Reverse retry changes only the intended tab order and keeps Undo");
  const auto disk = client_notes::ReadNotebook(state.clientRoot);
  Check(ById(disk.pages, 2).archived && NotesPlain(ById(disk.pages, 2)) == L"Keep archived contents" &&
      !ById(disk.pages, 5).open && NotesPlain(ById(disk.pages, 5)) == L"Keep closed contents", "Hidden neighbors retain their membership and text");
  DestroyWindow(owner);
}

static void CachedSelectionRefusal() {
  const auto owner = OpenNotebook(L"Refused cached selection",
      {Page(L"First cached note", L"First body"), Page(L"Second cached note", L"Second body")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto first = Edit(owner);
  Check(NotesOpenSavedPage(owner, state, 1), "Visit the second saved page to populate the editor cache");
  RememberUndo(owner);
  const auto second = Edit(owner);
  Select(second, 2, 6);
  Save(owner);
  Check(NotesOpenSavedPage(owner, state, 0), "Return to the first cached page before forcing a refusal");
  const auto lock = LockNotebook(state.clientRoot);
  const bool declined = !NotesOpenSavedPage(owner, state, 1);
  CloseHandle(lock);
  CHARRANGE range{};
  NotesSelection(second, range);
  Check(declined && Edit(owner) == first && state.editors.at(2) == second &&
      SendMessageW(first, EM_CANUNDO, 0, 0) && SendMessageW(second, EM_CANUNDO, 0, 0) &&
      range.cpMin == 2 && range.cpMax == 6, "Refusal keeps both cached editors, both Undo buffers and the target selection");
  Check(NotesOpenSavedPage(owner, state, 1) && Edit(owner) == second && state.attachedPageId == 2,
      "Retry uses the exact cached editor with its prior state");
  DestroyWindow(owner);
}

static void EmptyWorkspaceReopen() {
  const auto owner = OpenNotebook(L"Reopen from empty workspace", {Page(L"Only note", L"Saved before close")});
  auto &state = State(owner);
  Command(owner, IDC_NOTES_CLOSE_TAB);
  Check(!HasActiveNote(state) && state.closedPages == std::vector<uint64_t>{1}, "Close the last tab while preserving session reopen history");
  const auto saved = NotebookSnapshot(state.clientRoot);
  const auto lock = LockNotebook(state.clientRoot);
  Command(owner, IDC_NOTES_REOPEN);
  CloseHandle(lock);
  Check(!HasActiveNote(state) && !state.attachedEditor && state.closedPages == std::vector<uint64_t>{1} &&
      !state.editorLoadFailed && !state.draftIdentity.valid, "Refused reopen preserves the empty workspace and creates no recovery draft");
  Save(owner);
  Check(client_notes::SameSnapshot(saved, NotebookSnapshot(state.clientRoot)), "Ordinary save leaves the last note closed");
  Command(owner, IDC_NOTES_REOPEN);
  Check(state.attachedPageId == 1 && state.closedPages.empty() && NotesWindowText(Edit(owner)) == L"Saved before close",
      "Retry restores the only note and consumes its reopen record");
  DestroyWindow(owner);
}

static void FullEditorCacheRefusal() {
  std::vector<client_notes::NotePage> pages;
  for (size_t index = 0; index <= kNotesEditorCacheLimit; ++index)
    pages.push_back(Page((L"Cache note " + std::to_wstring(index + 1)).c_str(), L"Saved note body"));
  pages.back().open = false;
  const auto owner = OpenNotebook(L"Refused reopen at editor cache limit", std::move(pages));
  auto &state = State(owner);
  RememberUndo(owner);
  const auto oldest = Edit(owner);
  for (size_t index = 1; index < kNotesEditorCacheLimit; ++index)
    Check(NotesOpenSavedPage(owner, state, index), "Visit a saved note to fill the editor cache");
  const auto current = Edit(owner);
  const auto lock = LockNotebook(state.clientRoot);
  const bool declined = !NotesOpenSavedPage(owner, state, kNotesEditorCacheLimit);
  CloseHandle(lock);
  Check(declined && state.editors.size() == kNotesEditorCacheLimit && state.editors.at(1) == oldest &&
      Edit(owner) == current && SendMessageW(oldest, EM_CANUNDO, 0, 0), "Refusal at the cache limit evicts no saved editor or Undo buffer");
  Check(NotesOpenSavedPage(owner, state, kNotesEditorCacheLimit) && state.editors.size() == kNotesEditorCacheLimit &&
      !state.editors.contains(1) && state.editorViews.contains(1), "Successful retry evicts the oldest clean editor and remembers its view");
  DestroyWindow(owner);
}

static void CurrentSelectionNeedsNoWrite() {
  const auto owner = OpenNotebook(L"Select already active saved note", {Page(L"Current note", L"Saved body")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  Select(editor, 2, 6);
  Save(owner);
  const auto saved = NotebookSnapshot(state.clientRoot);
  const auto lock = LockNotebook(state.clientRoot);
  const bool selected = NotesOpenSavedPage(owner, state, state.activePage);
  CloseHandle(lock);
  CHARRANGE range{};
  NotesSelection(editor, range);
  Check(selected && Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0) &&
      range.cpMin == 2 && range.cpMax == 6 && client_notes::SameSnapshot(saved, NotebookSnapshot(state.clientRoot)),
      "Selecting the already active saved note needs no notebook write and keeps its selection and Undo");
  DestroyWindow(owner);
}

static void PickTransferClient(const std::wstring &destination, bool moving) {
  notesDialogObserver = [destination, moving](LPCWSTR resource, DLGPROC proc, LPARAM data) -> INT_PTR {
    Check(resource == MAKEINTRESOURCEW(IDD_NOTES_CLIENT_PICKER) && proc == NotesClientPickerProc,
        "Use the normal Notes destination picker");
    auto &picker = *reinterpret_cast<NotesClientPicker *>(data);
    Check(picker.moving == moving, "Picker has the intended transfer mode");
    picker.selected = destination;
    return IDOK;
  };
}

static void SeedTransferClient(const std::wstring &destination, const fs::path &root) {
  Fixture(destination);
  auto existing = Page(L"Transfer source", L"Independent destination body");
  existing.id = 1;
  Check(client_notes::WriteNotebook(root, {existing}, client_notes::ReadNotebook(root)), "Seed a private destination with a colliding title");
}

static void TransferWithdrawn() {
  const auto owner = OpenNotebook(L"Copy with withdrawn client", {Page(L"Transfer source", L"Saved source")});
  auto &state = State(owner);
  const std::wstring destination = L"Client withdrawn at confirmation";
  const auto target = g_sDataDir / L"Sites" / destination;
  const auto offline = g_sDataDir / L"Sites" / L"Withdrawn test client preserved";
  SeedTransferClient(destination, target);
  const auto sourceBefore = NotebookSnapshot(state.clientRoot), targetBefore = NotebookSnapshot(target);
  bool withdrew = false;
  PickTransferClient(destination, false);
  notesNoticeObserver = [&](const wchar_t *caption) {
    if (!wcscmp(caption, L"Confirm destination")) withdrew = MoveFileExW(target.c_str(), offline.c_str(), MOVEFILE_WRITE_THROUGH) != 0;
  };
  answers.push_back(IDOK);
  Command(owner, IDC_NOTES_TRANSFER);
  notesNoticeObserver = {};
  notesDialogObserver = {};
  Check(withdrew && !fs::exists(target) && client_notes::SameSnapshot(targetBefore, NotebookSnapshot(offline)) &&
      client_notes::SameSnapshot(sourceBefore, NotebookSnapshot(state.clientRoot)), "Copy does not recreate a withdrawn client or change either saved notebook");
  DestroyWindow(owner);
}

static void TransferClientReplaced() {
  const auto owner = OpenNotebook(L"Move with replaced destination", {Page(L"Transfer source", L"Saved source")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  const std::wstring destination = L"Confirmed destination";
  const std::wstring secondClient = L"Same name replacement fixture";
  const auto clients = g_sDataDir / L"Sites";
  const auto target = clients / destination;
  const auto replacement = clients / secondClient;
  const auto offline = clients / L"Original destination preserved";
  SeedTransferClient(destination, target);
  SeedTransferClient(secondClient, replacement);
  const auto sourceBefore = NotebookSnapshot(state.clientRoot), targetBefore = NotebookSnapshot(target);
  const auto replacementBefore = NotebookSnapshot(replacement);
  bool replaced = false;
  PickTransferClient(destination, true);
  notesNoticeObserver = [&](const wchar_t *caption) {
    if (!wcscmp(caption, L"Confirm destination")) {
      replaced = MoveFileExW(target.c_str(), offline.c_str(), MOVEFILE_WRITE_THROUGH) &&
          MoveFileExW(replacement.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH);
    }
  };
  answers.push_back(IDOK);
  Command(owner, IDC_NOTES_MOVE);
  notesNoticeObserver = {};
  notesDialogObserver = {};
  Check(replaced && client_notes::SameSnapshot(targetBefore, NotebookSnapshot(offline)),
      "Fixture replaces the destination only while its confirmation is open");
  Check(client_notes::SameSnapshot(replacementBefore, NotebookSnapshot(target)) &&
      client_notes::SameSnapshot(sourceBefore, NotebookSnapshot(state.clientRoot)) && state.attachedPageId == 1 &&
      Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0),
      "Move to a replaced destination preserves both notebooks, the source tab and Undo");
  DestroyWindow(owner);
}

static void TransferDestinationChanges() {
  TransferWithdrawn();
  TransferClientReplaced();
}

static void CaseEquivalentTransfer() {
  const auto owner = OpenNotebook(L"Case Source", {Page(L"Transfer source", L"Saved source")});
  auto &state = State(owner);
  const auto saved = NotebookSnapshot(state.clientRoot);
  bool confirmed = false;
  PickTransferClient(L"cASE sOURCE", true);
  notesNoticeObserver = [&](const wchar_t *caption) { confirmed |= !wcscmp(caption, L"Confirm destination"); };
  lastNotice.clear();
  Command(owner, IDC_NOTES_MOVE);
  notesNoticeObserver = {};
  notesDialogObserver = {};
  Check(!confirmed && lastNotice.find(L"different") != std::wstring::npos && state.attachedPageId == 1 &&
      client_notes::SameSnapshot(saved, NotebookSnapshot(state.clientRoot)), "Case-equivalent client identity cannot become a move destination");
  DestroyWindow(owner);
}

static void LockedCopyRetry() {
  const auto owner = OpenNotebook(L"Copy with locked destination", {Page(L"Transfer source", L"Saved source")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  const std::wstring destination = L"Locked destination client";
  const auto target = g_sDataDir / L"Sites" / destination;
  SeedTransferClient(destination, target);
  const auto sourceBefore = NotebookSnapshot(state.clientRoot), targetBefore = NotebookSnapshot(target);
  PickTransferClient(destination, false);
  const auto lock = LockNotebook(target);
  answers.push_back(IDOK);
  Command(owner, IDC_NOTES_TRANSFER);
  CloseHandle(lock);
  Check(client_notes::SameSnapshot(sourceBefore, NotebookSnapshot(state.clientRoot)) &&
      client_notes::SameSnapshot(targetBefore, NotebookSnapshot(target)) && Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0),
      "Locked copy destination preserves both notebooks and source Undo");
  answers.push_back(IDOK);
  Command(owner, IDC_NOTES_TRANSFER);
  notesDialogObserver = {};
  const auto disk = client_notes::ReadNotebook(target);
  Check(disk.pages.size() == 2 && disk.pages.back().id != disk.pages.front().id &&
      disk.pages.back().name != disk.pages.front().name && !disk.pages.back().open &&
      NotesPlain(disk.pages.back()) == L"Saved source and an undoable edit" &&
      client_notes::SameSnapshot(sourceBefore, NotebookSnapshot(state.clientRoot)), "Retry saves one distinctly named closed copy and leaves the source intact");
  DestroyWindow(owner);
}

static void DeclinedMove() {
  const auto owner = OpenNotebook(L"Declined cross-client move", {Page(L"Transfer source", L"Saved source")});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  const std::wstring destination = L"Declined move destination";
  const auto target = g_sDataDir / L"Sites" / destination;
  SeedTransferClient(destination, target);
  const auto sourceBefore = NotebookSnapshot(state.clientRoot), targetBefore = NotebookSnapshot(target);
  bool confirmed = false;
  PickTransferClient(destination, true);
  notesNoticeObserver = [&](const wchar_t *caption) { confirmed |= !wcscmp(caption, L"Confirm destination"); };
  answers.push_back(IDCANCEL);
  Command(owner, IDC_NOTES_MOVE);
  notesNoticeObserver = {};
  notesDialogObserver = {};
  Check(confirmed && client_notes::SameSnapshot(sourceBefore, NotebookSnapshot(state.clientRoot)) &&
      client_notes::SameSnapshot(targetBefore, NotebookSnapshot(target)) && Edit(owner) == editor && SendMessageW(editor, EM_CANUNDO, 0, 0),
      "Declining the source-to-destination confirmation keeps both notebooks and source Undo");
  DestroyWindow(owner);
}

static void PinnedReopenRetry() {
  auto pinned = Page(L"Pinned neighbor", L"Existing pinned tab");
  auto closed = Page(L"Pinned closed note", L"Saved closed pinned tab");
  pinned.pinned = closed.pinned = true;
  closed.open = false;
  const auto owner = OpenNotebook(L"Refused reopen within pinned group", {Page(L"Unpinned active", L"Original active tab"), closed, pinned});
  auto &state = State(owner);
  RememberUndo(owner);
  const auto editor = Edit(owner);
  const auto lock = LockNotebook(state.clientRoot);
  const bool declined = !NotesOpenSavedPage(owner, state, 1);
  CloseHandle(lock);
  Check(declined && TabIds(state) == std::vector<uint64_t>{3, 1} && ById(state.pages, 2).pinned &&
      !ById(state.pages, 2).open && Edit(owner) == editor, "Refusal leaves the pinned note closed and preserves both groups");
  Check(NotesOpenSavedPage(owner, state, 1) && TabIds(state) == std::vector<uint64_t>{3, 2, 1} &&
      state.attachedPageId == 2 && SendMessageW(editor, EM_CANUNDO, 0, 0), "Retry appends only within the pinned group and keeps the previous editor Undo");
  DestroyWindow(owner);
}

static bool Run(unsigned round) {
  const std::pair<const char *, void (*)()> cases[] = {
      {"reverse-sparse-reorder-after-two-refusals", SparseReverseReorder},
      {"refused-cached-selection-keeps-both-undo-buffers", CachedSelectionRefusal},
      {"refused-reopen-from-empty-workspace-then-retry", EmptyWorkspaceReopen},
      {"refused-reopen-does-not-evict-full-editor-cache", FullEditorCacheRefusal},
      {"current-saved-selection-needs-no-write", CurrentSelectionNeedsNoWrite},
      {"transfer-target-withdrawn-or-replaced-during-confirmation", TransferDestinationChanges},
      {"case-equivalent-transfer-target-refused", CaseEquivalentTransfer},
      {"locked-copy-destination-retries-exactly-once", LockedCopyRetry},
      {"declined-move-keeps-source-and-destination", DeclinedMove},
      {"refused-pinned-reopen-keeps-tab-groups", PinnedReopenRetry}};
  const auto &[name, scenario] = cases[round - 1];
  std::cout << "Notes new scenario " << round << ": " << name << '\n';
  scenario();
  return true;
}

}
