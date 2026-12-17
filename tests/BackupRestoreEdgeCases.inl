constexpr std::array backupEdgeLabels{
    "selected-file-read-permission-retry","destination-open-during-verification",
    "destination-readonly-during-verification","unreadable-omitted-client-remains-independent",
    "empty-explicit-selection-retains-old-archive","new-live-folder-during-final-check",
    "recovery-occupied-during-final-check","used-seal-cannot-promote-twice",
    "partial-restore-identical-leaves-different-clients","old-seal-survives-republish-at-same-path"};

struct BackupLateAccess {
  fs::path target;
  bool readOnly=false, attempted=false;
  Handle reader;
};

void ChangeBackupAccess(void *context,const _7zProgressInfo &info) {
  auto &access=*static_cast<BackupLateAccess *>(context);
  if (info.phase!=_7zProgressPhase::Publishing || access.attempted) return;
  access.attempted=true;
  if (access.readOnly) {
    const auto attributes=GetFileAttributesW(access.target.c_str());
    Require(attributes!=INVALID_FILE_ATTRIBUTES &&
            SetFileAttributesW(access.target.c_str(),attributes|FILE_ATTRIBUTE_READONLY),
            "Mark the selected previous archive read-only after verification");
  } else {
    access.reader.value=CreateFileW(access.target.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    Require(access.reader.value!=INVALID_HANDLE_VALUE,"Another application opened the previous archive");
  }
}

bool AddOrdinaryRestoreFolder(void *context,std::wstring &) {
  const auto &folder=*static_cast<fs::path *>(context);
  Put(folder/L"New/independent.txt","independent new collection");
  return true;
}

void BackupEdgeCase(const fs::path &root,unsigned round) {
  std::cout<<"BACKUP_EDGE "<<backupEdgeLabels[round-1]<<'\n';
  const auto sites=root/L"data/Sites";
  const auto note=sites/L"Alpha/state.txt";
  const auto archive=root/L"out/chosen.7z";
  const auto live=root/L"live/Sites";
  const auto recovery=root/L"live/previous";
  const auto stage=root/L"incoming";
  const std::vector<std::wstring> alpha{L"Alpha"};
  const std::string incoming="saved at the second backup";
  Put(note,"initial archive");
  fs::create_directory(archive.parent_path());
  fs::create_directory(live.parent_path());
  RoundBackup(sites,archive,alpha);
  const auto bytes=Read(archive);
  const auto oldId=XFileInformation(archive);
  Put(note,incoming);
  if (round<=5) {
    CtBackup::Result result;
    if (round==1 || round==4) {
      auto user=CurrentUser();
      auto sid=reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
      const auto other=sites/L"Bravo/state.txt";
      Put(other,"other client");
      const auto denied=round==1 ? note : other;
      DenyFixtureAccess noRead(denied,sid,FILE_READ_DATA);
      ProveAccessDenied(denied,FILE_READ_DATA,false);
      result=BackUp(sites,archive);
      noRead.Restore();
      Require(Read(other)=="other client","The omitted client retains its private data");
    } else if (round==2 || round==3) {
      BackupLateAccess access{archive,round==3};
      CtBackup::BackupOptions options;
      options.selectedClientNames=alpha;
      options.detailedProgress=ChangeBackupAccess;
      options.detailedProgressUser=&access;
      const auto attributes=GetFileAttributesW(archive.c_str());
      result=CtBackup::CreateValidated7zBackup(sites,archive,CTSPACES_VERSION_TEXT,nullptr,nullptr,options);
      Require(access.attempted,"The changed access occurs at the real publication notification");
      if (round==3) {
        Require((GetFileAttributesW(archive.c_str())&FILE_ATTRIBUTE_READONLY) &&
                SetFileAttributesW(archive.c_str(),attributes),"The existing file is still read-only until reset");
      }
    } else {
      CtBackup::BackupOptions options;
      options.selectedClientNames=std::vector<std::wstring>{};
      result=CtBackup::CreateValidated7zBackup(sites,archive,CTSPACES_VERSION_TEXT,nullptr,nullptr,options);
    }
    std::wcout<<L"ACCESS_RESULT hr=0x"<<std::hex<<static_cast<unsigned long>(result.code)<<std::dec
              <<L" reason="<<result.details<<L'\n';
    Require(Entries(archive.parent_path())==1 && Read(note)==incoming,
            "No private stage residue or source changes after backup");
    if (round==4) {
      Require(result.ok(),"The inaccessible omitted client has no bearing on the chosen files");
    } else {
      Require(!result.ok() && Read(archive)==bytes && XSameIdentity(oldId,XFileInformation(archive)),
              "Preserve the exact prior backup through the failed attempt");
      RoundBackup(sites,archive,alpha);
    }
    const auto valid=RoundStage(archive,stage,1);
    Require(Read(valid.payloadDir/L"Alpha/state.txt")==incoming && !fs::exists(valid.payloadDir/L"Bravo"),
            "The requested backup succeeds with exact selected contents when access is available");
    if (round==1)
      Require(result.code==HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) && result.details.find(L"permission")!=std::wstring::npos,
              "Unreadable input explains the Windows permission problem");
    if (round==2)
      Require(result.details.find(L"open")!=std::wstring::npos && result.details.find(L"Close")!=std::wstring::npos,
              "A late reader gets the actionable close-and-retry guidance");
    if (round==3)
      Require(result.details.find(L"read-only")!=std::wstring::npos,
              "A late read-only change is explained without claiming the backup succeeded");
    if (round==5)
      Require(result.code==E_INVALIDARG && result.details.find(L"Select")!=std::wstring::npos,
              "Explicitly clearing selection cannot silently back up the whole collection");
  } else {
    if (round==9) {
      Put(sites/L"Bravo/state.txt","excluded source");
      Put(live/L"Bravo/state.txt","retained live Bravo");
      Put(live/L"Alpha/state.txt","retained live Alpha");
    }
    RoundBackup(sites,archive,alpha);
    const auto sealed=RoundStage(archive,stage,1);
    bool moved=true;
    if (round==6 || round==7) {
      if (round==7) Put(live/L"Current/item","current");
      auto added=round==6 ? live : recovery;
      const auto blocked=CtBackup::CommitStagedRestore(sealed,live,recovery,
          AddOrdinaryRestoreFolder,&added,&moved);
      Require(!blocked.ok() && !moved && Read(added/L"New/independent.txt")=="independent new collection" &&
              Read(sealed.payloadDir/L"Alpha/state.txt")==incoming &&
              (round==6 ? !fs::exists(recovery) : Read(live/L"Current/item")=="current"),
              "An occupied destination refuses the swap and preserves both the independent collection and the seal");
      const auto alternate=root/L"live/next";
      Require(CtBackup::CommitStagedRestore(sealed,live,alternate,nullptr,nullptr,&moved).ok() && moved &&
              Read(live/L"Alpha/state.txt")==incoming &&
              (round==6 ? Read(alternate/L"New/independent.txt")=="independent new collection" :
               Read(alternate/L"Current/item")=="current" && Read(recovery/L"New/independent.txt")=="independent new collection"),
              "An explicit retry recovers the right prior data and leaves an occupied recovery path alone");
    } else if (round==8) {
      Require(CtBackup::CommitStagedRestore(sealed,live,recovery,nullptr,nullptr,&moved).ok() && !moved,
              "An empty live location produces no fictitious recovery");
      Put(live/L"Alpha/new.txt","post-restore change");
      const auto identity=XFileInformation(live);
      moved=true;
      Require(!CtBackup::CommitStagedRestore(sealed,live,recovery,nullptr,nullptr,&moved).ok() && !moved &&
              XSameIdentity(identity,XFileInformation(live)) && Read(live/L"Alpha/new.txt")=="post-restore change" &&
              !fs::exists(recovery),"A consumed seal cannot move the newly edited collection to recovery");
    } else if (round==9) {
      Require(CtBackup::CommitStagedRestore(sealed,live,recovery,nullptr,nullptr,&moved).ok() && moved &&
              Read(live/L"Alpha/state.txt")==incoming && !fs::exists(live/L"Bravo") &&
              Read(recovery/L"Alpha/state.txt")=="retained live Alpha" &&
              Read(recovery/L"Bravo/state.txt")=="retained live Bravo" &&
              Read(sites/L"Bravo/state.txt")=="excluded source","Identical file names keep their client and generation");
    } else {
      Put(note,"later publish");
      RoundBackup(sites,archive,alpha);
      const auto later=RoundStage(archive,root/L"new-stage",1);
      Require(CtBackup::CommitStagedRestore(sealed,live,recovery,nullptr,nullptr,&moved).ok() && !moved &&
              Read(live/L"Alpha/state.txt")==incoming && Read(later.payloadDir/L"Alpha/state.txt")=="later publish",
              "Publishing a new archive at the original path cannot change a pending verified restore");
    }
  }
  Require(_7zTest7z(archive.c_str(),nullptr,nullptr)==S_OK,"The final archive remains independently CRC-valid");
}
