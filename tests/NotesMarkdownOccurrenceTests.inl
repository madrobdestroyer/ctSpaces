// Two adjacent, equally styled links may share both label and target. A
// different link may contain several RichEdit formatting runs of its own.
static void NativeLinkOccurrences(const fs::path &artifacts) {
  ++groups;
  const std::wstring name=L"Markdown captions";
  Fixture(name);
  HWND owner=Open(name);
  auto &state=State(owner);
  const auto source=artifacts/L"occurrences.md";
  Put(source,"[My **page** now](https://example.test/a)[Alpha](https://example.test/a)"
             "[Alpha](https://example.test/a) [read](https://example.test/b)");
  answers.push_back(IDOK);
  const bool added=NotesImportMarkdownFile(owner,state,source);
  const auto valid=[](const client_notes::NotePage &p) {
    std::cout<<"CAPTION_PAGE ranges="<<p.linkRanges.size()<<" targets="<<p.links.size()<<" known="<<p.linkRangesKnown;
    for(const auto &r:p.linkRanges)std::cout<<" ["<<r.first<<","<<r.last<<")@"<<r.target;
    std::cout<<std::endl;
    if(!p.linkRangesKnown || p.linkRanges.size()!=4)return false;
    const std::wstring labels[]={L"My page now",L"Alpha",L"Alpha",L"read"};
    const unsigned starts[]={0,11,16,22};
    for(unsigned i=0;i<4;++i) {
      const auto &part=p.linkRanges[i];
      if(part.first!=starts[i] || part.last!=starts[i]+labels[i].size() || part.target>=p.links.size())return false;
      const auto &link=p.links[part.target];
      if(link.first!=labels[i] || link.second!=(i==3?L"https://example.test/b":L"https://example.test/a"))return false;
    }
    return true;
  };
  const bool imported=added && HasActiveNote(state) && valid(state.pages[state.activePage]);
  const auto reopened=client_notes::ReadNotebook(g_sDataDir/L"Sites"/name);
  const bool stored=added && reopened.status==client_notes::ReadStatus::Ok &&
      std::any_of(reopened.pages.begin(),reopened.pages.end(),[&](const auto &p){return p.name==L"occurrences" && valid(p);});
  notes_markdown::Document snapshot;
  std::wstring reason,text;
  const bool exported=added && HasActiveNote(state) &&
      NotesMarkdownSnapshot(Edit(owner),state.pages[state.activePage],snapshot,reason) &&
      notes_markdown::Write(snapshot,text,reason);
  std::cout<<"CAPTION_EXPORT "<<std::string(text.begin(),text.end())<<std::endl;
  const auto parsed=notes_markdown::Parse(text);
  client_notes::NotePage page;
  const bool roundtrip=exported && parsed.ok && text.find(L"**page**")!=std::wstring::npos &&
      NotesMarkdownPage(notes_markdown::Render(parsed.document),L"Check",page,reason) && valid(page);
  const bool intact=client_notes::ReadNotebook(g_sDataDir/L"Sites"/name).notebook_snapshot.bytes==reopened.notebook_snapshot.bytes;
  std::cout<<"NATIVE_CAPTIONS added="<<added<<" imported="<<imported<<" stored="<<stored
           <<" exported="<<exported<<" roundtrip="<<roundtrip<<" intact="<<intact<<std::endl;
  Check(added && imported,"Import maintains four distinct caption ranges in the real editor");
  Check(stored,"Notebook reload retains the four original occurrence boundaries");
  Check(exported && roundtrip,"Native Markdown export preserves mixed styles and adjacent caption boundaries");
  Check(intact,"Caption export does not change saved notebook bytes");
  Select(Edit(owner),12,14);
  inputs.push_back({L"LP",L"https://example.test/a"});
  Command(owner,IDC_NOTES_LINK);
  const auto &changed=state.pages[state.activePage];
  Check(NotesWindowText(Edit(owner))==L"My page nowALPhaAlpha read" && changed.linkRanges.size()==4 &&
        changed.linkRanges[1].first==11 && changed.linkRanges[1].last==16 &&
        changed.links[changed.linkRanges[1].target].first==L"ALPha",
        "Editing the middle caption preserves the adjoining links and that caption's two sides");
  Command(owner,IDC_NOTES_UNDO);
  Check(CaptureNotesPage(owner,state,false) && valid(state.pages[state.activePage]),
        "A single Undo restores the repeated captions with independent mappings");
  Save(owner);
  CloseClientNotesDialog(owner,state);
  owner=Open(name);
  auto &fresh=State(owner);
  const auto &pages=fresh.pages;
  auto found=std::find_if(pages.begin(),pages.end(),[](const auto &p){return p.name==L"occurrences";});
  Check(found!=pages.end() && NotesOpenSavedPage(owner,fresh,static_cast<int>(found-pages.begin())) &&
        CaptureNotesPage(owner,fresh,false) && valid(fresh.pages[fresh.activePage]),
        "A new RichEdit window reloads all four click ranges after save and Undo");
  // Use a stored link that older releases allowed, including a port typo.
  // It must remain repairable, but is never offered as a valid new action.
  const std::wstring oldUrl=L"https://help.test:8O/home";
  client_notes::NotePage legacy{L"Legacy ticket",true,NotesPlainRtf(L"Legacy ticket"),{}};
  legacy.links={{L"Legacy",oldUrl}};legacy.linkRanges={{0,6,0}};legacy.linkRangesKnown=true;
  Check(NotesAddPage(owner,fresh,legacy) && !ValidNotesUrl(oldUrl) &&
        NotesNativeLinkAddress(Edit(owner),fresh,{0,6})==oldUrl,
        "An existing malformed destination opens as editable metadata without being accepted for launch");
  const auto legacyBefore=client_notes::ReadNotebook(fresh.clientRoot);
  Check(legacyBefore.status==client_notes::ReadStatus::Ok && std::any_of(legacyBefore.pages.begin(),legacyBefore.pages.end(),
             [&](const auto &p){return p.name==legacy.name && p.links==legacy.links && p.linkRanges==legacy.linkRanges;}),
        "Preserve the original address on disk for correction");
  Select(Edit(owner),0,6);
  inputs.push_back({L"Legacy",L"http://w"});
  Command(owner,IDC_NOTES_LINK);
  Check(NotesNativeLinkAddress(Edit(owner),fresh,{0,6})==L"http://w" && ValidNotesUrl(L"http://w"),
        "Correct the destination to a single-letter HTTP intranet host");
  Command(owner,IDC_NOTES_UNDO);
  Check(CaptureNotesPage(owner,fresh,false) && fresh.pages[fresh.activePage].links==legacy.links &&
        fresh.pages[fresh.activePage].linkRanges==legacy.linkRanges,
        "Undo after correction restores the stored label and URL without making it launchable");
  Save(owner);
  DestroyWindow(owner);
  NotesBackgroundAudit("Markdown mixed-style and adjacent caption ranges");
}
