namespace notes_workspace_round_x_cases {

using notes_save_actions::RememberUndo;
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;

static constexpr wchar_t kOrphan[]=L"ctSpaces-notes-draft-4294967294.ctn";

static auto ReadPrivateFile(const fs::path &path) {
  return client_notes::ReadFileSnapshot(path.parent_path(),path.filename().c_str(),client_notes::kMaxNotebookBytes);
}

static auto SeedOrphan(const ClientNotesDialogState &state,const std::vector<client_notes::NotePage> &pages) {
  std::string bytes;
  Check(client_notes::SerializeNotebook(pages,bytes) && client_notes::WriteAuxiliary(state.clientRoot,kOrphan,bytes),
      "Write a valid private recovery file for an exited session");
  return bytes;
}

static void AcceptRecovery(HWND owner) {
  answers.push_back(IDYES);
  NotesRecoverDrafts(owner,State(owner));
  Check(answers.empty(),"Recovery used the actual guarded confirmation");
}

static HWND OpenWithSlots(const wchar_t *client,size_t freeSlots) {
  std::vector<client_notes::NotePage> pages;
  pages.reserve(client_notes::kMaxPages-freeSlots);
  for (size_t i=0;i<client_notes::kMaxPages-freeSlots;++i) {
    client_notes::NotePage page{L"Saved note "+std::to_wstring(i),true,"{\\rtf1 Saved text}",{}};
    page.open=i==0;
    page.deleted=i==3;
    pages.push_back(std::move(page));
  }
  return OpenNotebook(client,std::move(pages));
}

static void NearFullRecoveryBatch() {
  const auto owner=OpenWithSlots(L"Orphan needs two available slots",1);
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  auto archived=state.pages[1],trashed=state.pages[2];
  archived.archived=true;
  archived.rtf=NotesPlainRtf(L"First unique archived work");
  trashed.deleted=true;
  trashed.rtf=NotesPlainRtf(L"Second unique Trash work");
  const auto input=SeedOrphan(state,{archived,trashed});
  const auto prior=client_notes::ReadNotebook(state.clientRoot);
  lastNotice.clear();
  AcceptRecovery(owner);
  const auto actual=client_notes::ReadNotebook(state.clientRoot);
  const bool originalKept=client_notes::SameSnapshot(prior.notebook_snapshot,actual.notebook_snapshot);
  const bool editorKept=state.pages.size()==prior.pages.size() && Edit(owner)==editor &&
      SendMessageW(editor,EM_CANUNDO,0,0);
  const bool fileKept=ReadPrivateFile(state.clientRoot/kOrphan).bytes==input;
  std::cout << "Near-limit recovery original exact=" << originalKept << "; editor/Undo and page count kept=" << editorKept
            << "; orphan exact=" << fileKept << "; saved page count=" << actual.pages.size() << '\n';
  Check(originalKept && editorKept && fileKept,"Recovery with one free slot saves neither of two changed notes and keeps the entire orphan");
  Check(lastNotice.find(L"room")!=std::wstring::npos,"Recovery explains that the notebook needs more room");
  Check(NotesChangeMembership(owner,state,{3},IDC_NOTES_DELETE) && state.pages.size()==client_notes::kMaxPages-2,
      "Free one additional slot by removing the private non-recovery Trash fixture");
  const auto root=state.clientRoot;
  CloseClientNotesDialog(owner,state);
  const auto retryOwner=Open(L"Orphan needs two available slots");
  AcceptRecovery(retryOwner);
  const auto retried=client_notes::ReadNotebook(root);
  Check(retried.pages.size()==client_notes::kMaxPages && retried.pages[retried.pages.size()-2].archived &&
      NotesPlain(retried.pages[retried.pages.size()-2])==L"First unique archived work" && retried.pages.back().deleted &&
      NotesPlain(retried.pages.back())==L"Second unique Trash work" && !fs::exists(root/kOrphan),
      "Reopening Notes saves each changed copy exactly once and removes the original orphan");
  DestroyWindow(retryOwner);
}

static void CountsOnlyChanges() {
  const auto owner=OpenWithSlots(L"Orphan has one changed and one unchanged note",1);
  auto &state=State(owner);
  auto changed=state.pages[1];
  changed.rtf=NotesPlainRtf(L"The only changed note");
  SeedOrphan(state,{state.pages[2],changed});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==client_notes::kMaxPages && NotesPlain(saved.pages.back())==L"The only changed note" &&
      !fs::exists(state.clientRoot/kOrphan),"Unchanged entries consume no additional recovery slots");
  DestroyWindow(owner);
}

static void UnchangedInFullNotebook() {
  const auto owner=OpenWithSlots(L"Full notebook with unchanged orphan",0);
  auto &state=State(owner);
  const auto prior=client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  SeedOrphan(state,{state.pages[1],state.pages[2],state.pages[3]});
  AcceptRecovery(owner);
  Check(client_notes::SameSnapshot(prior,client_notes::ReadNotebook(state.clientRoot).notebook_snapshot) &&
      !fs::exists(state.clientRoot/kOrphan),"A full notebook needs no free slot to consume a fully unchanged orphan");
  DestroyWindow(owner);
}

static void RecoveryMembership() {
  const auto owner=OpenNotebook(L"Recover active Archive and Trash copies",
      {Page(L"Current",L"Saved current"),Page(L"Earlier archive",L"Saved archive"),Page(L"Earlier Trash",L"Saved Trash")});
  auto &state=State(owner);
  auto current=state.pages[0],archive=state.pages[1],trash=state.pages[2];
  current.rtf=NotesPlainRtf(L"Recovered current text");
  archive.rtf=NotesPlainRtf(L"Recovered archive text");
  trash.rtf=NotesPlainRtf(L"Recovered Trash text");
  archive.archived=trash.deleted=true;
  archive.open=archive.active=trash.open=trash.active=false;
  SeedOrphan(state,{current,archive,trash});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==6 && saved.pages[3].open && saved.pages[3].active && state.attachedPageId==saved.pages[3].id &&
      NotesWindowText(Edit(owner))==L"Recovered current text" && saved.pages[4].archived && !saved.pages[4].open &&
      saved.pages[5].deleted && !saved.pages[5].open && !fs::exists(state.clientRoot/kOrphan),
      "Recovery keeps current, Archive and Trash copies in their intended locations");
  DestroyWindow(owner);
}

static void CorruptSibling() {
  const auto owner=OpenNotebook(L"Valid orphan beside damaged source",{Page(L"Saved note",L"Existing work")});
  auto &state=State(owner);
  const auto damaged=state.clientRoot/L"ctSpaces-notes-draft-4294967293.ctn";
  const std::string invalid="CTNBOOK1 incomplete fixture";
  Put(damaged,invalid);
  auto valid=state.pages[0];
  valid.rtf=NotesPlainRtf(L"The recoverable body");
  SeedOrphan(state,{valid});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==2 && NotesPlain(saved.pages.back())==L"The recoverable body" &&
      ReadPrivateFile(damaged).bytes==invalid && !fs::exists(state.clientRoot/kOrphan),
      "Recovery skips and preserves the corrupt source and consumes only the valid orphan");
  DestroyWindow(owner);
}

static void MetadataOnlyRecovery() {
  const auto owner=OpenNotebook(L"Recovery of a metadata-only change",{Page(L"Saved report",L"The same document text")});
  auto &state=State(owner);
  auto changed=state.pages[0];
  changed.ticket=L"INC-92";
  changed.ticketUrl=L"https://example.test/ticket-92";
  changed.tags={L"handover"};
  changed.status=2;
  SeedOrphan(state,{changed});
  AcceptRecovery(owner);
  const auto saved=client_notes::ReadNotebook(state.clientRoot);
  Check(saved.pages.size()==2 && saved.pages.front().ticket.empty() && saved.pages.front().tags.empty() &&
      saved.pages.back().ticket==changed.ticket && saved.pages.back().ticketUrl==changed.ticketUrl &&
      saved.pages.back().tags==changed.tags && saved.pages.back().status==changed.status &&
      NotesPlain(saved.pages.back())==L"The same document text", "Metadata-only recovery keeps a distinct copy without rewriting its source note");
  DestroyWindow(owner);
}

static void LockedExportRetry() {
  const auto owner=OpenNotebook(L"Notebook export destination locked",{Page(L"Saved note",L"Existing work")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto prior=client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  const auto output=g_sDataDir/L"locked-export.ctn";
  const std::string existing="Private previous export bytes";
  Put(output,existing);
  const auto lock=CreateFileW(output.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
  Check(lock!=INVALID_HANDLE_VALUE,"Hold the existing export destination against replacement");
  files.push_back(output.wstring());
  lastNotice.clear();
  Command(owner,IDC_NOTES_EXPORT_ALL);
  CloseHandle(lock);
  Check(ReadPrivateFile(output).bytes==existing && lastNotice.find(L"could not be exported")!=std::wstring::npos &&
      client_notes::SameSnapshot(prior,client_notes::ReadNotebook(state.clientRoot).notebook_snapshot) &&
      Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0), "Failed export keeps both the existing file and notebook, including Undo");
  files.push_back(output.wstring());
  Command(owner,IDC_NOTES_EXPORT_ALL);
  std::vector<client_notes::NotePage> copies;
  Check(client_notes::ParseNotebook(ReadPrivateFile(output).bytes,copies) && copies.size()==1 &&
      NotesPlain(copies.front())==L"Existing work and an undoable edit", "Retry replaces the destination with a readable notebook export");
  DestroyWindow(owner);
}

static void ExportMembershipAndHistory() {
  auto archived=Page(L"Archived history",L"Archive content");
  archived.open=false;
  archived.archived=true;
  const std::vector<std::pair<std::wstring,std::wstring>> links{{L"Old",L"https://example.test/old"}};
  const std::vector<client_notes::LinkRange> ranges{{0,3,0}};
  client_notes::RememberRevision(archived,NotesPlainRtf(L"Old note"),true,&links,&ranges,true);
  auto deleted=Page(L"Trash history",L"Trash content");
  deleted.open=false;
  deleted.deleted=true;
  const auto owner=OpenNotebook(L"Export archive Trash and history",{Page(L"Current note",L"Current content"),archived,deleted});
  const auto output=g_sDataDir/L"mixed-membership-export.ctn";
  files.push_back(output.wstring());
  Command(owner,IDC_NOTES_EXPORT_ALL);
  std::vector<client_notes::NotePage> copies;
  Check(client_notes::ParseNotebook(ReadPrivateFile(output).bytes,copies) && copies.size()==3 &&
      copies[1].archived && !copies[1].open && copies[1].history.size()==1 && copies[1].history[0].links==links &&
      copies[1].history[0].linkRanges==ranges && copies[2].deleted && !copies[2].open,
      "Notebook export retains Archive and Trash membership and exact revision link metadata");
  DestroyWindow(owner);
}

static void ReadableHandoverEscaping() {
  auto note=Page(L"Dispatch & <Printer>",L"Use <Paper> & cr\u00e8me \u4e2d");
  note.ticket=L"R\"&A";
  note.ticketUrl=L"https://example.test/?x=1&y=2";
  client_notes::RememberRevision(note,NotesPlainRtf(L"Superseded revision text"),true);
  const auto owner=OpenNotebook(L"Handover & review",{note});
  const auto output=g_sDataDir/L"escaped-handover.html";
  files.push_back(output.wstring());
  Command(owner,IDC_NOTES_HANDOVER);
  std::wstring html;
  Check(client_notes::DecodeUtf8(ReadPrivateFile(output).bytes,html) &&
      html.find(L"Handover &amp; review")!=std::wstring::npos && html.find(L"Dispatch &amp; &lt;Printer&gt;")!=std::wstring::npos &&
      html.find(L"Use &lt;Paper&gt; &amp; cr\u00e8me \u4e2d")!=std::wstring::npos &&
      html.find(L"R&quot;&amp;A")!=std::wstring::npos && html.find(L"https://example.test/?x=1&amp;y=2")!=std::wstring::npos &&
      html.find(L"Superseded revision text")==std::wstring::npos,
      "Readable handover escapes Unicode text and ticket fields and keeps revision history private");
  DestroyWindow(owner);
}

static void CancelHandover() {
  const auto owner=OpenNotebook(L"Canceled handover",{Page(L"Saved note",L"Existing text")});
  auto &state=State(owner);
  RememberUndo(owner);
  const auto editor=Edit(owner);
  const auto prior=client_notes::ReadNotebook(state.clientRoot).notebook_snapshot;
  const auto output=g_sDataDir/L"canceled-handover.html";
  const std::string previous="Existing private handover bytes";
  Put(output,previous);
  bool requested=false;
  notesFilePickerObserver=[&](OPENFILENAMEW *file) {
    requested=wcscpy_s(file->lpstrFile,file->nMaxFile,output.c_str())==0;
    return FALSE;
  };
  Command(owner,IDC_NOTES_HANDOVER);
  notesFilePickerObserver={};
  Check(requested && ReadPrivateFile(output).bytes==previous && Edit(owner)==editor && SendMessageW(editor,EM_CANUNDO,0,0) &&
      client_notes::SameSnapshot(prior,client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
      "Declining a handover export preserves the previous file, saved notebook and Undo");
  DestroyWindow(owner);
}

static bool Run(unsigned round) {
  const std::pair<const char *,void (*)()> cases[]={
      {"orphan-recovery-refuses-whole-batch-over-capacity",NearFullRecoveryBatch},
      {"orphan-recovery-counts-only-changed-pages",CountsOnlyChanges},
      {"orphan-recovery-unchanged-needs-no-slot",UnchangedInFullNotebook},
      {"orphan-recovery-keeps-archive-and-trash-membership",RecoveryMembership},
      {"orphan-recovery-skips-corrupt-sibling",CorruptSibling},
      {"orphan-recovery-recovers-metadata-only-edit",MetadataOnlyRecovery},
      {"notebook-export-locked-destination-then-retry",LockedExportRetry},
      {"notebook-export-keeps-membership-and-linked-history",ExportMembershipAndHistory},
      {"handover-escapes-text-and-omits-history",ReadableHandoverEscaping},
      {"handover-cancel-keeps-editor-and-file",CancelHandover}};
  const auto &[name,scenario]=cases[round-1];
  std::cout << "Notes new scenario " << round << ": " << name << '\n';
  scenario();
  return true;
}

}
