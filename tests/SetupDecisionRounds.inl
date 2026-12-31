// Only the preflight decision is exercised here. No application is launched
// and the only candidate path is an isolated directory under private TEMP.
static void CheckSetupDecision(unsigned n) {
  struct Input {const char *name;const wchar_t *running,*installed,*parent;int order;bool corrected;};
  constexpr Input cases[]={
    {"pilot-normal",L"6.3.5.0",L"6.3.4.0",L"QA",1,false},
    {"same-release",L"6.3.5.0",L"6.3.5.0",L"Office West",0,false},
    {"build-only",L"6.3.5.1",L"6.3.5.0",L"\u652f\u5e97",1,false},
    {"patch-older",L"6.3.5.9",L"6.3.6.0",L"Site \U0001f680",-1,false},
    {"numeric-minor",L"6.10.0.0",L"6.9.99.99",L"6.10 beta",1,false},
    {"newer-major",L"6.3.5.0",L"7.0.0.0",L"A+B",-1,false},
    {"historical-repair",L"5.0.0.1",L"5.0.1.0",L"Branch (1)",-1,true},
    {"historical-base",L"5.0.0.0",L"5.0.1.0",L"O'Brien",-1,false},
    {"historical-neighbor",L"5.0.0.10",L"5.0.1.1",L"North-South",-1,false},
    {"revision-limit",L"6.3.5.65535",L"6.3.5.9999",L"Archive [QA]",1,false},
    {"major-advance",L"6.0.0.0",L"5.65535.65535.65535",L"Cafe\u0301",1,false}
  };
  if(n>=std::size(cases))throw std::runtime_error("Unknown setup decision");
  const auto &input=cases[n];
  Check(CompareExeVersions(input.running,input.installed)==input.order &&
        CompareExeVersions(input.installed,input.running)==-input.order,"Compare every version component numerically");
  Check(IsCorrectedVersionNumberingUpdate(input.running,input.installed)==input.corrected,
        "Only a recognized historical update may take the numbering correction route");
  const auto root=fs::temp_directory_path()/std::format(L"decision-{}-{}",GetCurrentProcessId(),GetTickCount64());
  if(!fs::create_directory(root))throw std::runtime_error("No new setup fixture");
  g_sDataDir=root/input.parent;
  fs::create_directory(g_sDataDir);
  const auto path=g_sDataDir/(n%2==0?L"ctSpaces.exe":L"CTSPACES.Exe");
  std::wstring reason;
  Check(ValidateInstalledExecutablePath(path,true,reason) && !ValidateInstalledExecutablePath(path,false,reason) &&
        !reason.empty(),"Missing files are valid only for first setup");
  const auto alternate=g_sDataDir/L"Review";
  fs::create_directory(alternate);
  Check(!ValidateInstalledExecutablePath(alternate/path.filename(),true,reason) &&
        !ValidateInstalledExecutablePath(g_sDataDir/L"ctSpaces preview.exe",true,reason),
        "Never treat a nested or renamed copy as the installed target");
  Check(!fs::exists(path) && !launchRequests && !presentationRequests && !forbiddenPaint &&
        closeTargets.empty() && waitTargets.empty(),"The decision does not publish, launch, close or present anything");
  std::cout<<"SETUP_DECISION "<<input.name<<"\nSetup decision: "<<checks<<" checks, "<<failures<<" failures.\n";
}
