// An ordinary, otherwise supported profile should not depend on the number
// of decimal digits in the running process ID or in Windows uptime.
static void ProfileCreationPathCase(unsigned round) {
  constexpr const char *names[]={
    "new-client-long-user-data-root","new-slot-long-user-data-root",
    "new-client-last-stage-unit","new-slot-last-stage-unit",
    "new-client-occupied-short-names","new-slot-occupied-short-names",
    "new-client-exhausted-short-names","new-slot-exhausted-short-names",
    "multilingual-client-at-final-root-limit","refuse-managed-tail-overflow"};
  std::cout<<"PROFILE_PATH_EDGE "<<names[round-1]<<std::endl;
  const bool slot=round==2 || round==4 || round==6 || round==8;
  const bool exhausted=round==7 || round==8;
  const bool occupied=round>=5 && round<=8;
  constexpr size_t rootLimit=CtBackup::Detail::kLegacyMaximumFilePathCharacters-
      CtBackup::Detail::kNewClientManagedFileTailCharacters;
  const auto stageTail=slot ? L"\\_ProfileCreate\\x\\Slot" : L"\\_ProfileCreate\\x\\Client";
  const size_t dataLength=round<=2 ? 76 : rootLimit-wcslen(stageTail);
  Check(fixture.native().size()+1<dataLength,"The private test root fits the requested profile fixture");
  g_sDataDir=fixture/std::wstring(dataLength-fixture.native().size()-1,L'd');
  g_sConfigPath=g_sDataDir/L"config.ini";
  g_sShortcutDesktopOverride=fixture/L"shortcuts";
  fs::create_directories(g_sDataDir);
  const auto sites=g_sDataDir/L"Sites";
  const auto base=g_sDataDir/L"_ProfileCreate";
  const auto alpha=sites/L"Alpha";
  Seed(L"Bravo","BRAVO");
  otherRoot=sites/L"Bravo";
  std::wstring client=slot ? L"Alpha" : L"Charlie";
  if (round>=9) {
    client=L"\u5ba2\u6237 \U0001f4bb";
    client.resize(rootLimit-sites.native().size()-1+(round==10),L'a');
  }
  if (slot) Seed(client,"Original Alpha");
  const auto prior=slot ? ReadBytes(alpha/client_notes::kNotebookFileName) : std::string{};
  const auto target=sites/client;
  Check(CtBackup::Detail::IsNewClientTargetPathWithinLegacyBudget(sites,client)==(round!=10),
        "Validate the final root independently from the temporary stage");
  const auto alphabet=sibling_stage_name::kSingleCharacterAlphabet;
  if (occupied) {
    for (auto c : alphabet)
      if (exhausted || c!=L'c') Put(base/std::wstring(1,c)/L"keep","Independent work");
  }
  fs::path profile;
  std::wstring error;
  const bool ok=slot ? EnsureBrowserSlotForClient(client,target,BrowserKind::Firefox,profile,error) :
                       CreateNewV2Client(client,BrowserKind::Firefox,profile,error);
  std::wcout<<L"DATA_LENGTH="<<g_sDataDir.native().size()<<L" TARGET_LENGTH="<<target.native().size()
            <<L" RESULT="<<ok<<L" DETAILS="<<error<<L'\n';
  OtherIntact();
  if (slot) Check(ReadBytes(alpha/client_notes::kNotebookFileName)==prior,"Preserve the existing Alpha notebook");
  if (occupied) {
    for (auto c : alphabet)
      if (exhausted || c!=L'c')
        Check(ReadBytes(base/std::wstring(1,c)/L"keep")=="Independent work",
              "Every occupied temporary name keeps its independent contents");
    Check(!fs::exists(base/L"c") || exhausted,"The one available name is released after success");
  }
  if (round==10 || exhausted) {
    Check(!ok && !error.empty() && !fs::exists(slot ? target/L"Browsers/firefox" : target),
          "No stage space or an invalid final budget refuses creation without a partial profile");
  } else {
    Check(ok && profile==target/L"Browsers/firefox/Profile" && fs::is_regular_file(profile/L"user.js") &&
          IsV2ClientContainer(target) && IsValidBrowserSlot(profile.parent_path(),profile,BrowserKind::Firefox),
          "Create an ordinary profile while retaining the full managed path reserve");
    Check(occupied || !fs::exists(base),"Successful work leaves no private staging residue");
  }
}
