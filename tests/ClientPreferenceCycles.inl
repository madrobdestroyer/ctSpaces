// A tab restoration preference belongs to a browser *and* a client, even
// while that client's membership changes and an unrelated editor is open.
static void PreferenceCycle(unsigned n) {
  struct Row {const char *id;const wchar_t *name,*neighbor;};
  const Row rows[]={
    {"pilot",L"Client",L"Client 2"},
    {"case-number",L"Case 2",L"Case 02"},
    {"quoted",L"'Office'",L"Office"},
    {"space",L"Two Words",L"Two  Words"},
    {"punctuation",L"A;B",L"A,B"},
    {"underscore",L"A_B",L"A-B"},
    {"conjunction",L"R&D",L"R & D"},
    {"supplementary",L"Desk \U0001f680",L"Desk \U0001f681"},
    {"accent",L"R\u00e9seau",L"Re\u0301seau"},
    {"asian",L"\u6771\u4eac",L"\u6771\u4eac\u652f\u793e"},
    {"quoted-equals",L"'Q=4'",L"Q=4"}
  };
  const wchar_t *browsers[]={L"|edge",L"|chrome",L"|firefox",L"|brave"};
  const std::wstring name=rows[n].name,other=rows[n].neighbor;
  const auto key=name+browsers[n%4],alternate=name+browsers[(n+1)%4],neighbor=other+browsers[n%4];
  Prepare({L"Beta"},{L"Gamma"});g_sessions.clear();g_activeProfiles.clear();
  quoted_client_preferences::AddClient(name,"Selected client");
  quoted_client_preferences::AddClient(other,"Separate neighbor");
  std::cout<<"PREFERENCE_CYCLE "<<rows[n].id<<std::endl;
  Check(SaveRestoreTabsPreference(neighbor,true) && SaveRestoreTabsPreference(key,true) &&
        SaveRestoreTabsPreference(alternate,true),"Set distinct tab preferences for both clients and a second browser");
  Check(SaveClientPreferenceDelta(name,true,std::nullopt) && DiskList(L"pinned")==std::vector<std::wstring>{L"Beta",name},
        "Pin the exact client without changing its neighbor");
  NotesRememberClient(other);NotesRememberClient(name);
  Check(NotesRecentClients()==std::vector<std::wstring>{name,other},"Both names are distinct in Notes recent clients");
  const auto snapshot=Bytes(g_sConfigPath);
  const auto held=CreateFileW(g_sConfigPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  if(held==INVALID_HANDLE_VALUE)throw std::runtime_error("No lock on private preferences");
  const bool saved=SaveClientPreferenceDelta(name,false,true);
  CloseHandle(held);
  Check(!saved && Bytes(g_sConfigPath)==snapshot && IsClientPinned(name) && !IsClientArchived(name),
        "A failed combined unpin and archive leaves the whole prior state");
  Check(SaveClientPreferenceDelta(name,false,true) && !IsClientPinned(name) && IsClientArchived(name) && !IsClientArchived(other),
        "Retry archives only the selected client and removes its pin");
  Check(SaveRestoreTabsPreference(key,false),"Release just one browser-qualified preference");
  g_pinnedClients.clear();g_archivedClients.clear();Seed({});
  LoadPinnedClients();LoadArchivedClients();LoadRestoreTabsPreferences();
  const auto values=Preferences();
  Check(g_pinnedClients==std::vector<std::wstring>{L"Beta"} &&
        g_archivedClients==std::vector<std::wstring>{L"Gamma",name},"Fresh native reads match the archive and pin lists");
  Check(values.size()==2 && !ContainsClientName(values,key) && ContainsClientName(values,alternate) && ContainsClientName(values,neighbor),
        "Other browser and neighbor preferences survive the complete cycle");
  Check(SaveClientPreferenceDelta(name,true,false) && IsClientPinned(name) && !IsClientArchived(name) &&
        NotesRecentClients()==std::vector<std::wstring>{name,other},"Unarchive and repin without confusing recent clients");
  Check(Bytes(g_sDataDir/L"Sites"/name/client_notes::kFileName)=="Selected client" &&
        Bytes(g_sDataDir/L"Sites"/other/client_notes::kFileName)=="Separate neighbor","Both client files retain their own exact contents");
  CheckUnknown();
  Check(!g_hGui && !g_hNotesWindow && !launchRequests && !presentationRequests && !forbiddenPaint &&
        closeTargets.empty(),"No real launch, window or desktop action during the preference cycle");
  std::cout<<"Preference cycle: "<<checks<<" checks, 0 failures; visible/browser=0."<<std::endl;
}
