// Native, synthetic-only client links, setup and selective restore checks.
// Use a new short direct child of the compile-bound fixture parent.
#include "../ClientSetup.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#ifndef CTSPACES_LINKS_FIXTURE_PARENT
#error Set LinksFixtureRootHeader to a generated header defining CTSPACES_LINKS_FIXTURE_PARENT.
#endif
HRESULT CtBackupTestCreateGuid(GUID *identity) {return CoCreateGuid(identity);}
namespace {
namespace fs=std::filesystem;
using namespace client_links;
using namespace CtBackup;
unsigned checks=0;
void Check(bool ok,const char *what) {
  if(!ok)throw std::runtime_error(what);
  ++checks;std::cout<<"PASS "<<what<<std::endl;
}
void Check(const Result &result,const char *what) {
  if(!result.ok())std::wcerr<<result.details<<L" [0x"<<std::hex<<result.code<<L"]\n";
  Check(result.ok(),what);
}
void Demand(bool ok,const std::wstring &why,const char *what) {
  if(!ok)std::wcerr<<why<<L"\n";
  Check(ok,what);
}
fs::path Reserve(const wchar_t *arg) {
  const fs::path parent(CTSPACES_LINKS_FIXTURE_PARENT),path(arg);
  if(!parent.is_absolute() || parent!=parent.lexically_normal() || path.parent_path()!=parent ||
     path!=path.lexically_normal() || path.filename().native().size()>12 ||
     !Detail::IsValidClientDirectoryName(path.filename().native()))throw std::runtime_error("Invalid test path");
  std::wstring why;client_deletion_safety::BoundTree guard;
  if(!guard.CaptureNamespace(parent,why) || !CreateDirectoryW(path.c_str(),nullptr))
    throw std::runtime_error("A fresh private fixture is required");
  return path;
}
void Put(const fs::path &path,const std::string &bytes) {
  fs::create_directories(path.parent_path());
  if(!client_setup::NewFile(path,bytes))throw std::runtime_error("Create synthetic input");
}
std::string Get(const fs::path &path) {
  std::ifstream stream(path,std::ios::binary);
  if(!stream)throw std::runtime_error("Read test input");
  return {std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
}
bool Reject(void *,std::wstring &why) {why=L"Busy";return false;}
const Book local{{L"ITG",L"https://portal.example.test/organizations/42",Icon::Book,true},
                 {L"AT",L"https://tickets.example.test/search?client=42#open",Icon::Ticket,false}};
const Book global{{L"Kaseya",L"https://one.example.test/login?companyName=Example%20Company&uuid=aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee",Icon::Globe,true}};
void Tests(const fs::path &root) {
  const auto data=root/L"a",sites=data/L"Sites",alpha=sites/L"Alpha",beta=sites/L"Beta";
  const auto archive=root/L"backup.7z",setup=root/L"review.ctsetup";
  const auto dest=root/L"b",live=dest/L"Sites";
  Put(alpha/L"ctSpaces-client-notes.txt","private-notes-marker");
  Put(alpha/L"Browsers/edge/Profile/Default/Cookies","private-session-marker");
  Put(beta/L"ctSpaces-client-notes.txt","beta-notes");
  // A long existing file can fit its staged and original names, yet be too
  // long after resolving a Keep both conflict with a numbered suffix.
  const auto tail=std::wstring(82,L'x')+L"/"+std::wstring(80,L'y');
  Put(alpha/tail,"nested");
  Put(sites/L"Excluded/client.txt","not selected");
  std::wstring why;
  Snapshot client,shared,other;
  Demand(Load(alpha,client,why) && client.links.empty(),why,"empty client list");
  Snapshot stale=client;
  const auto writer=[](const fs::path &folder) {
    return CreateFileW(folder.c_str(),FILE_ADD_FILE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
  };
  {
    File clientWriter(writer(alpha)),sitesWriter(writer(sites)),rootWriter(writer(data));
    Check(clientWriter.h!=INVALID_HANDLE_VALUE && sitesWriter.h!=INVALID_HANDLE_VALUE &&
          rootWriter.h!=INVALID_HANDLE_VALUE,"compatible directory writers on client and ancestors");
    Demand(Save(client,local,why),why,"first link save with a verified Browsers sibling");
    Demand(Load(data,shared,why,true) && Save(shared,global,why),why,"shared link first save with Sites sibling");
    File busy(CreateFileW((alpha/fileName).c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr));
    Check(busy.h!=INVALID_HANDLE_VALUE && !Save(client,global,why),"busy link target cannot fall back to sibling");
  }
  Check(Get(alpha/fileName)==client.bytes && Get(data/fileName)==shared.bytes,"writers leave exact committed bytes");
  {
    const auto blank=root/L"empty";
    fs::create_directory(blank);
    File held(writer(blank));
    Snapshot missing;
    Check(held.h!=INVALID_HANDLE_VALUE && Load(blank,missing,why) && !Save(missing,local,why) &&
          fs::is_empty(blank),"no safe sibling, no newly created files");
    Put(blank/L"ctSpaces-client-v2","verified-marker");
    bool invoked=false;
    const auto mutation=[&](const fs::path &,std::wstring &){invoked=true;return false;};
    constexpr std::wstring_view badAnchors[]={L"..\\a"};
    Check(!config_persistence::MutateRawFileAtomically(blank/fileName,mutation,64,true,&why,badAnchors) &&
          !invoked && !fs::exists(blank/fileName),"no ancestor traversal in first-save guard");
    Check(!config_persistence::MutateRawFileAtomically(blank/fileName,mutation,64,false,&why,clientAnchors) &&
          !invoked && !fs::exists(blank/fileName),"even a valid sibling cannot override require-existing");
    Check(!config_persistence::MutateRawFileAtomically(blank/fileName,mutation,64,true,&why) &&
          !invoked && !fs::exists(blank/fileName),"default raw publisher remains target-only");
    fs::create_hard_link(blank/L"ctSpaces-client-v2",root/L"linked-marker");
    Check(!Save(missing,local,why) && !fs::exists(blank/fileName) &&
          Get(root/L"linked-marker")=="verified-marker","multiply linked marker refused without side effects");
  }
  Check(!Save(stale,global,why) && Get(alpha/fileName)==client.bytes,"stale editor cannot replace links");
  Demand(Load(data,shared,why,true) && Save(shared,global,why),why,"update all-client list");
  Demand(Load(data,other,why,true) && other.links==global,why,"exact percent-encoded query preserved");
  auto combined=ForClient(local,global);
  Check(combined.size()==3 && combined[0].link==local[0] && combined[2].shared,"client primary wins over shared primary");
  Book override=global;override[0].label=L"KASEYA";override[0].url=L"https://local.example.test/";
  Check(ForClient(override,global).size()==1 && !ForClient(override,global)[0].shared,"same-name local link overrides shared");
  for(const auto *bad:{L"javascript:alert(1)",L"file:///C:/example",L"mailto:test@example.test",
      L"https://user:pass@portal.example.test/",L"https://bad.example.test/\nnext",
      L"https://a.example.test/\" --arg",L"\\\\server\\test",L"https://%40example.test/",
      L" https://a.example.test/",L"https://a.example.test/ "})Check(!ValidUrl(bad),"non-web or ambiguous address rejected");
  auto exact=std::wstring(L"https://host.example.test/?");
  exact.resize(maxUrl,L'a');
  Check(ValidUrl(exact) && !ValidUrl(exact+L'a'),"address length boundary and overflow");
  Book limit;
  for(size_t i=0;i<maxLinks;++i)limit.push_back({L"Link "+std::to_wstring(i),exact});
  std::string bounded;
  Check(Encode(limit,bounded,why) && !Encode(limit,bounded,why,true),"all-client manifest bound is separate from local link limit");
  limit.push_back({L"One more",exact});
  Check(!Encode(limit,bounded,why),"count overflow refused");
  Book invalid=local;invalid.push_back(local[0]);
  Check(!Valid(invalid,why),"duplicate favorites refused");
  Book decoded;
  Check(!Decode(client.bytes+"x",decoded,why) && !Decode(client.bytes.substr(0,9),decoded,why),"bad length or trailing data refused");
  Snapshot moved;
  Demand(Load(beta,moved,why),why,"bind second client");
  fs::rename(beta,sites/L"Original");
  fs::create_directory(beta);
  Check(!Save(moved,local,why) && !fs::exists(beta/fileName),"replaced folder blocked");
  fs::rename(beta,sites/L"Other");fs::rename(sites/L"Original",beta);
  const auto pixels=std::string(client_setup::iconBytes,'\x7f');
  client_setup::Package list{{L"Alpha",1,pixels,local},{L"Beta",3,{},global}};
  std::string bytes;
  Demand(client_setup::Encode(list,bytes,why),why,"serialize setup");
  Check(bytes.find("private-")==bytes.npos && bytes.find("Cookies")==bytes.npos &&
        bytes.find("ctSpaces-client-notes")==bytes.npos,"setup excludes notes and browser files");
  client_setup::Package parsed;
  Check(!client_setup::Decode(bytes+"X",parsed,why),"setup trailing input refused");
  Check(!client_setup::Decode(bytes.substr(0,bytes.size()-1),parsed,why),"incomplete setup refused");
  auto invalidList=list;invalidList[1].name=L"ALPhA";
  Check(!client_setup::Encode(invalidList,bytes,why),"case-insensitive setup collision rejected");
  invalidList[1].name=L"..\\Nested";
  Check(!client_setup::Encode(invalidList,bytes,why),"invalid client name rejected");
  invalidList=list;invalidList[0].browser=4;
  Check(!client_setup::Encode(invalidList,bytes,why),"unrecognized browser refused");
  invalidList=list;invalidList[0].pixels+="X";
  Check(!client_setup::Encode(invalidList,bytes,why),"arbitrary icon payload refused");
  Check(!client_setup::Write(data/L"inside.ctsetup",list,sites,why),"no setup output inside managed data");
  Demand(client_setup::Write(setup,list,sites,why),why,"publish setup");
  Demand(client_setup::Read(setup,parsed,why) && parsed==list,why,"read exact setup");
  Check(Get(setup)==bytes,"exact original setup file");
  Check(!ValidateBackupDestination(sites,setup).ok(),"normal backups still require .7z");
  BackupOptions options;
  options.selectedClientNames=std::vector<std::wstring>{L"Alpha",L"Beta"};
  options.sharedLinks=shared.bytes;
  Check(CreateValidated7zBackup(sites,archive,"synthetic",nullptr,nullptr,options),"create selected backup with shared links");
  auto stageAt=[&](std::wstring name){
    auto folder=dest/name;fs::create_directories(folder);
    StagedRestore stage;
    Check(StageValidated7zRestore(archive,folder,nullptr,nullptr,stage),"stage archive");
    return stage;
  };
  auto stage=stageAt(L"stage1");
  std::vector<std::wstring> names;
  Check(StagedClientNames(stage,names).ok() && names==std::vector<std::wstring>{L"Alpha",L"Beta"},"exact backup selection");
  Check(stage.sharedLinks==shared.bytes && Get(stage.payloadDir/L"Alpha"/fileName)==client.bytes,
        "both link scopes survived archive");
  const auto nameLen=Detail::kLegacyMaximumFilePathCharacters-live.native().size()-2-tail.size();
  const auto fits=std::wstring(nameLen,L'A');
  const auto over=fits+L" (2)";
  Check(Detail::IsNewClientTargetPathWithinLegacyBudget(live,over) &&
        (live/fits/tail).native().size()==Detail::kLegacyMaximumFilePathCharacters,
        "fixture exceeds the limit only for a nested path after renaming");
  Check(ValidateMergeDestinations(stage,live,{{L"Alpha",fits}}),"preview accepts exact path limit");
  Check(ValidateMergeDestinations(stage,live,{{L"Beta",L"Beta"}}),"skipped client does not affect the selected paths");
  Check(ValidateMergeDestinations(stage,live,{{L"Alpha",over}}).code==HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) &&
        !fs::exists(live/over) && Get(stage.payloadDir/L"Alpha"/tail)=="nested",
        "preview refuses an overlong keep-both path without changing the stage");
  Check(MergeStagedRestore(stage,live,dest/L"long",{{L"Alpha",over}}).code==HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) &&
        !fs::exists(live/over) && !fs::exists(dest/L"long"),"commit independently rejects the overlong name");
  Check(!ValidateMergeDestinations(stage,live,{{L"Missing",L"Missing"}}).ok() &&
        !ValidateMergeDestinations(stage,live,{{L"Alpha",L"../Away"}}).ok(),
        "preview refuses missing sources and invalid destinations");
  auto altered=stage;altered.sharedLinks.clear();
  Check(!MergeStagedRestore(altered,live,dest/L"tampered",{{L"Alpha",L"Alpha"}}).ok() &&
        !fs::exists(live/L"Alpha"),"edited shared link seal cannot enter merge");
  Check(!DiscardStagedRestore(altered).ok() && fs::exists(stage.payloadDir),"shared-link changes invalidate seal");
  Check(DiscardStagedRestore(stage),"cancel removes only reviewed stage");
  Check(!fs::exists(stage.stagingRoot),"cancel leaves no staging folder");
  Put(live/L"Alpha/keep","existing");
  Put(live/L"Local/data","unrelated");
  std::optional<BY_HANDLE_FILE_INFORMATION> old;
  Check(InspectRestoreTarget(live,L"alpha",old).ok() && old.has_value(),"case-insensitive conflict detection");
  auto merge=[&](std::wstring name,std::vector<RestoreChoice> plan,RestoreCommitGuard guard=nullptr) {
    return MergeStagedRestore(stage,live,dest/name,plan,guard);
  };
  stage=stageAt(L"stage2");
  Check(!merge(L"rec1",{{L"Alpha",L"Alpha"}}).ok(),"add cannot overwrite existing client");
  Check(!merge(L"rec1",{{L"Alpha",L"Local",old}}).ok(),"replacement must keep name");
  Check(!merge(L"rec1",{{L"Alpha",L"../Away"}}).ok(),"invalid restore target blocked");
  Check(!merge(L"rec1",{{L"Alpha",L"Beta"},{L"Beta",L"BETA"}}).ok(),"ambiguous merge targets blocked");
  Check(!merge(L"rec1",{{L"Beta",L"Beta"}},Reject).ok() && !fs::exists(live/L"Beta"),"precommit guard blocks merge");
  Check(merge(L"rec1",{{L"Beta",L"Beta"}}),"merge adds missing clients");
  Check(Get(live/L"Alpha/keep")=="existing" && Get(live/L"Beta/ctSpaces-client-notes.txt")=="beta-notes" &&
        Get(live/L"Local/data")=="unrelated" && !fs::exists(stage.stagingRoot) && !fs::exists(dest/L"rec1"),
        "merge leaves existing clients and removes reviewed leftovers");
  stage=stageAt(L"stage3");
  Check(merge(L"rec2",{{L"Alpha",L"Alpha (2)"}}),"keep both under distinct name");
  Check(Get(live/L"Alpha (2)"/fileName)==client.bytes && Get(live/L"Alpha/keep")=="existing","keep both preserves originals");
  stage=stageAt(L"stage4");
  fs::rename(live/L"Alpha",live/L"Moved");Put(live/L"Alpha/keep","swapped");
  Check(!merge(L"rec3",{{L"Alpha",L"Alpha",old}}).ok() && Get(live/L"Alpha/keep")=="swapped",
        "reviewed destination identity rechecked");
  Check(InspectRestoreTarget(live,L"Alpha",old),"bind replacement");
  FailRestoreRenameForTest(3);
  Check(!merge(L"rec4",{{L"Alpha",L"Alpha",old},{L"Beta",L"Copy Beta"}}).ok() &&
        Get(live/L"Alpha/keep")=="swapped" && fs::exists(stage.payloadDir/L"Alpha") &&
        !fs::exists(live/L"Copy Beta"),"later move failure rolls back earlier replacements");
  Check(!fs::exists(dest/L"rec4"),"complete rollback leaves no empty recovery directory");
  stage=stageAt(L"stage5");
  bool retained=false;
  Check(MergeStagedRestore(stage,live,dest/L"rec5",{{L"Alpha",L"Alpha",old}},nullptr,nullptr,&retained),
        "explicitly replace one client");
  Check(retained && Get(dest/L"rec5/Alpha/keep")=="swapped" && Get(live/L"Local/data")=="unrelated" &&
        Get(live/L"Alpha/ctSpaces-client-notes.txt")=="private-notes-marker" &&
        Get(live/L"Alpha/Browsers/edge/Profile/Default/Cookies")=="private-session-marker",
        "recovery contains only original and full backup carries profile data");
  stage=stageAt(L"stage6");
  Put(stage.payloadDir/L"Alpha/extra","unreviewed");
  Check(!DiscardStagedRestore(stage).ok() && Get(stage.payloadDir/L"Alpha/extra")=="unreviewed","changed stage retained");
  const fs::path clean=root/L"clean";
  fs::create_directories(clean/L"stg");
  Demand(client_setup::Stage(clean/L"stg",parsed,stage,why),why,"prepare setup clients");
  Check(MergeStagedRestore(stage,clean/L"Sites",clean/L"rec",{{L"Alpha",L"Alpha"},{L"Beta",L"Beta"}}),"import to fresh collection");
  const auto imported=clean/L"Sites/Alpha";
  Check(Get(imported/fileName)==client.bytes && !fs::exists(imported/L"Browsers") &&
        !fs::exists(imported/L"ctSpaces-client-notes.txt") && client_setup::Browser(imported,0)==1 &&
        Get(imported/L"client.ico").size()==22+40+4096+128,"fresh sign-in, named links, icon and browser preserved");
  const auto oldArchive=root/L"old.7z";
  Check(CreateValidated7zBackup(sites,oldArchive,"synthetic",nullptr,nullptr),"create original format");
  fs::create_directory(clean/L"old");
  Check(StageValidated7zRestore(oldArchive,clean/L"old",nullptr,nullptr,stage),"read original format");
  Check(stage.sharedLinks.empty(),"old format has no all-client links");
  Check(CommitStagedRestore(stage,clean/L"Sites",clean/L"oldrec"),"explicit replace-all retains existing behavior");
  Check(Get(clean/L"Sites/Excluded/client.txt")=="not selected" && fs::exists(clean/L"oldrec/Beta"),"replace-all collection and recovery");
}
} // namespace
int wmain(int argc,wchar_t **argv) {
  if(argc!=3 || wcscmp(argv[1],L"--headless"))return 2;
  try {
    Tests(Reserve(argv[2]));
    std::cout<<"CHECKS="<<checks<<"\nREGRESSION_PASSED=1\n";
    return 0;
  } catch(const std::exception &e) {
    std::cout<<"FAIL "<<e.what()<<"\n";return 1;
  }
}
