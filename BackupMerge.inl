// Included by BackupEngine.cpp inside CtBackup. A merge never moves Sites or
// edits files in a live client. Only reviewed directories participate.
namespace {
struct NameOrder {
  bool operator()(std::wstring_view a,std::wstring_view b) const noexcept {
    return client_name_comparison::CompareIgnoringCase(a,b)<0;
  }
};
using NameIndex=std::map<std::wstring,size_t,NameOrder>;
Result ChangedClient() {
  return Failure(HRESULT_FROM_WIN32(ERROR_FILE_INVALID),
      L"A selected client or destination changed after review. Review the list again.");
}
Result PinMergeAncestors(fs::path parent,std::vector<std::unique_ptr<RestoreHandle>> &leases) {
  for(;;) {
    auto handle=std::make_unique<RestoreHandle>();
    BY_HANDLE_FILE_INFORMATION info{};
    const auto result=OpenRestoreDirectory(parent,*handle,info);
    if(!result.ok())return result;
    leases.push_back(std::move(handle));
    const auto next=parent.parent_path();
    if(next.empty() || next==parent)return {};
    parent=next;
  }
}
bool SealedStage(const StagedRestore &stage) {
  return stage.validation && stage.stagingRoot==stage.validation->root &&
      stage.payloadDir==stage.validation->payload && stage.profileCount==stage.validation->profiles &&
      stage.sharedLinks==stage.validation->sharedLinks && stage.payloadDir.parent_path()==stage.stagingRoot &&
      ComponentEquals(stage.payloadDir.filename(),L"Sites");
}
std::wstring EntryClient(const fs::path &relative) {
  auto it=relative.begin();
  if(it==relative.end() || !ComponentEquals(*it,L"Sites") || ++it==relative.end())return {};
  return it->wstring();
}
using Children=std::map<fs::path,std::vector<const RestoreValidationEntry*>>;
// Bind each ancestor continuously. Refuse to descend through a changed object
// or remove any name outside the reviewed tree, even on interrupted cleanup.
bool RemoveReviewedNode(const fs::path &root,const RestoreValidationEntry &node,
                        const Children &children,RestoreHashContext &hash) {
  const bool directory=(node.information.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
  const fs::path path=CtRestoreIo::Path(node.relative.empty()?root:root/node.relative);
  RestoreHandle file(CreateFileW(path.c_str(),GENERIC_READ|DELETE|FILE_WRITE_ATTRIBUTES,
      FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|
      (directory?FILE_FLAG_BACKUP_SEMANTICS:0),nullptr));
  BY_HANDLE_FILE_INFORMATION info{};
  if(!file || GetFileType(file.value)!=FILE_TYPE_DISK || !GetFileInformationByHandle(file.value,&info) ||
     !SameRestoreIdentity(info,node.information) || info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT ||
     bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=directory)return false;
  if(directory) {
    const auto it=children.find(node.relative);
    if(it!=children.end())for(const auto *child:it->second)
      if(!RemoveReviewedNode(root,*child,children,hash))return false;
  } else {
    if(info.nNumberOfLinks!=1 || !SameRestoreMetadata(info,node.information))return false;
    std::array<unsigned char,32> digest{};
    if(!hash.HashFile(file.value,digest).ok() || digest!=node.digest)return false;
  }
  if(info.dwFileAttributes&FILE_ATTRIBUTE_READONLY) {
    FILE_BASIC_INFO basic{};
    if(!GetFileInformationByHandleEx(file.value,FileBasicInfo,&basic,sizeof(basic)))return false;
    basic.FileAttributes&=~FILE_ATTRIBUTE_READONLY;
    if(!basic.FileAttributes)basic.FileAttributes=FILE_ATTRIBUTE_NORMAL;
    if(!SetFileInformationByHandle(file.value,FileBasicInfo,&basic,sizeof(basic)))return false;
  }
  FILE_DISPOSITION_INFO remove{TRUE};
  return SetFileInformationByHandle(file.value,FileDispositionInfo,&remove,sizeof(remove))!=FALSE;
}
bool RemoveReviewedStage(const StagedRestore &stage,const NameIndex &moved) {
  if(!SealedStage(stage))return false;
  Children children;
  const RestoreValidationEntry *root=nullptr;
  for(const auto &entry:stage.validation->entries) {
    if(entry.relative.empty())root=&entry;
    else if(!moved.contains(EntryClient(entry.relative)))
      children[entry.relative.parent_path()].push_back(&entry);
  }
  RestoreHashContext hash;
  return root && RemoveReviewedNode(stage.stagingRoot,*root,children,hash);
}
struct MergeMove {
  RestoreHandle incoming,original;
  fs::path from,to,old,backup;
  bool sent=false,displaced=false;
  std::vector<RestoreValidationEntry> expected;
};
} // namespace

Result StagedClientNames(const StagedRestore &stage,std::vector<std::wstring> &names) {
  try {
    names.clear();
    if(!SealedStage(stage))return ChangedClient();
    NameIndex index;
    for(const auto &entry:stage.validation->entries) {
      if(!ComponentEquals(entry.relative.parent_path(),L"Sites"))continue;
      const auto client=entry.relative.filename().wstring();
      if(!(entry.information.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
         !Detail::IsValidClientDirectoryName(client) || !index.emplace(client,0).second)
        return Failure(E_INVALIDARG,L"The backup contains invalid or ambiguous client names.");
    }
    if(index.size()!=stage.profileCount)return ChangedClient();
    for(const auto &pair:index)names.push_back(pair.first);
    return {};
  } catch(const std::exception &e) {return Failure(E_FAIL,Widen(e.what()));}
}
Result InspectRestoreTarget(const fs::path &live,std::wstring_view name,
                            std::optional<BY_HANDLE_FILE_INFORMATION> &existing) {
  existing.reset();
  try {
    if(!Detail::IsValidClientDirectoryName(name))return ChangedClient();
    const fs::path path=live/name;
    if(RestorePathMissing(path))return {};
    RestoreHandle directory;
    BY_HANDLE_FILE_INFORMATION info{};
    const auto bound=OpenRestoreDirectory(path,directory,info);
    if(!bound.ok())return bound;
    WIN32_FIND_DATAW found{};
    const HANDLE search=FindFirstFileW(path.c_str(),&found);
    if(search==INVALID_HANDLE_VALUE)return ChangedClient();
    FindClose(search);
    if(!client_name_comparison::EqualIgnoringCase(name,found.cFileName))
      return Failure(E_INVALIDARG,L"A client name conflicts with a Windows short-name alias.");
    existing=info;
    return {};
  } catch(const std::exception &e) {return Failure(E_FAIL,Widen(e.what()));}
}
Result DiscardStagedRestore(const StagedRestore &stage) {
  try {
    if(!SealedStage(stage))return ChangedClient();
    std::vector<std::unique_ptr<RestoreHandle>> leases;
    auto check=PinMergeAncestors(stage.stagingRoot.parent_path(),leases);
    if(!check.ok())return check;
    check=VerifyRestoreSnapshot(stage);
    if(!check.ok())return check;
    if(!RemoveReviewedStage(stage,{}))
      return Failure(E_FAIL,L"Some staging files could not be removed safely.");
    return {};
  } catch(const std::exception &e) {return Failure(E_FAIL,Widen(e.what()));}
}

namespace {
// An empty recovery path requests a read-only check of the selected names.
// Do not keep a second copy of the file inventory during preview.
Result PlanMerge(const StagedRestore &stage,const fs::path &live,const fs::path &recovery,
                 const std::vector<RestoreChoice> &choices,
                 std::vector<std::unique_ptr<MergeMove>> &moves,NameIndex &sources,bool &needRecovery) {
  if(choices.empty() || choices.size()>stage.profileCount)return ChangedClient();
  std::vector<std::wstring> names;
  auto check=StagedClientNames(stage,names);
  if(!check.ok())return check;
  NameIndex targets;
  for(const auto &row:choices) {
    const size_t index=moves.size();
    if(!Detail::IsValidClientDirectoryName(row.source) || !Detail::IsValidClientDirectoryName(row.target) ||
       !Detail::IsNewClientTargetPathWithinLegacyBudget(live,row.target) ||
       !sources.emplace(row.source,index).second || !targets.emplace(row.target,index).second ||
       (row.replace && !client_name_comparison::EqualIgnoringCase(row.source,row.target)))
      return Failure(E_INVALIDARG,L"Each selected client needs a unique, valid name within the Windows path limit.");
    auto m=std::make_unique<MergeMove>();
    m->from=stage.payloadDir/row.source;
    m->to=live/row.target;
    m->old=m->to;
    m->backup=recovery/row.target;
    needRecovery|=row.replace.has_value();
    moves.push_back(std::move(m));
  }
  size_t clientRoots=0;
  for(const auto &entry:stage.validation->entries) {
    const auto name=EntryClient(entry.relative);
    const auto it=sources.find(name);
    if(it==sources.end())continue;
    if(name!=choices[it->second].source)return ChangedClient();
    auto &m=*moves[it->second];
    RestoreValidationEntry local=entry;
    local.relative.clear();
    auto part=entry.relative.begin();++part;++part;
    for(;part!=entry.relative.end();++part)local.relative/=*part;
    const auto target=local.relative.empty()?m.to:m.to/local.relative;
    if(!Detail::IsTargetPathWithinLegacyBudget(target,(entry.information.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0))
      return Failure(HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE),L"The chosen name would make a restored path too long.");
    if(local.relative.empty())++clientRoots;
    if(!recovery.empty())m.expected.push_back(std::move(local));
  }
  if(clientRoots!=choices.size())return ChangedClient();
  return {};
}
} // namespace

Result ValidateMergeDestinations(const StagedRestore &stage,const fs::path &currentSitesDir,
                                 const std::vector<RestoreChoice> &choices) {
  try {
    fs::path live;
    if(!TryNormalizeAbsolute(currentSitesDir,live) || !ComponentEquals(live.filename(),L"Sites"))
      return Failure(E_INVALIDARG,L"The restore destination path could not be determined.");
    std::vector<std::unique_ptr<MergeMove>> moves;
    NameIndex sources;
    bool needRecovery=false;
    return PlanMerge(stage,live,{},choices,moves,sources,needRecovery);
  } catch(const std::exception &e) {return Failure(E_FAIL,Widen(e.what()));}
}

Result MergeStagedRestore(const StagedRestore &stage,const fs::path &currentSitesDir,
                          const fs::path &recoveryDir,const std::vector<RestoreChoice> &choices,
                          RestoreCommitGuard guard,void *user,bool *previousClientsInRecovery) {
  if(previousClientsInRecovery)*previousClientsInRecovery=false;
  std::vector<std::unique_ptr<RestoreHandle>> ancestors;
  RestoreHandle stageLease,payload,liveLease,liveSentinel,recoveryLease,recoverySentinel;
  RestoreHandle payloadSentinel;
  std::vector<std::unique_ptr<MergeMove>> moves;
  NameIndex sources;
  bool committed=false;
  fs::path recovery;
  // A failed selective restore can leave a brand-new, empty recovery
  // directory. Remove it only if we can bind the same directory again.
  // Windows refuses the disposition if any entry remains.
  auto releaseEmptyRecovery=[&]() noexcept {
    if(!recoveryLease)return;
    BY_HANDLE_FILE_INFORMATION before{},after{};
    if(!GetFileInformationByHandle(recoveryLease.value,&before))return;
    recoverySentinel.reset();
    recoveryLease.reset();
    RestoreHandle empty(CreateFileW(recovery.c_str(),DELETE|FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!empty || !GetFileInformationByHandle(empty.value,&after) ||
       !(after.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
       (after.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) || !SameRestoreIdentity(before,after))return;
    FILE_DISPOSITION_INFO remove{TRUE};
    SetFileInformationByHandle(empty.value,FileDispositionInfo,&remove,sizeof(remove));
  };
  auto rollback=[&](Result error) {
    bool complete=true;
    for(auto it=moves.rbegin();it!=moves.rend();++it) {
      auto &m=**it;
      try {
        if(m.sent) {
          if(RenameRestoreDirectory(m.incoming.value,m.from).ok())m.sent=false;
          else complete=false;
        }
        if(m.displaced) {
          if(!m.sent && RenameRestoreDirectory(m.original.value,m.old).ok())m.displaced=false;
          else complete=false;
        }
      } catch(...) {complete=false;}
      if(m.displaced && previousClientsInRecovery)*previousClientsInRecovery=true;
    }
    if(complete)releaseEmptyRecovery();
    else error.details+=L"\n\nA move could not be reversed safely. Review Sites, staging and recovery before continuing.";
    return error;
  };
  try {
    const auto live=fs::absolute(currentSitesDir).lexically_normal();
    recovery=fs::absolute(recoveryDir).lexically_normal();
    if(!SealedStage(stage) || choices.empty() || choices.size()>stage.profileCount ||
       live.parent_path()!=stage.stagingRoot.parent_path() || live.parent_path()!=recovery.parent_path() ||
       !ComponentEquals(live.filename(),L"Sites") || ComponentEquals(live.filename(),stage.stagingRoot.filename()) ||
       ComponentEquals(live.filename(),recovery.filename()) || !RestorePathMissing(recovery))
      return Failure(E_INVALIDARG,L"Choose clients in distinct staging, live and recovery folders.");
    auto check=PinMergeAncestors(live.parent_path(),ancestors);
    if(!check.ok())return check;
    BY_HANDLE_FILE_INFORMATION info{};
    check=OpenRestoreDirectory(stage.stagingRoot,stageLease,info);
    if(!check.ok())return check;
    check=OpenRestoreDirectory(stage.payloadDir,payload,info);
    if(!check.ok())return check;
    check=VerifyRestoreSnapshot(stage);
    if(!check.ok())return check;
    bool needRecovery=false;
    check=PlanMerge(stage,live,recovery,choices,moves,sources,needRecovery);
    if(!check.ok())return check;
    // Validate every action before changing the live namespace. No-upsert
    // targets are vacant even if a short name resolves to an existing item.
    const auto checkTargets=[&]() -> Result {
      for(size_t i=0;i<moves.size();++i) {
        auto &m=*moves[i];const auto &row=choices[i];
        if(m.expected.empty() || !m.expected.front().relative.empty())return ChangedClient();
        std::optional<BY_HANDLE_FILE_INFORMATION> found;
        auto result=InspectRestoreTarget(live,row.target,found);
        if(!result.ok())return result;
        if(found.has_value()!=row.replace.has_value() ||
           (found && !SameRestoreIdentity(*found,*row.replace)))return ChangedClient();
        if(found) {
          WIN32_FIND_DATAW file{};
          HANDLE search=FindFirstFileW(m.to.c_str(),&file);
          if(search==INVALID_HANDLE_VALUE)return ChangedClient();
          FindClose(search);
          m.old=live/file.cFileName;
          m.backup=recovery/file.cFileName;
          std::wstring message;
          if(!Detail::IsTreeTargetWithinLegacyPathBudget(m.old,m.backup,&message))
            return Failure(HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE),
                           L"The selected client would exceed the recovery path limit. "+message);
        }
      }
      return {};
    };
    check=checkTargets();
    if(!check.ok())return check;
    if(guard) {
      std::wstring reason;
      if(!guard(user,reason))return Failure(HRESULT_FROM_WIN32(ERROR_BUSY),
          reason.empty()?L"Close the affected browsers and try again.":reason);
    }
    check=VerifyRestoreSnapshot(stage);
    if(!check.ok())return check;
    if(RestorePathMissing(live) && !CreateDirectoryW(live.c_str(),nullptr))
      return Failure(HRESULT_FROM_WIN32(GetLastError()),L"The Sites directory could not be created.");
    const auto pinDestination=[](const fs::path &parent,RestoreHandle &lease,RestoreHandle &sentinel) {
      BY_HANDLE_FILE_INFORMATION identity{};
      auto result=OpenRestoreDirectory(parent,lease,identity,false,false,false);
      if(!result.ok())return result;
      result=KeepRestoreParentNonempty(parent,sentinel);
      if(!result.ok())return result;
      return AllowRestoreParentWrites(parent,lease);
    };
    check=pinDestination(live,liveLease,liveSentinel);
    if(!check.ok())return check;
    check=checkTargets();
    if(!check.ok())return check;
    for(size_t i=0;i<moves.size();++i) {
      auto &m=*moves[i];
      check=OpenRestoreDirectory(m.from,m.incoming,info,true);
      if(!check.ok())return check;
      if(!SameRestoreMetadata(info,m.expected.front().information))return ChangedClient();
      if(choices[i].replace) {
        check=OpenRestoreDirectory(m.old,m.original,info,true);
        if(!check.ok())return check;
        if(!SameRestoreIdentity(info,*choices[i].replace))return ChangedClient();
      }
    }
    if(needRecovery) {
      if(!CreateDirectoryW(recovery.c_str(),nullptr))
        return Failure(HRESULT_FROM_WIN32(GetLastError()),L"The recovery folder could not be reserved.");
      check=pinDestination(recovery,recoveryLease,recoverySentinel);
      if(!check.ok())return rollback(check);
    }
    // Keep the staging parent protected even when its last client is moved.
    // The temporary guard is delete-on-close and is outside every client.
    check=KeepRestoreParentNonempty(stage.payloadDir,payloadSentinel);
    if(!check.ok())return rollback(check);
    for(auto &move:moves) {
      auto &m=*move;
      if(m.original) {
        check=RenameRestoreDirectory(m.original.value,m.backup);
        if(!check.ok())return rollback(check);
        m.displaced=true;
      }
      check=RenameRestoreDirectory(m.incoming.value,m.to);
      if(!check.ok())return rollback(check);
      m.sent=true;
    }
    for(auto &move:moves) {
      std::vector<RestoreValidationEntry> actual;
      check=CaptureRestoreTree(move->to,actual,true);
      if(!check.ok())return rollback(check);
      if(!SameRestoreTree(move->expected,actual))return rollback(ChangedClient());
    }
    committed=true;
    if(previousClientsInRecovery)*previousClientsInRecovery=needRecovery;
    payloadSentinel.reset();payload.reset();stageLease.reset();
    if(!RemoveReviewedStage(stage,sources))
      return {S_OK,L"Uninstalled staging items were retained at "+stage.stagingRoot.wstring()+L"."};
    return {};
  } catch(const std::exception &e) {
    if(committed)return {S_OK,L"Check for retained staging items at "+stage.stagingRoot.wstring()+L"."};
    return rollback(Failure(E_FAIL,Widen(e.what())));
  }
}
