// Loading saved pin, archive and per-browser preferences must never turn a
// malformed entry into the name of a different client that happens to exist.
static void PreferenceNameCases(unsigned index) {
  struct Input {const char *name; const wchar_t *raw;};
  constexpr Input rows[]={
      {"colon-between-letters",L"Be:ta"}, {"trailing-dot",L"Beta."},
      {"path-separator",L"Be/ta"}, {"wildcard-question",L"B?eta"},
      {"wildcard-star",L"Bet*a"}, {"angle-left",L"B<eta"},
      {"angle-right",L"Be>ta"}, {"double-dot",L"Beta.."},
      {"interior-tab",L"B\teta"}, {"backslash",L"Be\\ta"},
      {"embedded-quote",L"B\"eta"}};
  if (index>=std::size(rows)) throw std::runtime_error("Unknown preference row");
  const auto &r=rows[index];
  bool ok=true;
  for(unsigned mode:{1u,2u,3u}) {
    Prepare({},{});
    std::wstring invalid=r.raw;
    const std::wstring suffix=mode==3?L"|firefox":L"";
    const std::vector<std::wstring> original{invalid+suffix,L"Gamma"+suffix};
    AssignSnapshot(mode,original);
    WriteCollections(SnapshotIni());
    AssignSnapshot(mode,{});
    if (mode==1) LoadPinnedClients();
    else if (mode==2) LoadArchivedClients();
    else LoadRestoreTabsPreferences();
    const auto current=SnapshotValues(mode),saved=SnapshotDisk(mode);
    const std::wstring other=L"Beta"+suffix;
    const bool misdirected=ContainsClientName(current,other)||ContainsClientName(saved,other);
    const bool neighbor=ContainsClientName(current,L"Gamma"+suffix)&&ContainsClientName(saved,L"Gamma"+suffix);
    std::cout<<"PREFERENCE_ID case="<<r.name<<" list="<<mode<<" wrong="<<misdirected<<" neighbor="<<neighbor
             <<" loaded="<<current.size()<<" saved="<<saved.size()<<std::endl;
    ok &= !misdirected && neighbor;
    CheckSnapshotUnknown();
  }
  Check(ok,"Malformed collection entries cannot change another client's preferences");
  Check(!g_hGui && !g_hNotesWindow && !launchRequests && !presentationRequests && !forbiddenPaint &&
        closeTargets.empty(),"Saved name check has no visible or browser effects");
  std::cout<<"Preference names: "<<checks<<" checks, 3 collections, 0 failures; visible/browser=0."<<std::endl;
}
