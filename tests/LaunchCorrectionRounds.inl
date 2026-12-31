// No real installation, shell, process launch, network or desktop. Use the
// receiver's posted messages and the existing intercepted CreateProcess.
static void CheckLaunchCorrection(unsigned n) {
  struct Row {const char *id;const wchar_t *bad,*good;};
  const Row rows[]={
    {"pilot",L"https://[]/test",L"https://[::1]?next=https://a:80"},
    {"same-site",L"https://r:8O/",L"https://r:80/"},
    {"short-name",L"http://:9/",L"http://a"},
    {"ipv6-short",L"https://[::/x",L"https://[::1]/x"},
    {"trailing-bracket",L"https://desk]/home",L"https://desk/home"},
    {"query-callback",L"https://desk:0x80",L"https://desk?next=http://q:8020"},
    {"port-ceiling",L"https://help.test:65536/path",L"https://help.test:65535/path"},
    {"query-v6",L"http://[2001:db8::3]a/",L"http://[2001:db8::3]?from=a:b"},
    {"two-addresses",L"http://a.test http://b.test",L"http://a.test/?ticket=17&x=two"},
    {"fragment",L"https://H:-21/",L"HTTPS://H#date:10"},
    {"ipv4-tail",L"http://[::ffff:192.0.2.300]/",L"http://[::ffff:192.0.2.10]/"}
  };
  const auto &row=rows[n];
  const std::wstring client=L"Support "+std::to_wstring(n);
  g_sDataDir=retained_fixture::CreateRoot(fs::current_path()/L"build"/L"ac",L"address");
  g_sConfigPath=g_sDataDir/L"config.ini";
  shortcutReceiver=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"Queued correction",WS_POPUP,
                                  0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
  RequireOwned(shortcutReceiver);g_hGui=shortcutReceiver;g_bUiEnabled=true;
  const auto dir=g_sDataDir/L"Sites"/client;
  const auto exe=g_sDataDir/L"chrome.exe",profile=dir/L"Browsers/chrome/Profile";
  fs::create_directories(profile);
  WriteShortcutFixture(dir/L"notes.txt","Private client");
  WriteShortcutFixture(exe,"Private application sentinel");
  g_activeProfiles.emplace(ClientBrowserKey{client,BrowserKind::Chrome},
                           ActiveProfileInfo{0x7ffff010,exe,profile,ProfileType::Standard,{},{}});
  g_selectedBrowser=BrowserKind::Edge;
  const auto receive=[&](const std::wstring &url) {
    const auto args=L"--client "+QuoteCommandLineArgument(client)+
        (n%2?L" --browser Chrome --url ":L" --Browser=chrome --URL=")+QuoteCommandLineArgument(url);
    const auto sent=GetExistingInstanceExitCode(GetCurrentExecutablePath(),true,args);
    const bool accepted=sent==0 && shortcutPosts.size()==1 && shortcutNotices.empty();
    for(const auto &item:std::exchange(shortcutPosts,{}))WndProc(item.hwnd,item.message,item.wParam,item.lParam);
    return accepted && !g_pendingClientShortcut && shortcutPosts.empty();
  };
  const bool first=receive(row.bad);
  const bool refused=!launchRequests && shortcutNotices.size()==1 && shortcutNotices[0].find(L"invalid website URL")!=std::wstring::npos;
  std::cout<<"LAUNCH_CORRECTION "<<row.id<<" invalidRefused="<<refused<<" attempted="<<launchRequests<<std::endl;
  Check(first && refused,"An invalid destination is explained once by the deferred receiver with no process attempt");
  shortcutNotices.clear();attemptedCommand.clear();attemptedExecutable.clear();
  const auto previous=launchRequests;
  const bool retried=receive(row.good);
  const bool exact=attemptedExecutable==exe.wstring() &&
      attemptedCommand.find(L"--user-data-dir="+QuoteCommandLineArgument(profile.wstring()))!=std::wstring::npos &&
      attemptedCommand.find(L"--new-tab "+std::wstring(row.good))!=std::wstring::npos;
  Check(retried && launchRequests==previous+1 && exact,"The corrected destination reaches only the intended intercepted browser command");
  Check(shortcutNotices.size()==1 && shortcutNotices[0].find(L"Windows could not start Google Chrome")!=std::wstring::npos,
        "The intercepted launch failure is reported just once");
  WndProc(shortcutReceiver,WM_APP_CLIENT_SHORTCUT,0,0);
  Check(launchRequests==previous+1 && shortcutNotices.size()==1 && !g_pendingClientShortcut &&
        g_selectedBrowser==BrowserKind::Edge && !fs::exists(g_sConfigPath),"No replay, default browser change or settings write");
  Check(!IsWindowVisible(shortcutReceiver) && closeTargets.empty() && waitTargets.empty() &&
        GetForegroundWindow()!=shortcutReceiver,"Keep this test in the message-only receiver");
  g_activeProfiles.clear();DestroyWindow(shortcutReceiver);shortcutReceiver=g_hGui=nullptr;
  std::cout<<"Launch correction: "<<checks<<" checks, "<<failures<<" failures.\n";
}
static void CheckSetupPaths(unsigned n) {
  const wchar_t *directories[]={L"Pilot",L"Team 02",L"Office + East",L"Branch (A)",L"Client #1",L"\u65e5\u672c",
    L"Level=2",L"A&B",L"\U0001f4bb",L"O'Brien",L"Cafe\u0301"};
  const wchar_t *alternates[]={L"copy.exe",L"ctSpace.exe",L"ctSpaces (1).exe",L"ctSpaces.exe.bak",L"ctSpaces .exe",
    L"ctSpaces-old.exe",L"ctSpaces.exe.zip",L"ctSpaces.ex",L"ctSpaces-new.exe",L"ctSpaces.exe.tmp",L"ctSpaces.pdb"};
  const auto root=retained_fixture::CreateRoot(fs::current_path()/L"build"/L"ip",L"paths");
  g_sDataDir=root/directories[n];
  const auto target=g_sDataDir/(n%2?L"CTSPACES.exe":L"ctSpaces.exe");
  const auto other=g_sDataDir/alternates[n];
  std::wstring why;
  Check(!ValidateInstalledExecutablePath(target,true,why) && !fs::exists(g_sDataDir),"Missing data folder is never created by the path check");
  fs::create_directory(g_sDataDir);
  Check(ValidateInstalledExecutablePath(target,true,why) && !ValidateInstalledExecutablePath(target,false,why),
        "Distinguish a first install from a missing existing copy");
  WriteShortcutFixture(other,"Keep separate");WriteShortcutFixture(target,"Private target placeholder");
  Check(ValidateInstalledExecutablePath(target,false,why) && !ValidateInstalledExecutablePath(other,true,why),
        "Even an existing similarly named file is outside the installation target");
  Check(ValidateInstallCopyPaths(GetCurrentExecutablePath(),target,why) && !ValidateInstallCopyPaths(other,target,why) &&
        !ValidateInstallCopyPaths(GetCurrentExecutablePath(),other,why),"Only the current input and exact destination qualify");
  const auto sibling=root/L"Another";fs::create_directory(sibling);
  const auto duplicate=sibling/target.filename();WriteShortcutFixture(duplicate,"Neighbor");
  Check(!ValidateInstalledExecutablePath(duplicate,false,why) && !ValidateInstalledExecutablePath(duplicate,true,why),
        "The same leaf in another installation folder is outside scope");
  g_sDataDir=sibling;
  Check(ValidateInstalledExecutablePath(duplicate,false,why) && !ValidateInstalledExecutablePath(target,true,why),
        "Changing the selected installation root does not reuse previous approval");
  Check(fs::file_size(target)==26 && fs::file_size(other)==13 && fs::file_size(duplicate)==8 &&
        !launchRequests && !presentationRequests && closeTargets.empty() && waitTargets.empty(),
        "The entire preflight leaves all three files untouched and starts no process");
  std::cout<<"SETUP_PATHS case="<<n<<"\nSetup paths: "<<checks<<" checks, "<<failures<<" failures.\n";
}
