// Import a run of same-destination links, retarget one occurrence, save
// through Undo and Redo, switch pages, and reopen a new native editor.
static bool CaptionEditCycle(unsigned n) {
  using namespace notes_workspace_round_cases;
  struct Row {const char *id;const wchar_t *text,*address;};
  const Row rows[]={
    {"pilot",L"link",L"https://a.test"},
    {"short-http",L"Site",L"http://q"},
    {"unicode-name",L"\u8cc7\u6599",L"https://\u6771.test/"},
    {"ipv6-query",L"One",L"http://[::1]?view=2:40"},
    {"combining",L"Re\u0301sume\u0301",L"https://help.test/r%C3%A9sum%C3%A9"},
    {"non-latin",L"\u041f\u043b\u0430\u043d",L"http://host:0080/docs"},
    {"bracketed",L"Task 7",L"https://[2001:db8::7]/a(b)"},
    {"emoji",L"Desk \U0001f4bb",L"https://host.test/desk#floor:2"},
    {"high-port",L"O'Neil",L"https://help.test:65535"},
    {"ampersand",L"R & D",L"https://help.test/?a=1&b=2"},
    {"punctuation",L"Issue #12",L"http://d/r?state=x%20y"}
  };
  const auto &r=rows[n];
  const std::wstring label=r.text,url=r.address,other=L"https://second.test/"+std::to_wstring(n);
  const std::wstring lead=L"Read "+label;
  const auto repeats=n+3,selected=1+n%(repeats-1);
  const std::wstring name=L"Caption cycle";
  std::cout<<"CAPTION_CYCLE "<<r.id<<" copies="<<repeats<<" selected="<<selected<<std::endl;
  auto owner=OpenNotebook(name.c_str(),{Page(L"Keep",L"Do not edit")});
  auto &state=State(owner);
  const auto existing=state.pages.front().rtf;
  std::wstring syntax=L"[Read **"+label+L"**]("+url+L")";
  for(unsigned i=0;i<repeats;++i)syntax+=L"["+label+L"]("+url+L")";
  std::string bytes;
  Check(client_notes::EncodeUtf8(syntax,bytes),"Prepare Unicode captions in a private Markdown file");
  const auto file=g_sDataDir/L"sequence.md";Put(file,bytes);
  answers.push_back(IDOK);
  Check(NotesImportMarkdownFile(owner,state,file) && HasActiveNote(state),"Import the repeated same-address captions into a second note");
  const auto verify=[&](const client_notes::NotePage &p,bool edited) {
    if(!p.linkRangesKnown || p.linkRanges.size()!=repeats+1)return false;
    for(unsigned i=0;i<=repeats;++i) {
      const auto &range=p.linkRanges[i];const auto &text=i?label:lead;
      const auto pos=i?lead.size()+(i-1)*label.size():0;
      if(range.first!=pos || range.last!=pos+text.size() || range.target>=p.links.size() ||
         p.links[range.target].first!=text || p.links[range.target].second!=(edited&&i==selected?other:url))return false;
    }
    return true;
  };
  Check(verify(state.pages[state.activePage],false),"Import preserves every original position and destination");
  const auto range=state.pages[state.activePage].linkRanges.at(selected);
  Select(Edit(owner),range.first,range.last);inputs.push_back({label,other});
  Command(owner,IDC_NOTES_LINK);
  const auto persist=[&](bool changed) {
    Save(owner);
    const auto result=client_notes::ReadNotebook(state.clientRoot);
    const auto it=std::find_if(result.pages.begin(),result.pages.end(),[](const auto &p){return p.name==L"sequence";});
    return result.status==client_notes::ReadStatus::Ok && result.pages.size()==2 &&
        it!=result.pages.end() && verify(*it,changed) && verify(state.pages[state.activePage],changed) &&
        std::any_of(result.pages.begin(),result.pages.end(),[&](const auto &p){return p.name==L"Keep" && p.rtf==existing;});
  };
  Check(persist(true),"Changing one address leaves the sibling and all adjacent links intact");
  Command(owner,IDC_NOTES_UNDO);Check(persist(false),"Save immediately after one Undo of that link edit");
  Command(owner,IDC_NOTES_REDO);Check(persist(true),"Redo restores just the new address and can be saved");
  Check(NotesOpenSavedPage(owner,state,0) && NotesWindowText(Edit(owner))==L"Do not edit",
        "The original client page reopens without consuming the edited caption");
  CloseClientNotesDialog(owner,state);
  owner=Open(name);
  auto &fresh=State(owner);
  const auto it=std::find_if(fresh.pages.begin(),fresh.pages.end(),[](const auto &p){return p.name==L"sequence";});
  Check(it!=fresh.pages.end() && NotesOpenSavedPage(owner,fresh,static_cast<int>(it-fresh.pages.begin())) &&
        CaptureNotesPage(owner,fresh,false) && verify(fresh.pages[fresh.activePage],true),
        "A completely new native editor restores each caption independently");
  DestroyWindow(owner);
  std::cout<<"CAPTION_CYCLE_OK note=1 sibling=1 undo=1 redo=1 reopen=1"<<std::endl;
  return true;
}
