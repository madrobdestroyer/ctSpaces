// Exercise the production dialog and menu commands with an intercepted
// foreground, Z order, focus and message boundary, never the live desktop.
static bool NotesOptionsCase(unsigned n) {
  using notes_workspace_round_cases::OpenNotebook;
  using notes_workspace_round_cases::Page;
  struct Input {const char *name,*top,*progress,*wrap;bool t,p,w;};
  constexpr Input cases[]={
    {"damaged-boolean-and-lock","1suffix","-1","0suffix",false,false,true},
    {"enable-all","0","0","0",false,false,false},
    {"disable-all","1","1","1",true,true,true},
    {"zero-padded","001","00","0001",true,false,true},
    {"quoted-decimal","\"1\"","\"1\"","\"0\"",true,true,false},
    {"hexadecimal","0x1","0X01","0x0",false,false,true},
    {"stale-comment","1;was on","0","0 ; disabled",false,false,true},
    {"only-progress","0","1","1",false,true,true},
    {"invalid-unsigned","2","-1","-1",false,false,true},
    {"empty-values","","","",false,false,true},
    {"long-prefix","00000000000000000000000000000000001","1junk","0x100",false,false,true}
  };
  const auto &test=cases[n];
  std::cout<<"NOTES_OPTIONS "<<test.name<<std::endl;
  const std::string ini=std::string("[notes_window]\r\ntopmost=")+test.top+
    "\r\nprogress="+test.progress+"\r\n[notes_editor]\r\nword_wrap="+test.wrap+
    "\r\n[sentinel]\r\nvalue=neighbor\r\n";
  Put(g_sConfigPath,ini);
  const auto owner=OpenNotebook(L"Private options",{Page(L"Checklist",L"First note"),Page(L"Sibling",L"Leave alone")});
  auto &state=State(owner);
  const auto before=client_notes::ReadNotebook(state.clientRoot);
  const auto flags=[&](){return std::array<bool,3>{state.topmost,state.showProgress,state.wordWrap};};
  auto expected=std::array<bool,3>{test.t,test.p,test.w};
  bool ok=flags()==expected;
  std::cout<<"OPTIONS_LOADED actual="<<state.topmost<<state.showProgress<<state.wordWrap
           <<" expected="<<test.t<<test.p<<test.w<<std::endl;
  const UINT commands[]={IDC_NOTES_TOPMOST,IDC_NOTES_PROGRESS,IDC_NOTES_WORD_WRAP};
  const wchar_t *keys[]={L"topmost",L"progress",L"word_wrap"};
  const auto read=[](const wchar_t *section,const wchar_t *key) {
    wchar_t text[128]{};
    GetPrivateProfileStringW(section,key,L"missing",text,128,g_sConfigPath.c_str());
    return std::wstring(text);
  };
  const auto contents=[](){
    std::ifstream stream(g_sConfigPath,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(stream),{});
  };
  for(unsigned i=0;i<3;++i) {
    const auto choice=(n+i)%3;
    const auto previous=flags();
    const auto original=contents();
    lastNotice.clear();
    const auto lock=CreateFileW(g_sConfigPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                                OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    Check(lock!=INVALID_HANDLE_VALUE,"Temporarily prevent publication to the private configuration");
    Command(owner,commands[choice]);
    CloseHandle(lock);
    const bool unchanged=previous==flags();
    const bool notified=lastNotice.find(L"could not be saved")!=std::wstring::npos;
    const bool intact=contents()==original;
    std::cout<<"OPTION_BLOCKED "<<choice<<" unchanged="<<unchanged<<" notified="<<notified
             <<" intact="<<intact<<std::endl;
    ok &= unchanged && notified && intact;
    lastNotice.clear();
    Command(owner,commands[choice]);
    expected[choice]=!expected[choice];
    const bool stored=read(choice==2?L"notes_editor":L"notes_window",keys[choice])==(expected[choice]?L"1":L"0");
    std::cout<<"OPTION_RETRY "<<choice<<" stored="<<stored<<" correct="<<(flags()==expected)<<std::endl;
    ok &= stored && flags()==expected && lastNotice.empty();
    Check(read(L"sentinel",L"value")==L"neighbor","The unrelated setting survives both attempts");
  }
  const auto client=state.clientRoot;
  Check(client_notes::SameSnapshot(before.notebook_snapshot,client_notes::ReadNotebook(client).notebook_snapshot),
        "Options and failed saves do not alter the notebook");
  DestroyWindow(owner);
  const auto reopened=Open(L"Private options");
  auto &again=State(reopened);
  const bool reloaded=expected==std::array<bool,3>{again.topmost,again.showProgress,again.wordWrap};
  Check(NotesWindowText(Edit(reopened))==L"First note" && again.pages.size()==2,
        "Reopening uses the same independent private notes");
  DestroyWindow(reopened);
  std::cout<<"OPTIONS_REOPEN restored="<<reloaded<<" all="<<ok<<std::endl;
  return ok && reloaded;
}
