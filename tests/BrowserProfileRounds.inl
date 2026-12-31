static std::string SampleUtf8(const WorkflowSample &row) {
  std::string bytes;
  if(!client_notes::EncodeUtf8(row.client,bytes))throw std::runtime_error("Sample name conversion");
  return bytes;
}
static void TitleRound(const WorkflowSample &row,unsigned n) {
  const std::wstring client=row.client,alias=L"ctSpaces",suffix=row.suffix;
  const bool edge=std::wstring_view(row.brand)==L"Edge";
  const std::wstring page=client+L" - "+row.label+L" - "+client;
  browser_title::AppliedTitleState state;
  const auto profile=edge?L" - Profile "+std::to_wstring(20+n):std::wstring{};
  Check(state.Resolve(page+profile+suffix,client,alias,edge)==page,
        "Remove only the native brand and numbered profile suffix");
  for(unsigned turn=0;turn<4;++turn) {
    const auto updated=browser_title::Format(page,client,alias,(n+turn)%2!=0);
    state.RememberApplied(page,updated,client,alias,edge);
    Check(state.Resolve(updated,client,alias,edge)==page,
          "Changing title order preserves a page that repeats its client label");
  }
  const auto navigation=std::wstring(row.label)+L" - Profile A"+std::to_wstring(n);
  Check(state.Resolve(navigation+suffix,client,alias,edge)==navigation,
        "After navigation retain a nonnumeric profile-like page suffix");
  Check(!state.Resolve(navigation+suffix+L" settings",client,alias,edge),
        "A similar phrase in the middle of a page never claims the tab");
}
static void FirefoxRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  const auto profile=root/row.client/L"Profile",path=profile/L"user.js";
  fs::create_directories(profile);
  const std::string eol=n%3==0?"\r\n":n%3==1?"\n":"\r";
  const std::string bom=n%2?"\xef\xbb\xbf":"";
  const std::string key=n%3==0?"browser.startup.page":n%3==1?"browser.startup.\\x70age":"browser.startup.\\u0070age";
  const std::string note=n%2?"// user_pref(\"browser.startup.page\", 5);":"# user_pref(\"browser.startup.page\", 8);";
  const std::string keep="user_pref(\"vendor.company\", \""+SampleUtf8(row)+"\");";
  const auto contents=[&](const std::string &one,const std::string &two) {
    return bom+note+eol+keep+eol+"user_pref /* first */ (\""+key+"\", "+one+");"+eol+
      "/* user_pref(\"browser.startup.page\", 7); */"+eol+
      "user_pref(\"browser.startup.page\", /* second */ "+two+");"+(n%4==1?"":eol);
  };
  const auto original=contents("42","-9");
  WriteBytes(path,original);
  const bool vertical=n%2==0,restore=n%4>=2;
  std::string installed;
  Check(fx::UpdateTabLayoutPreferenceFile(profile,vertical) &&
        fx::UpdateTabLayoutPreferenceText(original,vertical,installed) && ReadBytes(path)==installed,
        "Add one layout block without changing existing startup settings");
  const auto value=restore?"3":"1";
  const auto expected=contents(value,value);
  Check(fx::UpdateStartupPreferenceFile(profile,restore),"Change both active startup occurrences");
  const auto changed=ReadBytes(path);
  Check(changed.find(keep)!=std::string::npos && changed.find(note)!=std::string::npos &&
        changed.find("/* user_pref(\"browser.startup.page\", 7); */")!=std::string::npos,
        "Preserve comments, Unicode preferences and inactive examples");
  Check(fx::UpdateStartupPreferenceFile(profile,restore) && ReadBytes(path)==changed,
        "Repeating the requested startup setting is byte-stable");
  Check(fx::UpdateTabLayoutPreferenceFile(profile,!vertical) &&
        fx::UpdateTabLayoutPreferenceFile(profile,std::nullopt) && ReadBytes(path)==expected,
        "Flip and release the owned layout without losing either startup change");
  const auto inverse=restore?"1":"3";
  Check(fx::UpdateStartupPreferenceFile(profile,!restore) && ReadBytes(path)==contents(inverse,inverse),
        "Reversing startup edits only the active numeric values");
}
static void ChromiumRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  using Browser=bp::TabLayoutBrowser;
  using Result=bp::FileUpdateResult;
  constexpr Browser brands[]={Browser::Edge,Browser::Chrome,Browser::Brave};
  const auto brand=brands[n%3];
  const auto dir=root/row.client/L"Profile/Default",path=dir/L"Preferences";
  fs::create_directories(dir);
  const std::string newline=n%2?"\r\n":"\n",space(n%4,' ');
  const std::string keep=R"("shadow":{"session":{"restore_on_startup":17},"vertical_tabs":{"enabled":false},"title":")"+
                         SampleUtf8(row)+R"("})";
  const std::string url=R"(["https://example.test/a?important=1"])";
  const auto document=[&](bool vertical,int restore,bool clean,bool retainUrls,bool duplicate) {
    const auto on=std::string(vertical?"true":"false");
    const auto layout=brand==Browser::Edge?R"("edge":{"vertical_tabs":{"opened":)"+on+"}}":
       brand==Browser::Brave?R"("brave":{"tabs":{"vertical_tabs_enabled":)"+on+"}}":
                            R"("vertical_tabs":{"enabled":)"+on+"}";
    const auto key=n%2?R"("restore_on_start\u0075p")":R"("restore_on_startup")";
    const auto start=std::string(R"("session":{)")+key+":"+space+std::to_string(restore)+
       (duplicate?R"(,"restore_on_startup":7)":"")+R"(,"startup_urls":)"+(retainUrls?url:"[]")+"}";
    const auto exit=clean?R"("profile":{"exited_cleanly":true,"exit_type":"Normal"})":
                          R"("profile":{"exited_cleanly":false,"exit_type":"Crashed"})";
    return "{"+newline+keep+","+space+layout+","+newline+start+","+space+exit+newline+"}";
  };
  const bool restore=n%4<2,vertical=n%2==0;
  WriteBytes(path,document(!vertical,9,false,true,false));
  Check(bp::UpdateStartupPreferencesFile(path,restore,true)==Result::updated &&
        ReadBytes(path)==document(!vertical,restore?1:5,true,restore,false),
        "Change startup and crash state while leaving the nested decoy and layout intact");
  Check(bp::UpdateTabLayoutPreferencesFile(path,brand,vertical)==Result::updated &&
        ReadBytes(path)==document(vertical,restore?1:5,true,restore,false),
        "Change exactly one native layout boolean after the startup edit");
  Check(bp::UpdateStartupPreferencesFile(path,restore,true)==Result::unchanged &&
        bp::UpdateTabLayoutPreferencesFile(path,brand,vertical)==Result::unchanged,
        "Both native edits are idempotent");
  Check(bp::UpdateStartupPreferencesFile(path,!restore,true)==Result::updated &&
        ReadBytes(path)==document(vertical,restore?5:1,true,false,false),
        "Switching back never resurrects a cleared startup address");
  const auto conflict=document(vertical,1,true,true,true);
  WriteBytes(path,conflict);
  Check(bp::UpdateStartupPreferencesFile(path,false,true)==Result::unsafe_target &&
        ReadBytes(path)==conflict,"Duplicate startup targets leave every byte intact");
  Check(bp::UpdateTabLayoutPreferencesFile(path,brand,!vertical)==Result::updated &&
        ReadBytes(path)==document(!vertical,1,true,true,true),
        "Unrelated ambiguous startup settings do not block an exact layout edit");
}
