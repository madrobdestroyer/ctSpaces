namespace notes_workspace_round_w_cases {

using notes_save_actions::LockNotebook;
using notes_save_actions::RememberUndo;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;

static auto Snapshot(const fs::path &root) {
  return client_notes::ReadNotebook(root).notebook_snapshot;
}

static void SeedBatchFile(const fs::path &source, std::vector<client_notes::NotePage> pages) {
  for (size_t i=0; i<pages.size(); ++i) pages[i].id=50+i;
  std::string bytes;
  Check(client_notes::SerializeNotebook(pages,bytes), "Prepare a valid private source notebook");
  Put(source,bytes);
}

static void UseBatchFile(HWND owner, const fs::path &source, int response=IDOK) {
  files.push_back(source.wstring());
  answers.push_back(response);
  Command(owner,IDC_NOTES_IMPORT);
  answers.clear();
}

static auto StandardBatch(const fs::path &source) {
  SeedBatchFile(source,{Page(L"First import",L"First source body"),Page(L"Second import",L"Second source body")});
  return client_notes::ReadFileSnapshot(source.parent_path(),source.filename().c_str(),client_notes::kMaxNotebookBytes);
}

static void RefusedSaveThenRetry() {
  const auto owner=OpenNotebook(L"Refused notebook batch save",{Page(L"Existing note",L"Private existing text")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto saved=Snapshot(state.clientRoot);
  const auto source=g_sDataDir/L"locked-import.ctn";
  const auto input=StandardBatch(source);
  HANDLE lock=INVALID_HANDLE_VALUE;
  notesNoticeObserver=[&](const wchar_t *caption) {
    if (!wcscmp(caption,L"Import notebook preview")) lock=LockNotebook(state.clientRoot);
  };
  UseBatchFile(owner,source);
  notesNoticeObserver={};
  Check(lock!=INVALID_HANDLE_VALUE,"The destination replacement lock arrives during the notebook confirmation");
  CloseHandle(lock);
  const bool keptState=state.pages.size()==1 && TabIds(state)==std::vector<uint64_t>{1} &&
      Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) && !state.draftIdentity.valid;
  Check(client_notes::SameSnapshot(saved,Snapshot(state.clientRoot)),"The refused import initially leaves the destination file byte exact");
  Save(owner);
  const auto actual=client_notes::ReadNotebook(state.clientRoot);
  const bool keptDisk=client_notes::SameSnapshot(saved,actual.notebook_snapshot);
  std::cout << "Refused import kept original tab/editor/Undo=" << keptState
            << "; ordinary save exact=" << keptDisk << "; saved page count=" << actual.pages.size() << '\n';
  Check(keptState && keptDisk,"Refused notebook import stages no partial batch in memory or in a later ordinary save");
  UseBatchFile(owner,source);
  const auto retried=client_notes::ReadNotebook(state.clientRoot);
  Check(retried.pages.size()==3 && retried.pages[1].name==L"First import" && retried.pages[2].name==L"Second import" &&
      NotesPlain(retried.pages[1])==L"First source body" && NotesWindowText(Edit(owner))==L"Second source body" &&
      SendMessageW(editor,EM_CANUNDO,0,0),"Explicit retry imports both notes exactly once and keeps the prior editor Undo");
  Check(client_notes::SameSnapshot(input,client_notes::ReadFileSnapshot(source.parent_path(),source.filename().c_str(),client_notes::kMaxNotebookBytes)),
      "Import and retry preserve the original source file");
  DestroyWindow(owner);
}

static void EditorAllocationRefusal() {
  const auto owner=OpenNotebook(L"Notebook import cannot load editor",{Page(L"Existing note",L"Previous text")});
  auto &state=State(owner);
  const auto editor=Edit(owner);
  const auto saved=Snapshot(state.clientRoot);
  const auto source=g_sDataDir/L"allocation-import.ctn";
  StandardBatch(source);
  failNextNotesEditor=true;
  UseBatchFile(owner,source);
  Check(!failNextNotesEditor && state.pages.size()==1 && Edit(owner)==editor &&
      client_notes::SameSnapshot(saved,Snapshot(state.clientRoot)),"An editor allocation failure saves none of the imported notes");
  UseBatchFile(owner,source);
  Check(state.pages.size()==3 && NotesWindowText(Edit(owner))==L"Second source body","The batch can be retried after editor allocation recovers");
  DestroyWindow(owner);
}

static void ArchiveTrashCopies() {
  const auto owner=OpenNotebook(L"Recover archive and trash from notebook",{Page(L"Existing note",L"Previous text")});
  auto &state=State(owner);
  auto archived=Page(L"Archived source",L"Archive body");
  auto deleted=Page(L"Trash source",L"Trash body");
  archived.archived=deleted.deleted=true;
  archived.open=deleted.open=false;
  archived.tags={L"handover"};
  deleted.zoom=150;
  const auto source=g_sDataDir/L"archive-trash-import.ctn";
  SeedBatchFile(source,{archived,deleted});
  UseBatchFile(owner,source);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==3 && saved.pages[1].open && !saved.pages[1].archived && !saved.pages[1].deleted &&
      saved.pages[1].tags==archived.tags && NotesPlain(saved.pages[1])==L"Archive body" &&
      saved.pages[2].open && !saved.pages[2].deleted && saved.pages[2].zoom==150 &&
      NotesPlain(saved.pages[2])==L"Trash body","Import recovers archive and trash copies with original work metadata");
  DestroyWindow(owner);
}

static void CancelPreview() {
  const auto owner=OpenNotebook(L"Canceled notebook import preview",{Page(L"Existing note",L"Previous text")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  Select(editor,1,5);
  Save(owner);
  const auto saved=Snapshot(state.clientRoot);
  const auto source=g_sDataDir/L"declined-import.ctn";
  StandardBatch(source);
  UseBatchFile(owner,source,IDCANCEL);
  CHARRANGE selection{};
  NotesSelection(editor,selection);
  Check(state.pages.size()==1 && Edit(owner)==editor && selection.cpMin==1 && selection.cpMax==5 &&
      SendMessageW(editor,EM_CANUNDO,0,0) && client_notes::SameSnapshot(saved,Snapshot(state.clientRoot)),
      "Canceling a valid multi-note preview preserves the saved notebook, caret selection and Undo");
  DestroyWindow(owner);
}

static void ArchivedTitleCollisions() {
  auto archived=Page(L"Shared Name",L"Archived original");
  archived.archived=true;
  archived.open=false;
  const auto owner=OpenNotebook(L"Notebook import with archived title collisions",
      {Page(L"Shared Name 2",L"Open original"),archived});
  auto &state=State(owner);
  const auto source=g_sDataDir/L"collision-import.ctn";
  SeedBatchFile(source,{Page(L"shared name",L"First copy"),Page(L"shared name 3",L"Second copy")});
  UseBatchFile(owner,source);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==4 && saved.pages[1].archived && NotesPlain(saved.pages[1])==L"Archived original" &&
      saved.pages[2].name==L"shared name 3" && saved.pages[3].name==L"shared name 3 2" &&
      NotesPlain(saved.pages[2])==L"First copy" && NotesPlain(saved.pages[3])==L"Second copy",
      "Shared names are resolved against existing archive and earlier batch members while keeping order");
  DestroyWindow(owner);
}

static void EmptyWorkspace() {
  const auto owner=OpenNotebook(L"Notebook import into empty workspace",{Page(L"Closed original",L"Previous text")});
  auto &state=State(owner);
  Command(owner,IDC_NOTES_CLOSE_TAB);
  Check(!HasActiveNote(state) && state.closedPages==std::vector<uint64_t>{1},"Arrange a saved notebook with no open tabs");
  const auto source=g_sDataDir/L"empty-workspace-import.ctn";
  StandardBatch(source);
  UseBatchFile(owner,source);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==3 && !saved.pages[0].open && !saved.pages[0].active && saved.pages[1].open && !saved.pages[1].active &&
      saved.pages[2].active && state.closedPages==std::vector<uint64_t>{1} && state.attachedPageId==saved.pages[2].id,
      "Import opens each copy and only the final copy becomes active in a previously empty workspace");
  DestroyWindow(owner);
}

static void CompetingNotebookWriter() {
  const auto owner=OpenNotebook(L"Notebook import concurrent writer",{Page(L"Existing note",L"Private existing text")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto source=g_sDataDir/L"different-writer-import.ctn";
  StandardBatch(source);
  bool wrote=false;
  notesNoticeObserver=[&](const wchar_t *caption) {
    if (wcscmp(caption,L"Import notebook preview")) return;
    const auto current=client_notes::ReadNotebook(state.clientRoot);
    auto pages=current.pages;
    pages.front().ticket=L"Newer saved ticket";
    wrote=client_notes::WriteNotebook(state.clientRoot,pages,current);
  };
  UseBatchFile(owner,source);
  notesNoticeObserver={};
  const auto latest=client_notes::ReadNotebook(state.clientRoot);
  Check(wrote && latest.pages.size()==1 && latest.pages.front().ticket==L"Newer saved ticket" &&
      state.pages.size()==1 && Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) && !state.draftIdentity.valid,
      "Import refuses the whole batch when another writer publishes during confirmation");
  DestroyWindow(owner);
}

static void ConfirmedSourceSnapshot() {
  const auto owner=OpenNotebook(L"Notebook import uses confirmed source snapshot",{Page(L"Existing note",L"Previous text")});
  auto &state=State(owner);
  const auto source=g_sDataDir/L"unicode-\u00e5-\u4e2d.CTN";
  StandardBatch(source);
  bool replaced=false;
  notesNoticeObserver=[&](const wchar_t *caption) {
    if (wcscmp(caption,L"Import notebook preview")) return;
    SeedBatchFile(source,{Page(L"Replacement file",L"New external file contents")});
    replaced=true;
  };
  UseBatchFile(owner,source);
  notesNoticeObserver={};
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(replaced && saved.pages.size()==3 && NotesPlain(saved.pages[1])==L"First source body" &&
      NotesPlain(saved.pages[2])==L"Second source body","Uppercase extension and Unicode filename import the previewed snapshot if the file changes later");
  DestroyWindow(owner);
}

static void BatchOverCapacity() {
  std::vector<client_notes::NotePage> pages;
  pages.reserve(client_notes::kMaxPages-1);
  for (size_t i=0; i<client_notes::kMaxPages-1; ++i) {
    client_notes::NotePage page{L"Kept note "+std::to_wstring(i),true,"{\\rtf1 Kept body}",{}};
    page.open=i==0;
    pages.push_back(std::move(page));
  }
  const auto owner=OpenNotebook(L"Notebook import batch exceeds capacity",std::move(pages));
  auto &state=State(owner);
  const auto source=g_sDataDir/L"over-capacity-import.ctn";
  StandardBatch(source);
  Save(owner);
  const auto saved=Snapshot(state.clientRoot);
  lastNotice.clear();
  UseBatchFile(owner,source);
  Check(state.pages.size()==client_notes::kMaxPages-1 && lastNotice.find(L"10,000")!=std::wstring::npos &&
      client_notes::SameSnapshot(saved,Snapshot(state.clientRoot)),"A two-note batch cannot take a single remaining slot");
  DestroyWindow(owner);
}

static void LinkedRevisionMetadata() {
  const auto owner=OpenNotebook(L"Notebook import with linked history",{Page(L"Existing note",L"Previous text")});
  auto &state=State(owner);
  auto sourcePage=Page(L"Ticketed source",L"Current text");
  sourcePage.ticket=L"INC-007";
  sourcePage.ticketUrl=L"https://example.test/current";
  const std::vector<std::pair<std::wstring,std::wstring>> links{{L"Old",L"https://example.test/previous"}};
  const std::vector<client_notes::LinkRange> ranges{{0,3,0}};
  client_notes::RememberRevision(sourcePage,NotesPlainRtf(L"Old text"),true,&links,&ranges,true);
  const auto source=g_sDataDir/L"linked-history-import.ctn";
  SeedBatchFile(source,{sourcePage,Page(L"Latest tab",L"Distinct view")});
  UseBatchFile(owner,source);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==3 && saved.pages[1].ticket==sourcePage.ticket && saved.pages[1].ticketUrl==sourcePage.ticketUrl &&
      saved.pages[1].history.size()==1 && saved.pages[1].history.front().links==links &&
      saved.pages[1].history.front().linkRanges==ranges && saved.pages[1].history.front().linkRangesKnown,
      "Batch import preserves saved ticket metadata and exact linked revision targets and ranges");
  DestroyWindow(owner);
}

static bool Run(unsigned round) {
  const std::pair<const char *, void (*)()> cases[]={
      {"notebook-import-save-refusal-then-retry",RefusedSaveThenRetry},
      {"notebook-import-editor-allocation-refusal",EditorAllocationRefusal},
      {"notebook-import-restores-archive-and-trash-as-copies",ArchiveTrashCopies},
      {"notebook-import-cancel-keeps-caret-and-undo",CancelPreview},
      {"notebook-import-resolves-archived-title-collisions",ArchivedTitleCollisions},
      {"notebook-import-into-empty-workspace",EmptyWorkspace},
      {"notebook-import-preserves-competing-saved-notebook",CompetingNotebookWriter},
      {"notebook-import-keeps-confirmed-file-snapshot",ConfirmedSourceSnapshot},
      {"notebook-import-refuses-whole-batch-over-capacity",BatchOverCapacity},
      {"notebook-import-keeps-linked-revision-metadata",LinkedRevisionMetadata}};
  const auto &[name,scenario]=cases[round-1];
  std::cout << "Notes new scenario " << round << ": " << name << '\n';
  scenario();
  return true;
}

}
