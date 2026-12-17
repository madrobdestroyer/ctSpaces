// Backup, restore a selection, edit a restored notebook and make a second
// backup from that state. Restore full, then edited. All data is synthetic.
static void RestoreChain(const fs::path &root,unsigned n) {
  struct Row {const char *label; const wchar_t *name,*path; size_t size;};
  const Row rows[]={
    {"pilot",L"Plant",L"Chrome",32},
    {"empty-state",L"Office 001",L"Edge",0},
    {"one-byte",L"Team + Unit",L"Firefox",1},
    {"page-minus",L"Team [North]",L"Brave",4095},
    {"page",L"L\u2019Agence",L"Chrome",4096},
    {"page-plus",L"Cafe\u0301",L"Edge",4097},
    {"block-minus",L"Site \U0001f6f0",L"Firefox",65535},
    {"block",L"West=East",L"Chrome",65536},
    {"block-plus",L"\u6771\u4eac",L"Brave",65537},
    {"binary-end",L"A;B;C",L"Edge",73727},
    {"long-prefix",L"0123456789 (legacy)",L"Firefox",131073}
  };
  const auto &row=rows[n];
  std::cout<<"RESTORE_CHAIN "<<row.label<<" bytes="<<row.size<<std::endl;
  namespace cn=client_notes;
  const auto live=root/L"app/Sites",full=root/L"one/full.7z",subset=root/L"two/pair.7z",edited=root/L"three/edited.7z";
  for(auto f:{full,subset,edited})fs::create_directories(f.parent_path());
  const std::wstring prefix=row.name;
  const std::array<std::wstring,3> names={prefix,prefix+L" 2",prefix+L" 20"};
  const auto first=n%3,second=(n+1+n%2)%3,other=3-first-second;
  const auto file=fs::path(L"Browsers")/row.path/L"Profile/Default/Settings.bin";
  std::array<std::string,3> notebooks,payload;
  for(unsigned i=0;i<3;++i) {
    const auto owner=live/names[i];
    payload[i].resize(row.size+i);
    for(size_t j=0;j<payload[i].size();++j)payload[i][j]=static_cast<char>((j*17+i*103+n)&255);
    Put(owner/file,payload[i]);
    const auto url=L"https://host.test/help?owner="+std::to_wstring(i);
    const auto rendered=notes_markdown::Render(notes_markdown::Parse(L"[See **help**]("+url+L")[next]("+url+L")").document);
    Require(rendered.ok && rendered.plain==L"See helpnext" && rendered.links.size()==2,
            "Preserve two distinct clickable captions before writing client data");
    cn::NotePage page{L"Work",true,rendered.rtf,{}};
    page.id=73;page.active=true;page.pinned=i==first;page.tags={names[i]};
    page.linkRangesKnown=true;page.links={{L"See help",url},{L"next",url}};
    page.linkRanges={{0,8,0},{8,12,1}};
    Require(cn::WriteNotebook(owner,{page},cn::ReadNotebook(owner)),"Store the original shared-ID notebook");
    notebooks[i]=Read(owner/cn::kNotebookFileName);
  }
  const auto matches=[&](const fs::path &dir,unsigned i,const std::string &body) {
    return Read(dir/names[i]/file)==payload[i] && Read(dir/names[i]/cn::kNotebookFileName)==body;
  };
  const auto original=cn::ReadNotebook(live/names[first]);
  RoundBackup(live,full,std::nullopt);
  RoundBackup(live,subset,std::vector<std::wstring>{names[second],names[first]});
  const auto restore=[&](const fs::path &archive,const wchar_t *stage,const wchar_t *recovery,unsigned count) {
    const auto incoming=RoundStage(archive,root/stage,count);
    bool moved=false;
    Require(CtBackup::CommitStagedRestore(incoming,live,root/recovery,nullptr,nullptr,&moved).ok() && moved &&
            Entries(live)==count,"Commit a validated generation, retaining its predecessor");
  };
  restore(subset,L"s1",L"app/r1",2);
  Require(matches(live,first,notebooks[first]) && matches(live,second,notebooks[second]) &&
          !fs::exists(live/names[other]),"The first restore contains only the reversed two-client selection");
  const auto opened=cn::ReadNotebook(live/names[first]);
  Require(opened.status==cn::ReadStatus::Ok && opened.pages.size()==1 &&
          opened.pages.at(0).linkRanges.size()==2 && opened.pages.at(0).links.size()==2,
          "Reopen both adjacent mappings after the first restore");
  auto changed=opened.pages;
  changed[0].name=L"After restore";changed[0].ticket=std::to_wstring(500+n);
  changed[0].links[1].second+=L"&updated=yes";
  cn::RememberRevision(changed[0],opened.pages.front().rtf,true,&opened.pages.front().links,&opened.pages.front().linkRanges,true);
  Require(cn::WriteNotebook(live/names[first],changed,opened),"Commit a link-only history step in the restored client");
  const auto newer=cn::ReadNotebook(live/names[first]);
  const auto modified=Read(live/names[first]/cn::kNotebookFileName);
  Require(newer.status==cn::ReadStatus::Ok && modified!=notebooks[first] &&
          !cn::WriteNotebook(live/names[first],original.pages,original),"Reject a stale writer from before the edit");
  RoundBackup(live,edited,std::nullopt);
  restore(full,L"s2",L"app/r2",3);
  Require(!cn::WriteNotebook(live/names[first],changed,newer),"The edited reader cannot write into an older restored version");
  for(unsigned i=0;i<3;++i)
    Require(matches(live,i,notebooks[i]) && matches(root/L"app/r1",i,notebooks[i]),"Restore every original client and retain the first recovery copy");
  restore(edited,L"s3",L"app/r3",2);
  const auto last=cn::ReadNotebook(live/names[first]);
  Require(last.status==cn::ReadStatus::Ok && last.pages.size()==1 && last.pages[0].links==changed[0].links &&
          last.pages[0].history.size()==1 && last.pages[0].history[0].links==opened.pages[0].links &&
          last.pages[0].history[0].linkRanges==opened.pages[0].linkRanges,
          "The final restored notebook keeps both the new link and its original revision");
  for(const auto &dir:{live,root/L"app/r2"})
    Require(matches(dir,first,modified) && matches(dir,second,notebooks[second]) && !fs::exists(dir/names[other]),
            "The final selection and second recovery match with the right client ownership");
  for(unsigned i=0;i<3;++i)
    Require(matches(root/L"app/r3",i,notebooks[i]),"The last displaced full collection remains intact");
  for(const auto &archive:{full,subset,edited})
    Require(_7zTest7z(archive.c_str(),nullptr,nullptr)==S_OK,"The original backup still passes a native read test");
  std::cout<<"CHAIN_OK first="<<first<<" second="<<second<<" omitted="<<other<<" stages=3 history=1"<<std::endl;
}
