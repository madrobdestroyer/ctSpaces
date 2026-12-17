// Only called through the explicit background entry. Each case starts a private
// notebook and exercises actual dialog commands and native RichEdit selection.
namespace notes_editor_edges {
using notes_workspace_round_cases::OpenNotebook;
using notes_workspace_round_cases::Page;

static bool FindCase(unsigned round) {
  struct SearchCase {
    const char *name;
    const wchar_t *text;
    const wchar_t *query;
    LONG start, end;
    UINT action;
    LONG expected;
    const wchar_t *replacement = nullptr;
    const wchar_t *edited = nullptr;
    bool wrap = true;
    bool wholeWord = false;
  };
  const SearchCase cases[] = {
      {"next-inside-only-match", L"An echo here", L"echo", 5,5, IDC_NOTES_FIND_NEXT,3},
      {"previous-inside-only-match", L"An echo here", L"echo", 5,5, IDC_NOTES_FIND_PREV,3},
      {"replace-inside-only-match", L"An echo here", L"echo", 4,4, IDC_NOTES_REPLACE_NEXT,3,L"answer",L"An answer here"},
      {"wrap-partial-selection-across-word", L"OK Echo.", L"echo", 2,6, IDC_NOTES_FIND_NEXT,3,nullptr,nullptr,true,true},
      {"inside-with-wrap-disabled", L"left right", L"right", 7,7, IDC_NOTES_FIND_NEXT,-1,nullptr,nullptr,false},
      {"prefer-later-complete-match", L"same same", L"same", 1,1, IDC_NOTES_FIND_NEXT,5},
      {"prefer-earlier-complete-match", L"same same", L"same", 7,7, IDC_NOTES_FIND_PREV,0},
      {"replace-wrapped-case-after-identical", L"Alpha alpha", L"alpha", 2,2, IDC_NOTES_REPLACE_NEXT,0,L"alpha",L"alpha alpha"},
      {"remove-wrapped-match-after-emoji", L"\U0001F642 ready.", L"ready", 6,6, IDC_NOTES_REPLACE_NEXT,3,L"",L"\U0001F642 ."},
      {"whole-word-replacement-skips-fragments", L"later late latest", L"late", 5,5, IDC_NOTES_REPLACE_NEXT,6,L"soon",L"later soon latest",true,true}
  };
  const auto &item=cases[round-1];
  std::cout<<"NOTES_FIND_EDGE "<<item.name<<std::endl;
  const auto owner=OpenNotebook(L"Find boundary",{Page(L"Entry",item.text),Page(L"Sibling",L"Untouched")});
  const auto edit=Edit(owner);
  auto &state=State(owner);
  const auto before=client_notes::ReadNotebook(state.clientRoot);
  Select(edit,item.start,item.end);
  Command(owner,IDC_NOTES_FIND_TOGGLE);
  SetDlgItemTextW(owner,IDC_NOTES_FIND,item.query);
  if (item.wholeWord!=state.findWholeWord) Command(owner,IDC_NOTES_FIND_WHOLE_WORD);
  if (item.wrap!=state.findWrap) Command(owner,IDC_NOTES_FIND_WRAP);
  SendMessageW(owner,WM_TIMER,kNotesFindTimer,0);
  Check(NotesWindowText(GetDlgItem(owner,IDC_NOTES_FIND_INFO)).find(L"match")!=std::wstring::npos,
        "The native search reports a match before navigation");
  if (item.replacement) {
    Command(owner,IDC_NOTES_REPLACE);
    SetDlgItemTextW(owner,IDC_NOTES_REPLACE_TEXT,item.replacement);
  }
  Command(owner,item.action);
  CHARRANGE current{}; NotesSelection(edit,current);
  std::cout<<"FIND_RANGE first="<<current.cpMin<<" last="<<current.cpMax
           <<" expected="<<item.expected<<" changed="<<(NotesWindowText(edit)!=item.text)<<std::endl;
  if (item.replacement) {
    Check(NotesWindowText(edit)==item.edited && state.findNotice.find(L"Replaced 1 match")!=std::wstring::npos,
          "Replace next makes one exact change, respecting wrap, case and word boundaries");
    if (item.start>item.expected)
      Check(state.findNotice.find(L"wrapped")!=std::wstring::npos,"A wrapped replacement is reported");
    Save(owner);
    const auto saved=client_notes::ReadNotebook(state.clientRoot);
    Check(saved.pages.size()==2 && NotesPlain(saved.pages[0])==item.edited &&
          NotesPlain(saved.pages[1])==L"Untouched","Only the active note receives the replacement");
    Command(owner,IDC_NOTES_UNDO);
    Check(NotesWindowText(edit)==item.text,"One Undo restores the exact original");
  } else {
    if (item.expected<0) {
      Check(current.cpMin==item.start && current.cpMax==item.end &&
            state.findNotice.find(L"Reached the end")!=std::wstring::npos,"A disabled wrap leaves selection in place");
    } else {
      Check(current.cpMin==item.expected && current.cpMax==item.expected+static_cast<LONG>(wcslen(item.query)),
            "The reported match can be selected from the current caret or partial selection");
      const bool wrapped=item.action==IDC_NOTES_FIND_NEXT ? current.cpMin<item.end : current.cpMax>item.start;
      Check((state.findNotice.find(L"Wrapped")!=std::wstring::npos)==wrapped,"Wrap feedback matches native navigation");
    }
    Check(NotesWindowText(edit)==item.text && client_notes::SameSnapshot(before.notebook_snapshot,
          client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),"Navigation preserves the text and committed file");
  }
  DestroyWindow(owner);
  return true;
}

// Simulate a single failed stream in the private reusable-entry dialog, after
// the user selected another row. Never inject into the live Notes editor.
static LRESULT CALLBACK RefuseStream(HWND window, UINT message, WPARAM w, LPARAM l,
                                     UINT_PTR id, DWORD_PTR value) {
  if (message==EM_STREAMIN) {
    RemoveWindowSubclass(window,RefuseStream,id);
    *reinterpret_cast<bool *>(value)=true;
    reinterpret_cast<EDITSTREAM *>(l)->dwError=ERROR_READ_FAULT;
    return 0;
  }
  return DefSubclassProc(window,message,w,l);
}

static bool ReusableCase(unsigned round) {
  static constexpr const char *names[]={
    "template-failed-load-cannot-delete-prior","snippet-failed-load-cannot-delete-prior",
    "template-failed-load-queued-use","snippet-failed-load-queued-save",
    "template-retry-after-stream-refusal","snippet-retry-after-stream-refusal",
    "template-name-cancel-keeps-draft","snippet-discard-restores-stored-entry",
    "template-conflict-keeps-selected-row","snippet-delete-after-retry-targets-selected-entry"
  };
  std::cout<<"NOTES_REUSE_EDGE "<<names[round-1]<<std::endl;
  const auto owner=OpenNotebook(L"Private reusable editor",{Page(L"Owner",L"Keep this client note")});
  auto &state=State(owner);
  const auto before=client_notes::ReadNotebook(state.clientRoot);
  NotesTemplates library{owner,&state};
  library.snippets=round%2==0;
  Check(NotesLoadTemplates(library),"Read the private reusable library");
  auto rows=std::vector{Page(L"Keep me",L"Original row"),Page(L"Second",L"Selected row")};
  rows[0].id=1;rows[1].id=2;
  Check(NotesSaveTemplates(owner,library,rows),"Save both distinct reusable entries");
  const auto original=client_notes::ReadNotebook(library.root).notebook_snapshot;
  const auto dialog=CreateDialogParamW(g_hInst,MAKEINTRESOURCEW(IDD_NOTES_TEMPLATE_EDITOR),
      owner,NotesTemplateEditorProc,reinterpret_cast<LPARAM>(&library));
  const auto edit=GetDlgItem(dialog,IDC_NOTES_PREVIEW);
  const auto list=GetDlgItem(dialog,IDC_NOTES_RESULTS);
  Check(dialog && library.editorValid && library.draft.id==1 && NotesWindowText(edit)==L"Original row",
        "The first reusable entry is initially loaded");
  const auto selectSecond=[&]{
    SendMessageW(list,LB_SETCURSEL,1,0);
    SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(IDC_NOTES_RESULTS,LBN_SELCHANGE),reinterpret_cast<LPARAM>(list));
  };
  if (round<=6 || round==10) {
    bool refused=false;
    Check(SetWindowSubclass(edit,RefuseStream,0x7a01,reinterpret_cast<DWORD_PTR>(&refused))!=FALSE,
          "Observe the next private stream");
    selectSecond();
    Check(refused && !library.editorValid && lastNotice.find(L"could not be loaded")!=std::wstring::npos,
          "The second stream failed and the editor explained the failure");
    if (round<=2) {
      const bool enabled=IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_DELETE))!=FALSE;
      Command(dialog,IDC_NOTES_DELETE);
      const auto after=client_notes::ReadNotebook(library.root);
      std::cout<<"FAILED_STREAM_DELETE enabled="<<enabled<<" survivors="<<after.pages.size()
               <<" first="<<(after.pages.empty()?0:after.pages.front().id)<<std::endl;
      Check(!enabled && client_notes::SameSnapshot(original,after.notebook_snapshot),
            "A failed switch cannot delete the previous saved entry, even with a queued command");
    } else if (round==3 || round==4) {
      Command(dialog,round==3?IDC_NOTES_TEMPLATE_USE:IDC_NOTES_RESTORE);
      Check(!IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_RESTORE)) &&
            !IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_TEMPLATE_USE)) && state.pages.size()==1,
            "A failed load cannot save or insert a partial reusable entry");
    } else {
      selectSecond();
      Check(library.editorValid && library.draft.id==2 && NotesWindowText(edit)==L"Selected row" &&
            IsWindowEnabled(GetDlgItem(dialog,IDC_NOTES_DELETE)),"A successful retry binds the second row and its actions");
      if (round==10) {
        Command(dialog,IDC_NOTES_DELETE);
        const auto saved=client_notes::ReadNotebook(library.root);
        Check(saved.pages.size()==1 && saved.pages[0].id==1 && NotesPlain(saved.pages[0])==L"Original row",
              "Delete after an explicit retry targets only the reloaded entry");
      }
    }
  } else {
    SetDlgItemTextW(dialog,IDC_NOTES_TEMPLATE_NAME,L"Pending name");
    Check(library.dirty,"Changing the name creates an unsaved draft");
    if (round==9) {
      auto other=library;
      auto updated=rows; updated[1].name=L"Changed elsewhere";
      Check(NotesSaveTemplates(owner,other,updated),"The independent editor commits first");
    }
    answers.push_back(round==7 ? IDCANCEL : round==8 ? IDNO : IDYES);
    selectSecond();
    if (round==8) {
      Check(library.draft.id==2 && !library.dirty && NotesWindowText(edit)==L"Selected row",
            "Discard switches rows without saving the pending name");
    } else {
      Check(library.draft.id==1 && library.dirty && SendMessageW(list,LB_GETCURSEL,0,0)==0 &&
            NotesWindowText(GetDlgItem(dialog,IDC_NOTES_TEMPLATE_NAME))==L"Pending name",
            "Canceled or conflicting save leaves the draft on its original row");
      if (round==9) {
        const auto saved=client_notes::ReadNotebook(library.root);
        Check(saved.pages.size()==2 && saved.pages[1].name==L"Changed elsewhere",
              "A competing edit remains on disk after a refused switch");
      }
    }
  }
  if (round!=9 && round!=10)
    Check(client_notes::SameSnapshot(original,client_notes::ReadNotebook(library.root).notebook_snapshot),
          "Browsing and refusals preserve both saved reusable entries");
  Check(NotesWindowText(Edit(owner))==L"Keep this client note" && client_notes::SameSnapshot(
        before.notebook_snapshot,client_notes::ReadNotebook(state.clientRoot).notebook_snapshot),
        "The editor keeps the client's note separate from its shared library");
  DestroyWindow(dialog); DestroyWindow(owner);
  return true;
}
}
