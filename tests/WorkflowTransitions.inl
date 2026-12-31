// Cross-check after restart, rejection or transfer with one original input
// set per numbered round. The pilot is kept separate from the ten scenarios.
struct Transition {
  const char *id;
  const wchar_t *client,*caption,*url,*badUrl;
  const char *badValue,*line;
};
static constexpr Transition transitions[]={
  {"pilot",L"South",L"Open",L"https://w/pilot",L"https://:4040/","null","\r\n"},
  {"one-letter",L"Q",L"Service",L"http://q",L"http://:81","1","\n"},
  {"query-colon",L"Branch #23",L"Staff",L"https://a?next=http://b:8080",L"https://[]:80/","[true]","\r\n"},
  {"v6-port",L"Office (2)",L"Tom's",L"https://[2001:db8:1::5]:65535",L"https://[2001:db8::5]:65536","\"false\"","\r"},
  {"v6-query",L"Team + Q",L"A+B",L"http://[::1]?a=b:8",L"https://[1::2::3]/","falsee","\n"},
  {"brackets",L"Clients [Q]",L"\u9023\u7d61",L"https://[::ffff:192.0.2.10]/a",L"https://[::ffff:192.0.2.275]/","{}","\r\n"},
  {"abbreviation",L"'X'",L"E\u0301quipe",L"HTTP://Q:0080/help",L"HTTP://Q:8O/help","-17","\r"},
  {"fragment",L"D\u00e9p\u00f4t",L"Read #5",L"https://a#meeting:15:30",L"https://a:9000:80/","0.5","\n"},
  {"full-v6",L"\U0001f684 Line",L"Page \U0001f4cb",L"https://[0:0:0:0:0:0:0:1]:80/",L"https://[0:0:0:0:0:0:0:1:2]/","true false","\r\n"},
  {"cjk-path",L"\u6975\u5317",L"R\u00e9sum\u00e9",L"https://\u5317.test/\u4f1a\u793e",L"https://\u5317.test]:80/","\"\"","\r"},
  {"punctuation",L"X=1 & Y=2",L"West: #1",L"https://help.test:0079/plan(v2)?n=1&x=y#notes",L"https://help.test:-7/","[1,2]","\n"}
};
static void ThreeBrowserSettings(const fs::path &root,const Transition &row,unsigned n) {
  using B=bp::TabLayoutBrowser;
  using R=bp::FileUpdateResult;
  const B brands[]={B::Edge,B::Chrome,B::Brave};
  const auto dir=root/row.client/L"Default",file=dir/L"Preferences";
  fs::create_directories(dir);
  Check(bp::UpdateTabLayoutPreferencesFile(file,brands[n%3],true)==R::missing && !fs::exists(file),
        "A missing browser profile remains absent");
  const auto json=[](const std::string &edge,const std::string &chrome,const std::string &brave) {
    return std::string(R"({"edge":{"vertical_tabs":{"opened":)")+edge+R"(}},"vertical_tabs":{"en\u0061bled":)"+chrome+
           R"(},"brave":{"tabs":{"vertical_tabs_enabled":)"+brave+R"(}},"other":[{"opened":false}]})";
  };
  std::string values[]={"false","true","false"};
  const auto materialize=[&](){return json(values[0],values[1],values[2]);};
  const auto original=materialize();
  WriteBytes(file,original);
  for(unsigned turn=0;turn<6;++turn) {
    const unsigned i=(n+turn*(n%2?2:1))%3;
    const bool on=values[i]=="false";values[i]=on?"true":"false";
    Check(bp::UpdateTabLayoutPreferencesFile(file,brands[i],on)==R::updated && ReadBytes(file)==materialize(),
          "Flip one native brand without modifying the other two or the escaped key");
  }
  Check(ReadBytes(file)==original,"The six brand transitions restore the exact input bytes");
  values[n%3]=row.badValue;
  const auto broken=materialize();WriteBytes(file,broken);
  const auto result=bp::UpdateTabLayoutPreferencesFile(file,brands[n%3],true);
  Check((result==R::unsafe_target || result==R::invalid_json) && ReadBytes(file)==broken,
        "A wrong-type or incomplete boolean cannot be mistaken for a setting");
}
static void StartupAndUserEdits(const fs::path &root,const Transition &row,unsigned n) {
  const auto profile=root/row.client,path=profile/L"user.js";
  fs::create_directories(profile);
  const std::string eol=row.line;
  const std::string bom=n%2?"\xef\xbb\xbf":"";
  const std::string base=bom+"user_pref(\"vendor.tag\", \""+std::string(row.id)+"\");"+eol+
      "// remember user_pref(\"browser.startup.page\", 83);"+(n%3==0?eol:"");
  WriteBytes(path,base);
  const bool vertical=n%2!=0;
  Check(fx::UpdateTabLayoutPreferenceFile(profile,vertical),"Set layout before the first startup value");
  const auto before=ReadBytes(path);
  Check(before.starts_with(base) && before.size()>base.size(),"Append only the owned layout block");
  const auto suffix=std::string("user_pref(\"vendor.extra\", ")+std::to_string(n)+");"+eol;
  WriteBytes(path,before+suffix);
  Check(fx::UpdateStartupPreferenceFile(profile,true) && fx::UpdateTabLayoutPreferenceFile(profile,!vertical) &&
        fx::UpdateTabLayoutPreferenceFile(profile,std::nullopt),"Respect an ordinary user edit made after the layout block");
  const auto current=ReadBytes(path);
  Check(current.starts_with(base) && current.find(suffix)!=current.npos &&
        current.find("user_pref(\"browser.startup.page\", 3);")!=current.npos &&
        current.find("ctSpaces")==current.npos,"Removing the block preserves the user edit and new startup row");
  Check(fx::UpdateStartupPreferenceFile(profile,false) && fx::UpdateStartupPreferenceFile(profile,true) &&
        ReadBytes(path)==current,"Cycle startup values without rebuilding the user file");
  const auto bad=current+"user_pref(\"browser.startup.page\", \"unfinished"+std::to_string(n);
  WriteBytes(path,bad);
  Check(!fx::UpdateStartupPreferenceFile(profile,false) && ReadBytes(path)==bad,
        "A later broken entry prevents an earlier valid replacement from leaking through");
}
static void TwoWindowTitles(const Transition &row,unsigned n) {
  const std::wstring name=row.client,other=name+L" 2",page=row.caption;
  const std::wstring left=name+L" - "+page+L" - "+name,right=other+L" - "+page;
  const std::wstring alias=n%2?L"ctSpaces":L"Support";
  browser_title::AppliedTitleState first,second;
  const std::wstring suffixes[]={L" - Microsoft Edge",L" - Microsoft\u200BEdge",L" - Microsoft \u200BEdge",L" - Microsoft\u200B Edge"};
  const std::wstring others[]={L" - Google Chrome",L" - Brave",L" \u2014 Mozilla Firefox",L" - Brave Browser",L" - Mozilla Firefox"};
  const auto brand=suffixes[n%4],browser=others[n%5];
  Check(first.Resolve(left+L" - Profile "+std::to_wstring(100+n)+brand,name,alias,true)==left &&
        second.Resolve(right+browser,other,alias,false)==right,"Decode two different simultaneous window titles");
  for(unsigned i=0;i<3;++i) {
    const auto a=browser_title::Format(left,name,alias,(i+n)%2!=0);
    const auto b=browser_title::Format(right,other,alias,(i+n)%2==0);
    second.RememberApplied(right,b,other,alias,false);first.RememberApplied(left,a,name,alias,true);
    Check(first.Resolve(a,name,alias,true)==left && second.Resolve(b,other,alias,false)==right,
          "Changing title order in sibling sessions preserves both original pages");
  }
  const auto next=left+L" - Profile "+std::to_wstring(n)+L"b";
  Check(first.Resolve(next+brand,name,alias,true)==next && !second.Resolve(next+brand,other,alias,false),
        "An Edge-specific suffix never claims the other window");
  Check(second.Resolve(right+browser+browser,other,alias,false)==right+browser,
        "A page may itself end with the native product name");
}
static void RetryConfigWrite(const fs::path &root,const Transition &row,unsigned n) {
  const auto file=root/L"settings.ini";
  const std::wstring field=L"client"+std::to_wstring(n),owner=row.client;
  WriteBytes(file,n%2?"[sentinel]\r\nvalue=kept\r\n":"\xef\xbb\xbf[sentinel]\nvalue=kept\n");
  const auto key=[&](const wchar_t *section,const wchar_t *name) {
    wchar_t value[256]{};
    GetPrivateProfileStringW(section,name,L"absent",value,256,file.c_str());
    return std::wstring(value);
  };
  Check(cp::ApplyIniMutationsAtomically(file,{{L"current",field,client_preference_encoding::ForIni(owner)},
        {L"current",L"active",L"0001"}}) && key(L"current",field.c_str())==owner &&
        cp::ReadIniBoolean(file,L"current",L"active",false),"Commit the literal name and parse a padded boolean");
  const std::vector<cp::IniMutation> move={{L"current",field,std::nullopt},{L"other",field,client_preference_encoding::ForIni(owner)},
        {L"current",L"active",L"0"},{L"other",L"display",row.caption}};
  const auto before=ReadBytes(file);
  HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("Unable to hold config open");
  std::wstring reason;
  const bool changed=cp::ApplyIniMutationsAtomically(file,move,&reason);
  CloseHandle(h);
  Check(!changed && !reason.empty() && ReadBytes(file)==before,"A failed move cannot remove the source identity or publish the target");
  Check(cp::ApplyIniMutationsAtomically(file,move),"Retry the complete move after releasing the reader");
  Check(key(L"other",field.c_str())==owner && key(L"current",field.c_str())==L"absent" &&
        !cp::ReadIniBoolean(file,L"current",L"active",true),"The next native read sees one owner and its revised state");
  Check(key(L"sentinel",L"value")==L"kept" && key(L"other",L"display")==row.caption,
        "The unrelated setting and the new Unicode display name survive");
  const auto committed=ReadBytes(file);
  Check(cp::ApplyIniMutationsAtomically(file,move) && ReadBytes(file)==committed,"An identical retry is byte-stable");
}
static void LayoutTransfer(const fs::path &root,const Transition &row,unsigned n) {
  using O=tab::Override;using L=tab::Layout;
  const auto owner=root/row.client,renamed=root/(std::wstring(row.client)+L" (renamed)");
  fs::create_directory(owner);
  const auto rule=n%2?O::Horizontal:O::Vertical,inverse=n%2?O::Vertical:O::Horizontal;
  const auto start=ActivityTime({2026,11,22},130*n);
  Check(tab::Write(owner,rule) && activity::Write(owner,{start,false}),"Store a layout and open date under the same owner");
  const auto original=ReadBytes(owner/tab::kFileName);
  fs::rename(owner,renamed);fs::create_directory(owner);
  O loaded=inverse;
  Check(tab::Read(owner,loaded) && loaded==O::FollowGlobal && !activity::Read(owner),
        "Reusing the old folder name does not inherit settings from a renamed client");
  Check(tab::Write(owner,inverse) && activity::Write(owner,{start+1,true}),"Independently initialize the replacement client");
  Check(tab::Read(renamed,loaded) && loaded==rule && tab::Resolve(static_cast<L>(n%3),loaded)==
        (n%2?L::Horizontal:L::Vertical) && activity::Read(renamed)==activity::Record{start,false},
        "Both original settings follow the renamed folder");
  const auto other=ReadBytes(owner/tab::kFileName);
  HANDLE h=CreateFileW((renamed/tab::kFileName).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("Unable to hold layout open");
  const bool reset=tab::Write(renamed,O::FollowGlobal);
  CloseHandle(h);
  Check(!reset && ReadBytes(renamed/tab::kFileName)==original,"A locked layout file cannot be replaced");
  Check(tab::Write(renamed,O::FollowGlobal) && tab::Read(renamed,loaded) && loaded==O::FollowGlobal &&
        ReadBytes(owner/tab::kFileName)==other && activity::Read(owner)==activity::Record{start+1,true},
        "Releasing one override after retry leaves the replacement folder independent");
}
static void ShortcutBudgets(const Transition &row,unsigned n) {
  namespace sc=client_shortcut_name;
  const std::wstring stem=row.client,tail=L" - "+std::wstring(row.caption)+L".lnk";
  const std::wstring name=stem+std::wstring(230,L'a')+L"\U0001f4bb"+stem;
  const auto upper=stem+std::wstring(230,L'A')+L"\U0001f4bb"+stem;
  const auto budget=tail.size()+17+stem.size()+n;
  const auto one=sc::Build(name,tail,budget),two=sc::Build(upper,tail,budget);
  Check(!one.empty() && one.size()==budget && one.starts_with(stem) && one.ends_with(tail),
        "Use all available space before the fixed browser suffix");
  Check(one.substr(one.find(L'~'))==two.substr(two.find(L'~')),"ASCII case-only changes leave the historical digest stable");
  Check(sc::Build(name+L" 2",tail,budget)!=one,"Client names differing only after the visible prefix remain distinct");
  const auto exact=stem+std::wstring(17+n,L'y');
  Check(sc::Build(exact,tail,budget)==exact+tail && sc::Build(exact+L"X",tail,budget).find(L'~')==stem.size()+n,
        "One more character switches from the literal form to the bounded form");
  Check(sc::Build(name,tail,tail.size()).empty() && sc::Build(name,tail,tail.size()-1).empty(),
        "A suffix consuming the entire component leaves no shortcut");
  Check(sc::Build(name,tail,tail.size()+17).front()==L'~' && sc::Build(name,tail,1000).size()==sc::kMaxFileNameLength,
        "Check both the digest-only and absolute shell component budgets");
}
static void GuideRestart(const fs::path &root,const Transition &row,unsigned n) {
  const auto data=root/row.client,file=data/L"config.ini";
  fs::create_directories(data);
  const auto size=guide::Catalog().size();
  if(size<12)throw std::runtime_error("Incomplete guide catalog");
  const size_t first=size-n-1,second=(first+size-1)%size;
  guide::State model;
  const auto same=[&](){
    const auto disk=guide::LoadState(file);
    if(model.welcomePending!=disk.welcomePending || model.welcomeHandled!=disk.welcomeHandled ||
       guide::UnreadAnnouncementIndices(model)!=guide::UnreadAnnouncementIndices(disk))return false;
    for(size_t i=0;i<size;++i)if(guide::IsUnread(model,i)!=guide::IsUnread(disk,i))return false;
    return true;
  };
  Check(cp::ApplyIniMutationsAtomically(file,guide::WelcomePendingMutations()),"Arm the first-run guide once");
  guide::ApplyWelcomePending(model);
  Check(same() && !guide::IsFreshDataFolder(data),"Restart with a pending guide is not a fresh installation");
  for(auto index:{first,second}) {
    const bool dismiss=index==(n%2?first:second);
    Check(cp::ApplyIniMutationsAtomically(file,guide::ReadTopicMutations(model,index,dismiss)),
          "Save the next acknowledgement and optional welcome dismissal");
    guide::ApplyTopicRead(model,index);if(dismiss)guide::ApplyWelcomeHandled(model);
    Check(same() && !guide::IsUnread(model,index) && guide::ReadTopicMutations(model,index,false).empty(),
          "Disk and memory agree on every read topic and remaining announcement after restart");
  }
  const auto initial=model.readRevisions;
  guide::ApplyTopicRead(model,size+n);
  Check(initial==model.readRevisions && guide::ReadTopicMutations(model,size+n,false).empty() &&
        same() && model.welcomeHandled && !model.welcomePending,"A missing topic does not re-arm or clear any other progress");
}
static void ActivityRecovery(const fs::path &root,const Transition &row,unsigned n) {
  const auto owner=root/row.client,path=owner/activity::kFileName;
  fs::create_directory(owner);
  const auto start=ActivityTime({2026,9,30},9999-709*n);
  const auto next=ActivityTime({2026,12,31},9999-709*n);
  const std::string header="ctSpaces-activity=1\r\n",value=std::to_string(start);
  const std::string damaged[]={"","opened=oops","baseline=0","opened=-1","baseline="+value+"x",
    "opened="+value+"\r\nopened="+value,"opened=18446744073709551616","opened="+value+std::string(1,'\0'),
    "baseline=  "+value,"other="+value,"opened="+value+" "};
  const auto invalid=header+damaged[n]+"\r\n";
  WriteBytes(path,invalid);
  Check(!activity::Read(owner) && !activity::Write(owner,{start,true},true) && ReadBytes(path)==invalid,
        "Do not reset an unreadable history when initializing inactivity tracking");
  Check(activity::Write(owner,{start,false}) && activity::Read(owner)==activity::Record{start,false},
        "An actual opening replaces the unreadable history");
  Check(activity::ThreeMonthsBefore(next)==start && activity::IsInactive(*activity::Read(owner),next) &&
        !activity::IsInactive(*activity::Read(owner),next-1),"Month-end inactivity changes precisely at the retained tick");
  const auto original=ReadBytes(path);
  Check(!activity::Write(owner,{1,true}) && ReadBytes(path)==original,"Refuse a pre-1970 activity update");
  Check(activity::Write(owner,{next+1,false}) && !activity::IsInactive(*activity::Read(owner),next),
        "A later clock cannot make a future open eligible for cleanup");
  Check(activity::Write(owner,{start,true},true) && activity::Read(owner)==activity::Record{next+1,false},
        "A second baseline request cannot overwrite the latest open");
}
static void AddressTransfer(const Transition &row,unsigned n) {
  const std::wstring url=row.url,bad=row.badUrl,caption=row.caption;
  const auto accepted=L"["+caption+L"]("+url+L")";
  const auto rejected=L"[old]("+bad+L")";
  const auto input=n%2?accepted+L" / "+rejected:rejected+L" / "+accepted;
  Check(md::SafeUrl(url) && !md::SafeUrl(bad),"Distinguish a valid address from a malformed host or port");
  const auto parsed=md::Parse(input);
  const auto view=md::Render(parsed.document);
  const auto expected=n%2?caption+L" / "+rejected:rejected+L" / "+caption;
  Check(parsed.ok && view.ok && !parsed.warnings.empty() && view.plain==expected,
        "An invalid target stays visible alongside a valid link");
  Check(view.links.size()==1 && view.links.front().url==url && view.links.front().label==caption &&
        view.links.front().first==(n%2?0:rejected.size()+3),"Never shift the valid link onto the literal entry");
  std::wstring saved,error;
  Check(md::Write(parsed.document,saved,error),"Re-export the literal text and the valid target");
  const auto again=md::Render(md::Parse(saved).document);
  Check(again.ok && again.plain==expected && again.links.size()==1 && again.links[0].url==url,
        "Escaping keeps the invalid target literal when the document is parsed again");
  const auto full=url+L"/"+std::wstring(2047-url.size(),L'a');
  Check(md::SafeUrl(full) && !md::SafeUrl(full+L"x"),"Apply the same address length limit to this syntax");
}
static void MixedLinkTransfer(const Transition &row,unsigned n) {
  const std::wstring marks[]={L"**",L"*",L"~~",L"_",L"__",L"***",L"___",L"**",L"~~",L"*",L"__"};
  const std::wstring url=row.url,mark=marks[n],caption=row.caption;
  const auto prefix=L"Ref "+std::to_wstring(n)+L": ";
  const auto first=L"[See "+mark+caption+mark+L" now]("+url+L")";
  const auto second=L"["+caption+L"]("+url+L")";
  const auto original=md::Parse(prefix+first+second+second);
  const auto shown=md::Render(original.document);
  const auto label=L"See "+caption+L" now";
  Check(original.ok && original.warnings.empty() && shown.ok && shown.plain==prefix+label+caption+caption,
        "Keep mixed emphasis in a caption immediately preceding repeated links");
  const auto verify=[&](const md::Rendered &out) {
    return out.links.size()==3 && out.links[0].first==prefix.size() && out.links[0].label==label &&
        out.links[1].first==prefix.size()+label.size() && out.links[1].label==caption &&
        out.links[2].first==out.links[1].last && out.links[2].last==out.plain.size() && out.links[2].label==caption &&
        std::all_of(out.links.begin(),out.links.end(),[&](const auto &part){return part.url==url;});
  };
  Check(verify(shown),"Keep the three adjacent captions separate even with shared URLs");
  std::wstring saved,error;
  Check(md::Write(original.document,saved,error),"Serialize every caption from the imported document");
  const auto again=md::Parse(saved);
  Check(again.ok && md::Canonical(again.document)==md::Canonical(original.document) &&
        verify(md::Render(again.document)),"Re-import retains styles, URLs and occurrences together");
  const auto extra=md::Parse(L"1. "+first+second+L"\n\n- [x] "+second+first);
  Check(extra.ok && extra.warnings.empty() && md::Render(extra.document).links.size()==4,
        "Numbering and checkboxes count toward the correct link offsets");
  Check(md::Write(extra.document,saved,error) &&
        md::Canonical(md::Parse(saved).document)==md::Canonical(extra.document),
        "Confirm the complete list and checkbox round trip");
}
static void NotebookTransfer(const fs::path &root,const Transition &row,unsigned n) {
  namespace cn=client_notes;
  const auto owner=root/row.client,second=root/(std::wstring(row.client)+L" sibling");
  fs::create_directory(owner);fs::create_directory(second);
  const auto plain=md::Render(md::LiteralDocument(row.caption));
  cn::NotePage page{L"Active",true,plain.rtf,{}};
  page.id=700+n;page.active=true;page.ticket=L"#"+std::to_wstring(n);page.ticketUrl=row.url;
  page.tags={row.client};page.zoom=n%2?25:400;
  auto neighbor=page;neighbor.name=L"Sibling";neighbor.ticket=L"Unrelated";
  Check(cn::WriteNotebook(owner,{page},cn::ReadNotebook(owner)) &&
        cn::WriteNotebook(second,{neighbor},cn::ReadNotebook(second)),"Two clients store a page under the same numeric identity");
  const auto old=cn::ReadNotebook(owner);
  const auto preserved=ReadBytes(second/cn::kNotebookFileName);
  Check(old.status==cn::ReadStatus::Ok && old.pages.size()==1 && old.pages.front().ticketUrl==row.url,
        "Read the original ticket before making concurrent edits");
  auto revised=page;
  for(unsigned i=1;i<=3;++i) {
    const auto prior=revised.rtf;
    revised.rtf=md::Render(md::LiteralDocument(std::wstring(row.caption)+L" "+std::to_wstring(i))).rtf;
    cn::RememberRevision(revised,prior,true);
    Check(revised.history.size()==i && cn::WriteNotebook(owner,{revised},cn::ReadNotebook(owner)),
          "Commit an independent history step for the selected notebook only");
  }
  const auto current=cn::ReadNotebook(owner);
  Check(current.status==cn::ReadStatus::Ok && current.pages.at(0).history.size()==3 &&
        current.pages.at(0).ticket==page.ticket && current.pages.at(0).tags==page.tags,
        "A reopened page carries its tags, ticket and three revisions");
  const auto bytes=ReadBytes(owner/cn::kNotebookFileName);
  Check(!cn::WriteNotebook(owner,{page},old) && ReadBytes(owner/cn::kNotebookFileName)==bytes,
        "Earlier editor state cannot replace all later history");
  auto copy=revised;copy.name=L"Same ID";copy.active=false;
  Check(!cn::WriteNotebook(owner,{revised,copy},current) && ReadBytes(owner/cn::kNotebookFileName)==bytes,
        "A duplicate page ID cannot be published inside the same client");
  Check(ReadBytes(second/cn::kNotebookFileName)==preserved &&
        cn::ReadNotebook(second).pages.at(0).ticket==neighbor.ticket,
        "An identical page ID in a different client remains unaffected");
}
static void LineNavigation(const Transition &row,unsigned n) {
  namespace text=notes_text_tools;
  const std::wstring separators[]={L"\r\n",L"\r",L"\n",L"\v"};
  const std::wstring label=row.caption;
  const auto first=label+L" \U0001f680"+separators[n%4];
  const auto two=first+L"Q\t"+label+separators[(n+1)%4];
  const auto body=two+L"Final"+separators[(n+2)%4];
  const auto stats=text::Count(body);
  Check(stats.lines==4 && text::LineStart(body,1)==0 && text::LineStart(body,2)==first.size(),
        "Count story lines and map the first break after a supplementary character");
  Check(text::LineStart(body,3)==two.size() && text::LineStart(body,4)==body.size(),
        "Locate the final word and the empty final line in UTF-16 positions");
  Check(!text::LineStart(body,0) && !text::LineStart(body,5),"Reject positions outside the story");
  Check(stats.words==2*text::Count(label).words+3,"Tabs and all line separators split words consistently");
  Check(text::ParseLine(std::wstring(n%7,L'0')+L"4")==4 && !text::ParseLine(L"0000"),
        "Accept a positive padded line number only");
  Check(!text::ParseLine(L"3"+label) && !text::ParseLine(std::wstring(11+n,L'1')),
        "Reject pasted nonnumeric text and overlong input");
}
static void InvisibleCaptions() {
  const std::wstring blanks[]={L"\u00a0",L"\u2003",L"\u3000",L"\u2009",L"\u202f",L"**\u2003**",L"` `",L"*\u00a0*",L"\u200b",L"\u00a0\t\u2009",
    L"** **",L"~~\t~~",L"~~~",L"**x**"};
  for(size_t i=0;i<std::size(blanks);++i) {
    Case("invisible-"+std::to_string(i));
    const auto raw=L"["+blanks[i]+L"](https://example.test/old)";
    const auto parsed=md::Parse(L"Before "+raw+L" [read](https://example.test/new)");
    const auto shown=md::Render(parsed.document);
    // Markers adjacent to ordinary whitespace remain literal visible punctuation.
    const bool visible=i>=10;
    std::cout<<"CAPTION_VISIBILITY "<<i<<" links="<<shown.links.size()<<" warnings="<<parsed.warnings.size()<<"\n";
    Check(parsed.ok && shown.ok && shown.links.size()==(visible?2:1) && parsed.warnings.empty()==visible,
          "A caption made only of spacing characters has no visible click target");
    const auto label=i==13?std::wstring(L"x"):blanks[i];
    Check(shown.plain==L"Before "+(visible?label:raw)+L" read" && !shown.links.empty() &&
          shown.links.back().label==L"read" && shown.links.back().url==L"https://example.test/new",
          "Display the discarded link's literal address without losing the next valid link");
  }
}
// A second input per workflow for the next pass. Keep the original data
// for regression coverage, especially the mixed valid and invalid links.
static constexpr Transition moreTransitions[]={
  {"sample",L"Lab",L"Queue",L"https://testing.test:8000/a",L"http://[::1]:80000/","[]","\n"},
  {"bracket-port",L"Lab #1",L"Track",L"https://[::1]:8443/queue",L"https://[]:443/x","-31","\r\n"},
  {"relative-pair",L"'Partner'",L"Read more",L"http://l?next=a:4",L"../help","43","\r"},
  {"ampersand",L"Port & Co",L"Time + cost",L"https://abc.test/q?x=1&y=2",L"https://[::f]:66a/path","[0]","\n"},
  {"rocket",L"Desk \U0001f680",L"Move \U0001f535",L"https://[::ffff:10.1.2.3]:443/x",L"http://[::ffff:10.1.2.300]:80/","{\"enabled\":false}","\r\n"},
  {"labels",L"(Support)",L"Part 1",L"http://d/help(v2)",L"ftp://[2001:db8::1]:21/file","1.1","\r"},
  {"hash",L"Internal IT",L"Item #3",L"https://m?track=urn:id#part:2",L"https://a]:82/","\"true\"","\n"},
  {"kana",L"\u304b\u306a",L"\u5185\u7dda",L"https://intra.test/\u958b\u59cb",L"http://[1:2:3]:80/x","-0.4e-3","\r\n"},
  {"decomposed",L"Re\u0301gion",L"na\u00efve",L"https://r.test:0/caf%C3%A9",L"https://[::2]:/x","false true","\r"},
  {"seat",L"Seat-21",L"B2",L"https://[2001:db8::1]:65535?l=a:3",L"https://my.test:-1/b","{}","\n"},
  {"equals",L"ID=0010",L"File + 10",L"http://[::1]/?p=a:b",L"https://[::1]:65536/q","null","\r\n"}
};
static void MixedDestinationFallback() {
  const std::wstring valid=L"[go](https://good.test/path?time=20:45)";
  const std::wstring goodUrl=L"https://good.test/path?time=20:45";
  const std::wstring invalid[]={
    L"[old](https://[]:80/)",L"[old](http://[::1]:65536/)",L"[old](https://bad.test]:443/x)",
    L"[old](<ftp://example.test/a>)",L"[old](https://[a::b::c]:81/)",
    L"[old](http://[::1]:/)",L"[old](https://[1:2:3]:80/)",L"[old](<http://[::1]:65537/x>)",
    L"[old](https://:1234/)",L"[old](https://bad.test:not-a-port/)"
  };
  for(size_t i=0;i<std::size(invalid);++i) {
    Case("mixed-destination-"+std::to_string(i));
    const auto &raw=invalid[i];
    const auto parsed=md::Parse(valid+raw+valid);
    const auto expected=L"go"+raw+L"go";
    const auto correct=[&](const md::Rendered &v) {
      return v.ok && v.plain==expected && v.links.size()==2 &&
          v.links[0].first==0 && v.links[0].last==2 && v.links[0].url==goodUrl &&
          v.links[1].first==raw.size()+2 && v.links[1].last==expected.size() && v.links[1].url==goodUrl;
    };
    Check(parsed.ok && !parsed.warnings.empty() && correct(md::Render(parsed.document)),
          "Only the rejected link stays literal between two independently clickable neighbors");
    std::wstring saved,error;
    Check(md::Write(parsed.document,saved,error) && correct(md::Render(md::Parse(saved).document)),
          "After export and re-import, both valid captions still open the correct page");
  }
  const std::wstring literal[]={L"[ref]: https://ref.test/",L"<b>raw</b>",L"![image](https://broken.test/)",
    L"header | ---",L"[<em>raw</em>](https://bad.test/)",L"orphan](<b>bad</b>)"};
  for(size_t i=0;i<std::size(literal);++i) {
    Case("real-markup-"+std::to_string(i));
    const auto input=valid+L" and "+literal[i];
    const auto result=md::Parse(input);
    const auto view=md::Render(result.document);
    Check(result.ok && view.ok && !result.warnings.empty() && view.links.empty() && view.plain==input,
          "References, HTML, images and tables outside a complete link still use literal import");
  }
}
// Copying styled text can leave only invisible format controls in a label.
// Keep their original spelling for repair, but never hide the destination.
static void PastedCaptions() {
  const std::wstring labels[]={
    L"\u200c",L"\u200d",L"\u2060",L"\u200e",L"\u200f",L"\u200e\u00a0\u200f",
    L"\u2066\u2069",L"\u202b\u202c",L"\u061c",L"\u034f",L"\u00ad",L"\u180e",
    L"\ufe0f",L"\U000e0100",L"**\u2068\u2069**",L"\u200c" L"\x60\u200d\x60",
    L"\u2067\u05d0\u05d1\u2069",L"\U0001f469\u200d\U0001f4bb",L"\u2764\ufe0f",
    L"\u0627\u200c\u0628",L"\u65e5\U000e0100",L"R\u00adD",L"\u200e2\u200f",L"e\u0301"
  };
  const std::wstring other=L"[go](http://q)",target=L"https://help.test/content";
  for(size_t k=0;k<std::size(labels);++k) {
    Case("pasted-caption-"+std::to_string(k));
    const bool visible=k>=16;
    const auto original=L"["+labels[k]+L"]("+target+L")";
    const auto parsed=md::Parse(other+original+other);
    const auto expected=visible?labels[k]:original;
    const auto exact=[&](const md::Rendered &view) {
      return view.ok && view.plain==L"go"+expected+L"go" && view.links.size()==(visible?3:2) &&
          view.links.front().label==L"go" && view.links.front().first==0 && view.links.front().last==2 &&
          view.links.back().label==L"go" && view.links.back().first==2+expected.size() &&
          view.links.back().last==4+expected.size() && view.links.back().url==L"http://q" &&
          (!visible || (view.links[1].url==target && view.links[1].label==labels[k]));
    };
    const auto view=md::Render(parsed.document);
    std::cout<<"PASTE_CAPTION id="<<k<<" visible="<<visible<<" links="<<view.links.size()
             <<" warnings="<<parsed.warnings.size()<<"\n";
    Check(parsed.ok && parsed.warnings.empty()==visible && exact(view),
          "Keep control-only captions literal and retain visible international and emoji labels");
    std::wstring file,error;
    Check(md::Write(parsed.document,file,error) && exact(md::Render(md::Parse(file).document)),
          "Pasted caption boundaries and the surrounding links survive export and re-import");
  }
}
static void TransitionCase(const std::string &mode,const fs::path &root) {
  if(mode=="flow-pasted-captions"){PastedCaptions();return;}
  if(mode=="flow-mixed-destinations"){MixedDestinationFallback();return;}
  const auto split=mode.find('-',5);
  if(split==mode.npos)throw std::runtime_error("Expected transition index");
  const auto feature=mode.substr(5,split-5);
  const bool fresh=mode.compare(split+1,5,"fresh")==0;
  const auto number=mode.substr(split+(fresh?6:1));
  const unsigned n=static_cast<unsigned>(std::stoul(number));
  if(n>=std::size(transitions) || std::to_string(n)!=number)throw std::runtime_error("Unknown transition");
  static_assert(std::size(moreTransitions)==std::size(transitions));
  const auto &row=fresh?moreTransitions[n]:transitions[n];
  Case("flow-"+feature+"-"+row.id);
  if(feature=="brands")ThreeBrowserSettings(root,row,n);
  else if(feature=="startup")StartupAndUserEdits(root,row,n);
  else if(feature=="windows")TwoWindowTitles(row,n);
  else if(feature=="retry")RetryConfigWrite(root,row,n);
  else if(feature=="move")LayoutTransfer(root,row,n);
  else if(feature=="desktop")ShortcutBudgets(row,n);
  else if(feature=="read")GuideRestart(root,row,n);
  else if(feature=="age")ActivityRecovery(root,row,n);
  else if(feature=="address")AddressTransfer(row,n);
  else if(feature=="caption")MixedLinkTransfer(row,n);
  else if(feature=="history")NotebookTransfer(root,row,n);
  else if(feature=="lines")LineNavigation(row,n);
  else throw std::runtime_error("Unknown feature");
}
