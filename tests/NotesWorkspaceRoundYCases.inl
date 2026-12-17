namespace notes_workspace_round_y_cases {

using notes_save_actions::LockNotebook;
using notes_save_actions::RememberUndo;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;
using notes_workspace_round_x_cases::kOrphan;
using notes_workspace_round_x_cases::ReadPrivateFile;
using notes_workspace_round_x_cases::SeedOrphan;
using notes_workspace_round_x_cases::AcceptRecovery;

static constexpr wchar_t kSecondOrphan[]=L"ctSpaces-notes-draft-4294967293.ctn";

static auto Snapshot(const fs::path &root) {
  return client_notes::ReadNotebook(root).notebook_snapshot;
}

static client_notes::NotePage ChangedPage(const ClientNotesDialogState &state,const wchar_t *text) {
  auto page=state.pages.front();
  page.rtf=NotesPlainRtf(text);
  return page;
}

static std::string SeedSecondOrphan(const fs::path &root,const client_notes::NotePage &page) {
  std::string bytes;
  Check(client_notes::SerializeNotebook({page},bytes) && client_notes::WriteAuxiliary(root,kSecondOrphan,bytes),
      "Write a second private orphan for a different exited session");
  return bytes;
}

static void LockAndAcceptRecovery(HWND owner) {
  const auto lock=LockNotebook(State(owner).clientRoot);
  AcceptRecovery(owner);
  CloseHandle(lock);
}

static void SaveAfterRefusedRecovery() {
  constexpr auto client=L"Orphan retry after native publication lock";
  constexpr auto draftText=L"Recovered content after lock";
  const auto owner=OpenNotebook(client,{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto root=state.clientRoot;
  const auto editor=Edit(owner);
  const auto prior=Snapshot(root);
  const auto input=SeedOrphan(state,{ChangedPage(state,draftText)});
  LockAndAcceptRecovery(owner);
  const bool kept=state.pages.size()==1 && Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) &&
      !state.draftIdentity.valid && client_notes::SameSnapshot(prior,Snapshot(root));
  Check(ReadPrivateFile(root/kOrphan).bytes==input,"A refused recovery retains the complete original orphan");
  Save(owner);
  const bool ordinaryKept=client_notes::SameSnapshot(prior,Snapshot(root));
  CloseClientNotesDialog(owner,state);
  const auto reopened=Open(client);
  AcceptRecovery(reopened);
  const auto saved=client_notes::ReadNotebook(root);
  const auto recovered=std::ranges::count_if(saved.pages,[&](const auto &page){return NotesPlain(page)==draftText;});
  std::cout << "Refused recovery kept editor/Undo=" << kept << "; ordinary save exact=" << ordinaryKept
            << "; recovered copies after reopen=" << recovered << '\n';
  Check(kept && ordinaryKept && saved.pages.size()==2 && recovered==1 && !fs::exists(root/kOrphan),
      "Refused recovery creates no pending copy, and reopening recovers the orphan exactly once");
  DestroyWindow(reopened);
}

static void RefusedAllocationKeepsOrphan() {
  const auto owner=OpenNotebook(L"Orphan allocation refusal with two active copies",{Page(L"Existing note",L"Existing text")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto prior=Snapshot(state.clientRoot);
  auto second=Page(L"Second draft tab",L"Second recovered work");
  second.id=17;
  const auto input=SeedOrphan(state,{ChangedPage(state,L"First recovered work"),second});
  failNextNotesEditor=true;
  AcceptRecovery(owner);
  Check(!failNextNotesEditor && state.pages.size()==1 && Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) &&
      client_notes::SameSnapshot(prior,Snapshot(state.clientRoot)) && ReadPrivateFile(state.clientRoot/kOrphan).bytes==input,
      "Allocation refusal keeps the prior editor, exact notebook and both orphan notes");
  AcceptRecovery(owner);
  Check(state.pages.size()==3 && NotesWindowText(Edit(owner))==L"Second recovered work" && !fs::exists(state.clientRoot/kOrphan),
      "A later allocation succeeds and recovers both notes");
  DestroyWindow(owner);
}

static void ClosedWorkspaceRecovery() {
  const auto owner=OpenNotebook(L"Orphan recovery keeps closed workspace",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  Command(owner,IDC_NOTES_CLOSE_TAB);
  Check(!HasActiveNote(state) && state.closedPages==std::vector<uint64_t>{1},"Close the only editor before accepting both closed recovery entries");
  auto archive=ChangedPage(state,L"Recovered Archive"),trash=Page(L"Trashed draft",L"Recovered Trash");
  archive.archived=true;
  trash.id=5;
  trash.deleted=true;
  archive.open=archive.active=trash.open=trash.active=false;
  const auto input=SeedOrphan(state,{archive,trash});
  const auto prior=Snapshot(state.clientRoot);
  LockAndAcceptRecovery(owner);
  Check(!HasActiveNote(state) && state.pages.size()==1 && client_notes::SameSnapshot(prior,Snapshot(state.clientRoot)) &&
      ReadPrivateFile(state.clientRoot/kOrphan).bytes==input,"Refused recovery keeps a closed workspace and its exact source");
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(!HasActiveNote(state) && !state.attachedEditor && saved.pages.size()==3 && saved.pages[1].archived && saved.pages[2].deleted &&
      state.closedPages==std::vector<uint64_t>{1} && !fs::exists(state.clientRoot/kOrphan),
      "Successful recovery keeps Archive and Trash copies closed without changing reopen history");
  DestroyWindow(owner);
}

static bool IsRecoveryConfirmation(const wchar_t *caption) {
  return !wcscmp(caption,L"Recover notes") && lastNotice.starts_with(L"A recoverable draft from an earlier session");
}

static void OnlyFirstOrphanCommits() {
  const auto owner=OpenNotebook(L"One of two orphan publications succeeds",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  const auto root=state.clientRoot;
  const auto firstBytes=SeedOrphan(state,{ChangedPage(state,L"One recovered source")});
  const auto secondBytes=SeedSecondOrphan(root,ChangedPage(state,L"Another recovered source"));
  HANDLE lock=INVALID_HANDLE_VALUE;
  unsigned confirmations=0;
  notesNoticeObserver=[&](const wchar_t *caption) {
    if (IsRecoveryConfirmation(caption) && ++confirmations==2) lock=LockNotebook(root);
  };
  answers.push_back(IDYES);
  answers.push_back(IDYES);
  NotesRecoverDrafts(owner,state);
  notesNoticeObserver={};
  Check(confirmations==2 && lock!=INVALID_HANDLE_VALUE && answers.empty(),"Both orphans were offered and the second publication was blocked");
  CloseHandle(lock);
  const auto committed=client_notes::ReadNotebook(root);
  const bool firstRemains=fs::exists(root/kOrphan);
  const auto remaining=root/(firstRemains ? kOrphan : kSecondOrphan);
  Check(state.pages.size()==2 && committed.pages.size()==2 && !fs::exists(root/(firstRemains ? kSecondOrphan : kOrphan)) &&
      ReadPrivateFile(remaining).bytes==(firstRemains ? firstBytes : secondBytes) && NotesWindowText(Edit(owner))==
      (firstRemains ? L"Another recovered source" : L"One recovered source"),"Only the committed orphan is consumed, and the failed source stays byte exact");
  Save(owner);
  Check(client_notes::SameSnapshot(committed.notebook_snapshot,Snapshot(root)),"Ordinary save does not silently stage the second source");
  DestroyWindow(owner);
}

static void CompetingWriterDuringRecovery() {
  const auto owner=OpenNotebook(L"Recovery competing current notebook writer",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto input=SeedOrphan(state,{ChangedPage(state,L"Earlier unsaved content")});
  bool wrote=false;
  notesNoticeObserver=[&](const wchar_t *caption) {
    if (!IsRecoveryConfirmation(caption)) return;
    const auto other=client_notes::ReadNotebook(state.clientRoot);
    auto pages=other.pages;
    pages.front().ticket=L"New competing ticket";
    wrote=client_notes::WriteNotebook(state.clientRoot,pages,other);
  };
  AcceptRecovery(owner);
  notesNoticeObserver={};
  const auto disk=client_notes::ReadNotebook(state.clientRoot);
  Check(wrote && disk.pages.size()==1 && disk.pages.front().ticket==L"New competing ticket" && state.pages.size()==1 &&
      Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) && ReadPrivateFile(state.clientRoot/kOrphan).bytes==input,
      "A competing write during confirmation preserves the newer notebook, prior editor and full orphan");
  DestroyWindow(owner);
}

static void AllOpenCopiesLastActive() {
  const auto owner=OpenNotebook(L"Recover three open copies",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  auto second=Page(L"Second copy",L"Second work"),third=Page(L"Third copy",L"Third work");
  second.id=30;
  third.id=31;
  SeedOrphan(state,{ChangedPage(state,L"First work"),second,third});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==4 && saved.pages[1].open && saved.pages[2].open && saved.pages[3].open &&
      !saved.pages[0].active && !saved.pages[1].active && !saved.pages[2].active && saved.pages[3].active &&
      state.attachedPageId==saved.pages[3].id && NotesWindowText(Edit(owner))==L"Third work" &&
      SendMessageW(editor,EM_CANUNDO,0,0) && !fs::exists(state.clientRoot/kOrphan),
      "All recovered open notes retain their order, and only the final copy becomes active");
  DestroyWindow(owner);
}

static void ClosedTitleCollision() {
  auto reserved=Page(L"Report recovered",L"Previous separate archived content");
  reserved.archived=true;
  reserved.open=false;
  const auto owner=OpenNotebook(L"Recovery reserves archived titles",{Page(L"Report",L"Saved work"),reserved});
  auto &state=State(owner);
  SeedOrphan(state,{ChangedPage(state,L"Draft has distinct text")});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==3 && saved.pages[1].archived && saved.pages[1].name==L"Report recovered" &&
      saved.pages[2].name==L"Report recovered 2" && NotesWindowText(Edit(owner))==L"Draft has distinct text",
      "Recovered title respects a closed archived note's reserved name");
  DestroyWindow(owner);
}

static void MalformedOrphanLifetime() {
  const auto owner=OpenNotebook(L"Recovery ignores malformed lifetime name",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  const auto bytes=SeedOrphan(state,{ChangedPage(state,L"Use exactly one valid orphan")});
  const auto malformed=state.clientRoot/L"ctSpaces-notes-draft-4294967293-invalid-lifetime.ctn";
  Put(malformed,bytes);
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==2 && NotesWindowText(Edit(owner))==L"Use exactly one valid orphan" &&
      ReadPrivateFile(malformed).bytes==bytes && !fs::exists(state.clientRoot/kOrphan),"A valid payload with a malformed lifetime name is never recovered or removed");
  DestroyWindow(owner);
}

static void AcceptAndDeclineDifferentOrphans() {
  const auto owner=OpenNotebook(L"Recovery accepts only one of two sources",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  const auto root=state.clientRoot;
  const auto firstBytes=SeedOrphan(state,{ChangedPage(state,L"One source text")});
  const auto secondBytes=SeedSecondOrphan(root,ChangedPage(state,L"Other source text"));
  answers.push_back(IDNO);
  answers.push_back(IDYES);
  NotesRecoverDrafts(owner,state);
  const bool firstRemains=fs::exists(root/kOrphan);
  const auto remaining=root/(firstRemains ? kOrphan : kSecondOrphan);
  Check(answers.empty() && client_notes::ReadNotebook(root).pages.size()==2 && !fs::exists(root/(firstRemains ? kSecondOrphan : kOrphan)) &&
      ReadPrivateFile(remaining).bytes==(firstRemains ? firstBytes : secondBytes) && NotesWindowText(Edit(owner))==
      (firstRemains ? L"Other source text" : L"One source text"),"Declining one orphan preserves its exact bytes while the accepted source is consumed");
  DestroyWindow(owner);
}

static void ExportAfterRefusedRecovery() {
  const auto owner=OpenNotebook(L"Notebook export following a refused orphan",{Page(L"Existing note",L"Existing work")});
  auto &state=State(owner);
  const auto input=SeedOrphan(state,{ChangedPage(state,L"Prior draft should remain in recovery")});
  LockAndAcceptRecovery(owner);
  const auto output=g_sDataDir/L"notebook-without-refused-orphan.ctn";
  files.push_back(output.wstring());
  Command(owner,IDC_NOTES_EXPORT_ALL);
  std::vector<client_notes::NotePage> pages;
  Check(client_notes::ParseNotebook(ReadPrivateFile(output).bytes,pages) && pages.size()==1 && NotesPlain(pages.front())==L"Existing work" &&
      ReadPrivateFile(state.clientRoot/kOrphan).bytes==input,"Notebook export contains only the original live notebook and keeps the refused orphan available");
  DestroyWindow(owner);
}

static bool Run(unsigned round) {
  const std::pair<const char *,void (*)()> cases[]={
      {"orphan-recovery-locked-save-cannot-duplicate-on-reopen",SaveAfterRefusedRecovery},
      {"orphan-recovery-refused-editor-allocation-keeps-entire-draft",RefusedAllocationKeepsOrphan},
      {"orphan-recovery-closed-workspace-keeps-archive-and-trash",ClosedWorkspaceRecovery},
      {"orphan-recovery-consumes-only-first-successful-file",OnlyFirstOrphanCommits},
      {"orphan-recovery-preserves-competing-notebook-version",CompetingWriterDuringRecovery},
      {"orphan-recovery-seeds-all-open-copies-with-last-active",AllOpenCopiesLastActive},
      {"orphan-recovery-reserves-closed-title-collisions",ClosedTitleCollision},
      {"orphan-recovery-skips-malformed-lifetime-name",MalformedOrphanLifetime},
      {"orphan-recovery-declines-one-source-and-consumes-other",AcceptAndDeclineDifferentOrphans},
      {"notebook-export-after-refused-recovery-excludes-untouched-orphan",ExportAfterRefusedRecovery}};
  const auto &[name,scenario]=cases[round-1];
  std::cout << "Notes new scenario " << round << ": " << name << '\n';
  scenario();
  return true;
}

}
