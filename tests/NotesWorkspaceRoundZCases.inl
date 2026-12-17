namespace notes_workspace_round_z_cases {

using notes_save_actions::LockNotebook;
using notes_save_actions::RememberUndo;
using notes_workspace_round_cases::ById;
using notes_workspace_round_cases::OpenLibrary;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;
using notes_workspace_round_cases::SelectLibraryNote;

static auto Snapshot(const fs::path &root) {
  return client_notes::ReadNotebook(root).notebook_snapshot;
}

static void Choose(HWND dialog, int control, int selection) {
  SendDlgItemMessageW(dialog,control,CB_SETCURSEL,selection,0);
  SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(control,CBN_SELCHANGE),0);
}

static void Tick(HWND dialog, NotesLibrary &library, uint64_t noteId) {
  library.selecting=true;
  SelectLibraryNote(dialog,library,noteId);
  const auto row=SendDlgItemMessageW(dialog,IDC_NOTES_RESULTS,LB_GETCURSEL,0,0);
  NotesToggleLibrarySelection(dialog,library,row);
}

struct RestoreLock {
  fs::path notebookRoot;
  HANDLE handle=INVALID_HANDLE_VALUE;
  ~RestoreLock() { Release(); }
  void Release() {
    if (handle!=INVALID_HANDLE_VALUE) CloseHandle(std::exchange(handle,INVALID_HANDLE_VALUE));
  }
};

static LRESULT CALLBACK LockAfterRestoreStream(HWND window, UINT message, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR id, DWORD_PTR data) {
  const auto result=DefSubclassProc(window,message,wParam,lParam);
  if (message==EM_STREAMIN && (wParam&SFF_SELECTION)) {
    RemoveWindowSubclass(window,LockAfterRestoreStream,id);
    auto &lock=*reinterpret_cast<RestoreLock *>(data);
    lock.handle=LockNotebook(lock.notebookRoot);
  }
  return result;
}

static void RestoreRefusal(bool retry) {
  auto note=Page(L"History note",L"Current words");
  const auto older=client_notes::Now()-300ULL*10000000;
  for (unsigned i=0;i<20;++i) {
    note.history.push_back({older+i*10000000ULL,
        NotesPlainRtf(L"Distinct historical text "+std::to_wstring(i))});
  }
  const auto owner=OpenNotebook(retry ? L"Retry bounded revision" : L"Autosave after refused revision",
      {note,Page(L"Sibling",L"Independent tab")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  Select(editor,2,6);
  Save(owner);
  const auto before=Snapshot(state.clientRoot);
  const auto text=NotesWindowText(editor);
  const auto priorHistory=state.pages.front().history;
  Check(priorHistory.size()==20,"The private history is at its real retention cap");

  NotesLibrary library{owner,&state};
  library.history=true;
  const auto dialog=OpenLibrary(owner,library);
  const auto row=library.results.size()-1;
  SendDlgItemMessageW(dialog,IDC_NOTES_RESULTS,LB_SETCURSEL,row,0);
  SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(IDC_NOTES_RESULTS,LBN_SELCHANGE),0);
  const auto preview=NotesWindowText(GetDlgItem(dialog,IDC_NOTES_PREVIEW));
  Check(!preview.empty() && preview!=text,"Select the oldest distinct revision from its visible preview");
  RestoreLock lock{state.clientRoot};
  constexpr UINT_PTR lockObserver=0x6f31;
  Check(SetWindowSubclass(editor,LockAfterRestoreStream,lockObserver,reinterpret_cast<DWORD_PTR>(&lock))!=FALSE,
        "Observe the attached editor's native version stream");
  Command(dialog,IDOK);
  RemoveWindowSubclass(editor,LockAfterRestoreStream,lockObserver);
  const bool attempted=lock.handle!=INVALID_HANDLE_VALUE;
  lock.Release();
  CHARRANGE caret{};
  NotesSelection(editor,caret);
  const bool preserved=Edit(owner)==editor && NotesWindowText(editor)==text && caret.cpMin==2 &&
      caret.cpMax==6 && SendMessageW(editor,EM_CANUNDO,0,0) && !SendMessageW(editor,EM_CANREDO,0,0);
  const bool historyExact=state.pages.front().history.size()==priorHistory.size() &&
      state.pages.front().history.front().rtf==priorHistory.front().rtf &&
      state.pages.front().history.back().rtf==priorHistory.back().rtf;
  const bool exact=client_notes::SameSnapshot(before,Snapshot(state.clientRoot));
  const bool canRetry=IsWindow(dialog) && NotesWindowText(GetDlgItem(dialog,IDC_NOTES_PREVIEW))==preview;
  bool postAction=false;
  if (retry && canRetry) {
    Command(dialog,IDOK);
    const auto saved=client_notes::ReadNotebook(state.clientRoot);
    postAction=saved.pages.size()==2 && NotesPlain(ById(saved.pages,1))==preview &&
        NotesPlain(ById(saved.pages,2))==L"Independent tab";
  } else if (!retry) {
    SendMessageW(owner,WM_TIMER,1,0);
    postAction=client_notes::SameSnapshot(before,Snapshot(state.clientRoot));
  }
  std::cout<<"NOTES_HISTORY_REFUSAL locked="<<attempted<<" editorUndo="<<preserved<<" boundedHistory="<<historyExact
           <<" savedExact="<<exact<<" previewRetained="<<canRetry<<" postAction="<<postAction<<'\n';
  Check(attempted && preserved && historyExact && exact && canRetry && postAction,
        "A refused version restore preserves its editor, Undo, durable notebook and selected history");
  if (IsWindow(dialog)) DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void RestoreRetry() { RestoreRefusal(true); }
static void RestoreThenAutosave() { RestoreRefusal(false); }

static void RestoreRefreshesFind() {
  auto note=Page(L"Finding in version",L"echo echo");
  note.history.push_back({client_notes::Now(),NotesPlainRtf(L"Previous nonmatching version")});
  const auto owner=OpenNotebook(L"History refreshes active Find",{note});
  auto &state=State(owner);
  Command(owner,IDC_NOTES_FIND_TOGGLE);
  SetDlgItemTextW(owner,IDC_NOTES_FIND,L"echo");
  SendMessageW(owner,WM_TIMER,kNotesFindTimer,0);
  const auto findInfo=GetDlgItem(owner,IDC_NOTES_FIND_INFO);
  Check(NotesWindowText(findInfo)==L"2 matches","The open Find panel initially reports both matches");
  NotesLibrary library{owner,&state};
  library.history=true;
  const auto dialog=OpenLibrary(owner,library);
  Command(dialog,IDOK);
  Check(state.findVisible && NotesWindowText(Edit(owner))==L"Previous nonmatching version" &&
        NotesWindowText(findInfo)==L"No matches","Restoring the displayed version refreshes the already-open Find results");
  SendMessageW(Edit(owner),EM_UNDO,0,0);
  Check(NotesWindowText(Edit(owner))==L"echo echo","The successful restore is one native Undo action");
  if (IsWindow(dialog)) DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void ScopeRoundtrip() {
  const wchar_t *other=L"Scope other";
  const auto owner=OpenNotebook(L"Scope sibling",{Page(L"Local collision",L"Local separate payload")});
  auto &state=State(owner);
  Fixture(other);
  auto page=Page(L"Other collision",L"Foreign unique payload");
  page.id=1;
  const auto foreign=g_sDataDir/L"Sites"/other;
  Check(client_notes::WriteNotebook(foreign,{page},client_notes::ReadNotebook(foreign)),
        "Another client starts with the same notebook-local identity");
  const auto before=Snapshot(state.clientRoot),foreignBefore=Snapshot(foreign);
  NotesLibrary library{owner,&state};
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,1);
  Choose(dialog,IDC_NOTES_SCOPE,1);
  SetDlgItemTextW(dialog,IDC_NOTES_QUERY,L"foreign unique");
  SendMessageW(dialog,WM_TIMER,1,0);
  Check(library.allClients && library.readOnly && !library.selecting && library.selected.empty() &&
        library.results.size()==1 && library.origins[library.results.front()].first==other &&
        !IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_ARCHIVE)),
        "The combined search shows only the intended client and clears old ticks");
  Choose(dialog,IDC_NOTES_SCOPE,0);
  Check(library.state==&state && library.results.empty() && library.selected.empty() &&
        client_notes::SameSnapshot(before,Snapshot(state.clientRoot)) &&
        client_notes::SameSnapshot(foreignBefore,Snapshot(foreign)),
        "Returning to this client keeps the current search but no foreign results or mutations");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void WaitForStatusFilter() {
  auto pending=Page(L"First pending",L"Keep this note");
  pending.status=2;
  auto resolved=Page(L"Second resolved",L"Independently resolved");
  resolved.status=4;
  const auto owner=OpenNotebook(L"Status and queued archive",{pending,resolved});
  auto &state=State(owner);
  const auto before=Snapshot(state.clientRoot);
  NotesLibrary library{owner,&state};
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,1);
  Choose(dialog,IDC_NOTES_STATUS_FILTER,5);
  Check(library.results.empty() && library.selected.empty() && !IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_ARCHIVE)),
        "Status changes immediately clear old bulk targets before the debounce completes");
  Command(dialog,IDC_NOTES_ARCHIVE);
  SendMessageW(dialog,WM_TIMER,1,0);
  Check(library.results==std::vector<size_t>{1} && library.selected.empty() &&
        client_notes::SameSnapshot(before,Snapshot(state.clientRoot)),
        "A queued Archive during refresh cannot affect the old tick or new preview");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void WaitForTagFilter() {
  auto note=Page(L"First tagged",L"Current draft");
  note.tags={L"alpha"};
  const auto owner=OpenNotebook(L"Tags and queued handover",{note});
  auto &state=State(owner);
  const auto before=Snapshot(state.clientRoot);
  NotesLibrary library{owner,&state};
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,1);
  Select(Edit(owner),-1,-1);
  Type(owner,L" remains pending");
  SetDlgItemTextW(dialog,IDC_NOTES_TAG_FILTER,L"missing tag");
  Check(library.results.empty() && library.selected.empty() && !IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_BATCH_EXPORT)),
        "The tag filter disables export and invalidates previous ticks immediately");
  const auto dest=g_sDataDir/L"queued-handover.html";
  files.push_back(dest.wstring());
  Command(dialog,IDC_NOTES_BATCH_EXPORT);
  Check(!fs::exists(dest) && files.size()==1 && client_notes::SameSnapshot(before,Snapshot(state.clientRoot)),
        "A queued handover without a valid selection neither opens its picker nor saves an unrelated pending edit");
  files.clear();
  SendMessageW(dialog,WM_TIMER,1,0);
  Check(library.results.empty() && NotesWindowText(Edit(owner))==L"Current draft remains pending",
        "The empty view still leaves the separate pending editor intact");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void ScopedTrashDelete() {
  auto first=Page(L"Scope one",L"First selected");
  auto second=Page(L"Scope two",L"Second selected");
  auto unticked=Page(L"Scope only preview",L"Unticked stays");
  auto hidden=Page(L"Private hidden",L"Hidden stays");
  first.deleted=second.deleted=unticked.deleted=hidden.deleted=true;
  auto active=Page(L"Current untouched",L"Independent active");
  hidden.history.push_back({client_notes::Now(),NotesPlainRtf(L"Hidden revision remains")});
  const auto owner=OpenNotebook(L"Delete selected filtered Trash",{active,first,second,unticked,hidden});
  auto &state=State(owner);
  NotesLibrary library{owner,&state};
  library.initialFilter=3;
  const auto dialog=OpenLibrary(owner,library);
  SetDlgItemTextW(dialog,IDC_NOTES_QUERY,L"scope");
  SendMessageW(dialog,WM_TIMER,1,0);
  Check(library.results.size()==3,"The trash search includes three visible rows and one hidden note");
  Tick(dialog,library,2);Tick(dialog,library,3);
  SelectLibraryNote(dialog,library,4);
  answers.push_back(IDYES);
  Command(dialog,IDC_NOTES_DELETE);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(answers.empty() && lastNotice.find(L"2 selected notes")!=std::wstring::npos &&
        saved.pages.size()==3 && ById(saved.pages,4).deleted && ById(saved.pages,5).deleted &&
        ById(saved.pages,5).history.size()==1 && state.attachedPageId==1,
        "Permanent deletion confirms just two ticks and preserves the preview-only and hidden notes");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void MixedRestoreTargetsOnlyArchive() {
  auto first=Page(L"Current target",L"Keep current editor");
  auto second=Page(L"Archive target",L"Restore matched archive");
  auto third=Page(L"Archive unticked",L"Keep archived");
  second.open=third.open=false;
  second.archived=third.archived=true;
  const auto owner=OpenNotebook(L"Restore mixed lifecycle ticks",{first,second,third});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  NotesLibrary library{owner,&state};
  library.initialFilter=4;
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,1);Tick(dialog,library,2);
  Command(dialog,IDC_NOTES_RESTORE);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==3 && ById(saved.pages,1).open && !ById(saved.pages,2).archived &&
        !ById(saved.pages,2).open && ById(saved.pages,3).archived && library.selected.empty() &&
        Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0),
        "Mixed bulk Restore only restores the ticked Archive note and preserves the current editor and Undo");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void RetryLockedBulkArchive() {
  const auto owner=OpenNotebook(L"Bulk archive lock retry",
      {Page(L"Active",L"Keep active"),Page(L"First selected",L"First archive"),Page(L"Second selected",L"Second archive")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto before=Snapshot(state.clientRoot);
  const auto editor=Edit(owner);
  NotesLibrary library{owner,&state};
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,2);Tick(dialog,library,3);
  const auto lock=LockNotebook(state.clientRoot);
  Command(dialog,IDC_NOTES_ARCHIVE);
  CloseHandle(lock);
  Check(library.selected.size()==2 && !ById(state.pages,2).archived && !ById(state.pages,3).archived &&
        Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) &&
        client_notes::SameSnapshot(before,Snapshot(state.clientRoot)),
        "A blocked bulk Archive preserves both ticks, original notebook and active Undo");
  Command(dialog,IDC_NOTES_ARCHIVE);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(ById(saved.pages,1).open && ById(saved.pages,2).archived && ById(saved.pages,3).archived &&
        library.selected.empty() && Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0),
        "Retry archives both selected siblings together without changing the active editor");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static void NaturalTicketSortClearsTicks() {
  auto later=Page(L"Ticket ten",L"Sorting metadata only");
  auto earlier=Page(L"Ticket nine",L"Sorting metadata only");
  later.ticket=L"Case-10";
  earlier.ticket=L"Case-9";
  const auto owner=OpenNotebook(L"Ticket sort and stale ticks",{later,earlier});
  auto &state=State(owner);
  const auto before=Snapshot(state.clientRoot);
  NotesLibrary library{owner,&state};
  const auto dialog=OpenLibrary(owner,library);
  Tick(dialog,library,1);
  Choose(dialog,IDC_NOTES_SORT,3);
  SendMessageW(dialog,WM_TIMER,1,0);
  Check(library.results==std::vector<size_t>{1,0} && library.selected.empty() &&
        client_notes::SameSnapshot(before,Snapshot(state.clientRoot)),
        "Natural ticket sorting places nine before ten and invalidates ticks without changing notebook data");
  DestroyWindow(dialog);
  DestroyWindow(owner);
}

static bool Run(unsigned round) {
  const std::pair<const char *,void (*)()> cases[]={
      {"history-refused-publication-retains-preview-and-undo",RestoreRetry},
      {"history-refused-publication-does-not-reappear-on-autosave",RestoreThenAutosave},
      {"history-restore-refreshes-visible-find-results",RestoreRefreshesFind},
      {"library-scope-roundtrip-clears-colliding-client-ticks",ScopeRoundtrip},
      {"library-status-change-disarms-queued-bulk-archive",WaitForStatusFilter},
      {"library-tag-change-disarms-queued-batch-export",WaitForTagFilter},
      {"library-trash-bulk-delete-excludes-unticked-and-hidden",ScopedTrashDelete},
      {"library-bulk-restore-keeps-current-membership",MixedRestoreTargetsOnlyArchive},
      {"library-locked-bulk-archive-preserves-ticks-for-retry",RetryLockedBulkArchive},
      {"library-natural-ticket-sort-clears-ticks",NaturalTicketSortClearsTicks}};
  const auto &[name,scenario]=cases[round-1];
  std::cout<<"Notes new scenario "<<round<<": "<<name<<'\n';
  scenario();
  return true;
}

}
