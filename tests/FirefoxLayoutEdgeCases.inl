static void RunFirefoxLayoutEdge(const fs::path &fixture,unsigned round) {
  static constexpr const char *labels[]={
      "bom-added-before-vertical-block","bom-added-before-horizontal-block",
      "bom-and-managed-block-with-later-startup","bom-with-indented-ambiguous-marker",
      "bom-only-user-file-roundtrip","mixed-newlines-unmanaged-duplicate",
      "literal-bom-in-quoted-example","roundtrip-trailing-hash-comment",
      "untouched-layout-with-shared-reader","managed-layout-with-user-annotation-refused"};
  std::cout<<"FIREFOX_LAYOUT_EDGE "<<labels[round-1]<<std::endl;
  const auto path=fixture/L"user.js";
  const std::string bom="\xef\xbb\xbf";
  const std::string row="user_pref(\"browser.startup.page\", 3);\r\n";
  std::string block;
  Check(firefox_preferences::UpdateTabLayoutPreferenceText("",round!=2,block),
        "Generate an actual standalone Firefox preference block");
  std::string initial,expected;
  switch (round) {
  case 1: case 2: initial=bom+block;expected=bom;break;
  case 3: initial=bom+block+row;expected=bom+row;break;
  case 4: initial=bom+"  "+block;break;
  case 5: initial=expected=bom;break;
  case 6: initial=expected="user_pref('sidebar.verticalTabs', false);\n"+row+
                       "user_pref(\"sidebar.verticalTabs\",true);\r\n";break;
  case 7: initial=expected="user_pref('example', '"+bom+"// ctSpaces tab-layout end v1');\n";break;
  case 8: initial=expected="# user_pref('sidebar.verticalTabs', true);";break;
  case 9: initial=block;break;
  case 10: initial=block;initial.insert(initial.find("user_pref"),"// user annotation\r\n");break;
  }
  Write(path,initial);
  const auto before=FileInformation(path);
  std::wstring details;
  const auto apply=[&](std::optional<bool> mode){
    return firefox_preferences::UpdateTabLayoutPreferenceFile(fixture,mode,&details);
  };
  if (round==4 || round==10) {
    Check(!apply(std::nullopt) && !details.empty() && !apply(false) && !details.empty(),
          "Ambiguous ownership refuses removal and replacement");
    Check(Read(path)==initial && SameFileInformation(before,FileInformation(path)),
          "The annotated file retains exact bytes and identity");
  } else if (round==9) {
    const auto reader=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    Check(reader!=INVALID_HANDLE_VALUE,"Open the correct layout with a replacement-blocking reader");
    const bool same=apply(true), refused=!apply(false);
    CloseHandle(reader);
    Check(same && refused && SameFileInformation(before,FileInformation(path)) && Read(path)==initial,
          "A no-op succeeds without writing and a blocked edit leaves the layout unchanged");
    Check(apply(false) && apply(std::nullopt) && Read(path).empty(),"The next ordinary edit and release succeed");
  } else {
    if (round<4) {
      Check(apply(std::nullopt) && Read(path)==expected,
            "Releasing the first managed block after a UTF-8 BOM preserves every other byte");
    }
    Check(apply(false) && apply(true),"Both layout directions work with the user's exact content");
    const auto vertical=Read(path);
    Check(vertical.starts_with(expected) && vertical.find("user_pref(\"sidebar.verticalTabs\", true);")!=std::string::npos,
          "The requested layout appears after all user-owned bytes");
    Check(apply(std::nullopt) && Read(path)==expected &&
          apply(std::nullopt) && Read(path)==expected,"Release is repeatable and byte-exact");
  }
  Check(std::distance(fs::directory_iterator(fixture),fs::directory_iterator{})==1,
        "Only the user's profile setting file remains");
  std::cout<<"Firefox layout edge: "<<checks<<" checks, 0 failures.\n";
}
