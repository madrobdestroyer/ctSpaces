// Native, synthetic-only client links, setup and selective restore checks.
// Use a new short direct child of the compile-bound fixture parent.
#include "../ClientSetup.h"
#include "../BrowserBookmarkStorage.h"
#include "../ClientWorkspace.h"
#include "../ClientLinkImport.h"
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
const Book local{{L"Docs",L"https://portal.example.test/organizations/42",Icon::Book,true},
                 {L"Tickets",L"https://tickets.example.test/search?client=42#open",Icon::Ticket,false}};
const Book global{{L"Portal",L"https://signin.example.test/start?org=Example%20Company&view=team",Icon::Globe,true}};
namespace work=client_workspace;
void WorkspaceTests(const Snapshot &client,const Snapshot &shared) {
  const auto items=ForClient(client.links,shared.links);
  const auto path=client.path.parent_path()/work::fileName;
  std::wstring why;
  work::Record empty;
  Demand(work::Load(client,empty,why),why,"read first-use workspace without writing");
  const auto initial=work::Resolve(empty,items);
  Check(initial.needsReview && initial.profile && !initial.notes && initial.rows.empty() &&
        !fs::exists(path),"first use offers just the profile and requires a save");
  work::Settings all;
  Check(items.size()==3 && !work::Bind({},items,all),"empty selection cannot be saved");
  bool roundTrip=true;
  for(unsigned mask=1;mask<32;++mask) {
    work::Selection selection;
    selection.profile=(mask&1)!=0;selection.notes=(mask&2)!=0;
    for(size_t i=0;i<items.size();++i)if(mask&(4u<<i))selection.rows.push_back(i);
    work::Record copy;
    roundTrip&=work::Bind(selection,items,all) && work::Encode(all,copy.original) &&
               work::Decode(copy.original,copy.settings);
    const auto read=work::Resolve(copy,items);
    roundTrip&=!read.needsReview && read.profile==selection.profile &&
               read.notes==selection.notes && read.rows==selection.rows;
  }
  Check(roundTrip,"all 31 nonempty profile, Notes and local/shared link combinations");
  work::Settings bad;
  auto unsafe=items;unsafe[0].link.url=L"file:///C:/test";
  Check(!work::Bind({false,false,{0}},unsafe,bad) && !work::Bind({false,false,{42}},items,bad)
        && !work::Bind({false,false,{0,0}},items,bad),"unsafe, missing and duplicate workspace rows refused");
  work::Menu full;
  work::Selection every;
  for(size_t i=0;i<work::maxItems;++i) {
    auto item=items.front();item.link.label=std::wstring(45,L'\u5916')+std::to_wstring(i);
    item.shared=i>=maxLinks;full.push_back(item);every.rows.push_back(i);
  }
  work::Record many;
  Check(work::Bind(every,full,bad) && work::Encode(bad,many.original) &&
        work::Decode(many.original,many.settings) && work::Resolve(many,full).rows==every.rows,
        "both full lists and long Unicode names fit the workspace format");
  Demand(work::Save(client,empty,all,why),why,"save a workspace with both link scopes");
  work::Record saved;
  Demand(work::Load(client,saved,why) && !saved.needsRepair,why,"read saved workspace");
  const auto &wire=saved.original;
  Check(wire==Get(path) && wire.find("https:")==wire.npos && wire.find("uuid")==wire.npos,
        "workspace references do not duplicate work URLs");
  Check(!work::Save(client,empty,all,why) && Get(path)==wire,"stale workspace editor blocked");
  Check(!work::Save(shared,empty,all,why) && !work::Load(shared,empty,why),
        "workspaces cannot target the all-client directory");
  {
    File held(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr));
    Check(held.h!=INVALID_HANDLE_VALUE && !work::Load(client,empty,why) &&
          !work::Save(client,saved,all,why),"busy workspace refused without fallback");
  }
  auto changed=items;
  changed[0].link.primary=false;changed[0].link.label=L"docs";
  std::reverse(changed.begin(),changed.end());
  Check(!work::Resolve(saved,changed).needsReview,"case, favorite and order changes preserve destinations");
  changed[1].link.url+=L"x";
  const auto addressEdit=work::Resolve(saved,changed);
  Check(addressEdit.needsReview && addressEdit.rows==std::vector<size_t>{0,2},
        "a changed address requires review with only unchanged links checked");
  changed=items;changed.front().shared=true;
  Check(work::Resolve(saved,changed).needsReview && work::Resolve(saved,ForClient(local,{})).needsReview,
        "scope changes and missing shared links require review");
  auto invalid=wire;invalid[4]=4;
  auto tooMany=wire;tooMany[8]=static_cast<char>(work::maxItems+1);
  auto invalidScope=wire;invalidScope[19]=2;
  bool strict=!work::Decode(wire+"x",bad) && !work::Decode(invalid,bad) &&
      !work::Decode(tooMany,bad) && !work::Decode(invalidScope,bad) &&
      !work::Decode(std::string(work::maxBytes+1,'x'),bad);
  for(size_t n=0;n<wire.size();++n)strict&=!work::Decode(std::string_view(wire).substr(0,n),bad);
  Check(strict,"workspace parsing rejects all truncations, oversized and malformed records");
  work::Record damaged{all,"corrupt",true};
  auto review=work::Resolve(damaged,items);
  Check(review.needsReview && review.rows.empty() && !review.profile && !review.notes,
        "invalid workspace selects no actions");
}
void BookmarkTests(const fs::path &root) {
  namespace bm=client_bookmarks;
  using bm::Node;
  using bm::Tree;
  const Tree edge{{0,0,0,L"Tools",{}},{0,0,1,L"Help & \"Support\"",L"https://help.example.test/?a=1&b=2#home"},
                  {0,0,1,L"Tools",{}},{0,0,2,L"日本語",L"https://city.example.test/"},
                  {0,0,0,L"Tools",{}},{0,0,1,L"",L"https://third.example.test/"},
                  {0,1,0,L"Other",L"http://localhost:8080/site"},{0,2,0,L"Mobile",L"https://mobile.example.test/"}};
  const Tree ff{{3,3,0,L"Menu",{}},{3,3,1,L"Admin",L"https://admin.example.test/"}};
  auto both=edge;
  both.insert(both.end(),ff.begin(),ff.end());
  std::wstring why;
  std::string bytes;
  Tree parsed;
  Check(bm::Valid(both) && bm::Count(both)==6,"valid browser folders, duplicate names, titles and nested web addresses");
  Demand(bm::Encode(both,bytes,why) && bm::Decode(bytes,parsed,why) && parsed==both,why,"bookmark tree round trip keeps order and browser");
  for(size_t i=0;i<bytes.size();++i)if(bm::Decode(std::string_view(bytes).substr(0,i),parsed,why))throw std::runtime_error("truncated bookmark accepted");
  Check(!bm::Decode(bytes+"x",parsed,why) && parsed==both,"every truncation and trailing input rejected");
  for(auto address:{L"file:///private",L"javascript:bad()",L"https://u:p@admin.example.test",L"chrome://flags",L"data:text/html,unsafe"}) {
    auto bad=edge;bad[1].url=address;
    Check(!bm::Valid(bad),"non-web or embedded identity refused");
  }
  auto bad=edge;bad[1].depth=2;Check(!bm::Valid(bad),"child cannot skip a folder");
  bad=edge;bad[1].browser=2;Check(!bm::Valid(bad),"child cannot jump browsers");
  bad=edge;bad[1].root=1;Check(!bm::Valid(bad),"child cannot jump roots");
  bad=edge;bad[0].root=7;Check(!bm::Valid(bad),"unknown root refused");
  bad=edge;bad[1].title=L"misleading\u202e.exe";Check(!bm::Valid(bad),"unsafe title refused");
  auto filtered=bm::Filter(both,[](const Node &,size_t i){return i==3 || i==5;});
  Check(filtered==Tree{edge[0],edge[2],edge[3],edge[4],edge[5]},"individual review drops unused branches but retains each ancestor once");
  Check(bm::Filter(both,[](const Node &,size_t){return false;}).empty(),"no excluded URL or folder name survives review");
  for(unsigned b:{0u,1u,2u}) {
    auto tree=edge;for(auto &e:tree)e.browser=b;
    const auto output=root/(L"browser"+std::to_wstring(b));
    Put(output/L"Default"/L"Bookmarks","starter");
    Demand(bm::SeedFreshSlot(output,b,tree,why),why,"create clean Chromium bookmarks in a new slot");
    bm::Capture capture;
    Demand(bm::ReadSlot(output,b,capture,why) && capture.tree==tree && !capture.skipped,why,"reopen generated Chromium bookmarks, roots and UTF-8 names");
    Put(output/L"Default"/L"AccountBookmarks",R"json({"roots":{"bookmark_bar":{"children":[{"name":"Do not copy","type":"url","url":"javascript:alert(1)"},{"name":"Work","type":"url","url":"https://work.example.test/","meta_info":{"private":"private-marker"}}]}}})json");
    Demand(bm::ReadSlot(output,b,capture,why) && capture.skipped==1 && bm::Count(capture.tree)==6,why,"account bookmarks included and non-web entries omitted");
    Check(bm::Encode(capture.tree,bytes,why) && bytes.find("private-marker")==bytes.npos && bytes.find("javascript:")==bytes.npos,"no browser metadata in setup");
  }
  const auto firefox=root/L"firefox";
  fs::create_directory(firefox);
  Demand(bm::SeedFreshSlot(firefox,3,ff,why),why,"fresh Firefox slot uses an initial Places bookmark backup");
  const auto payload=Get(fs::directory_iterator(firefox/L"bookmarkbackups")->path());
  Check(payload.find("menu________")!=payload.npos && payload.find("text/x-moz-place")!=payload.npos &&
        payload.find("admin.example.test")!=payload.npos,"Firefox root and URI restored without a profile database");
  sqlite3 *db=nullptr;
  const auto place=firefox/L"places.sqlite";
  Check(sqlite3_open16(place.c_str(),&db)==SQLITE_OK,"reserve a synthetic Firefox database");
  const char *sql="CREATE TABLE moz_bookmarks(id INTEGER PRIMARY KEY,type INTEGER,fk INTEGER,parent INTEGER,position INTEGER,title TEXT,guid TEXT);"
                  "CREATE TABLE moz_places(id INTEGER PRIMARY KEY,url TEXT);"
                  "INSERT INTO moz_places VALUES (3,'https://admin.example.test/'),(9,'https://history-only.example.test/');"
                  "INSERT INTO moz_bookmarks VALUES(1,2,NULL,0,0,'','toolbar_____'),(2,2,NULL,0,1,'','menu________'),"
                  "(3,2,NULL,2,0,'Menu','testfolder__'),(4,1,3,3,0,'Admin','testsite____');";
  Check(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)==SQLITE_OK && sqlite3_close(db)==SQLITE_OK,"create ordered synthetic Firefox browser records");
  bm::Capture capture;
  Demand(bm::ReadSlot(firefox,3,capture,why) && capture.tree==ff,why,"Firefox transfers only referenced bookmarks, never browsing history");
  Put(firefox/L"places.sqlite-wal","pending");
  Check(!bm::ReadSlot(firefox,3,capture,why),"uncheckpointed Firefox data cannot give a stale setup");
  client_setup::Package pkg{{L"Browser QA",0,{},{},both}},received;
  Demand(client_setup::Encode(pkg,bytes,why) && bytes.starts_with(client_setup::withBookmarks) &&
         client_setup::Decode(bytes,received,why) && received==pkg,why,"setup v2 contains only the reviewed typed data");
  const auto stageRoot=root/L"setup";fs::create_directory(stageRoot);
  CtBackup::StagedRestore staged;
  Demand(client_setup::Stage(stageRoot,received,staged,why),why,"staging verifies the bookmark allowlist");
  const auto client=staged.payloadDir/L"Browser QA";
  Demand(bm::ReadPending(client,0,parsed,bytes,why) && parsed==edge,why,"Edge pending bookmarks transfer again before first open");
  bm::RetirePending(client,0,bytes+"stale");
  Check(Get(client/bm::pendingNames[0])==bytes,"changed pending file left intact");
  bm::RetirePending(client,0,bytes);
  Check(!fs::exists(client/bm::pendingNames[0]) && fs::exists(client/bm::pendingNames[3]),"only committed browser consumes its pending file");
  // Suggestions only name approved entries in this client's own link set.
  pkg.front().links=local;
  pkg.front().openLinks={0,1};
  Demand(client_setup::Encode(pkg,bytes,why) && bytes.starts_with(client_setup::withStartup) &&
         bytes.find("CTW1")==std::string::npos && client_setup::Decode(bytes,received,why) &&
         received==pkg,why,"setup v3 contains only reviewed link indexes alongside favorites");
  const auto approved=bytes;
  for(unsigned invalid:{0u,2u,0xffffffffu}) {
    auto changed=approved;
    std::memcpy(changed.data()+changed.size()-4,&invalid,4);
    Check(!client_setup::Decode(changed,received,why) && received==pkg,
          "repeated or out-of-bounds automatic link refused without replacing preview");
  }
  Check(!client_setup::Decode(approved.substr(0,approved.size()-1),received,why) &&
        !client_setup::Decode(approved+"X",received,why),"only complete exact v3 accepted");
  auto badPackage=pkg;badPackage.front().openLinks.insert(2);
  Check(!client_setup::Encode(badPackage,bytes,why),"dangling automatic link cannot be written");
  client_setup::Files files;
  Demand(client_setup::Contents(received.front(),files,why) && !files.contains(work::fileName),
         why,"incoming automatic suggestions are inert by default");
  auto filteredClient=received.front();
  client_setup::FilterLinks(filteredClient,true,{0},filteredClient.openLinks);
  Check(filteredClient.links.size()==1 && filteredClient.links[0]==local[1] &&
        filteredClient.openLinks==std::set<size_t>{0},"removing first item shifts the reviewed link only");
  auto plain=received.front();
  client_setup::FilterLinks(plain,true,{0},{0});
  Check(plain.links==filteredClient.links && plain.openLinks.empty(),"excluded choice cannot start a different URL");
  client_setup::FilterLinks(plain,false,{},plain.openLinks);
  Check(plain.links.empty() && plain.openLinks.empty(),"unchecking saved links clears automatic choices");
  const auto reviewRoot=root/L"approved-setup";
  fs::create_directory(reviewRoot);
  CtBackup::StagedRestore reviewed;
  Demand(client_setup::Stage(reviewRoot,{filteredClient},reviewed,why,client_setup::StartupConsent::Reviewed),
         why,"typed reviewed launch choices survive sealed staging");
  work::Record saved;
  const auto reviewedPath=reviewRoot/L"Sites"/filteredClient.name;
  saved.original=Get(reviewedPath/work::fileName);
  Check(work::Decode(saved.original,saved.settings) && saved.settings.profile && !saved.settings.notes &&
        saved.settings.links.size()==1 && !saved.settings.links[0].shared,
        "only client profile plus approved local reference, never sender's Notes selection");
  const auto menu=ForClient(filteredClient.links,global);
  const auto resolved=work::Resolve(saved,menu);
  Check(!resolved.needsReview && resolved.rows.size()==1 &&
        !menu.at(resolved.rows.front()).shared && menu.at(resolved.rows.front()).link==local[1],
        "reviewed address survives a different all-client primary link moving to the top");
  filteredClient.links.front().url=L"https://changed.example.test/";
  Check(work::Resolve(saved,ForClient(filteredClient.links,global)).needsReview,"imported address changes require a new review");
  pkg.front().openLinks.clear();
  pkg.front().links.clear();
  pkg.front().bookmarks.clear();
  Check(client_setup::Encode(pkg,bytes,why) && bytes.starts_with(client_setup::magic) &&
        client_setup::Decode(bytes,received,why) && received==pkg,"empty bookmark selection writes backward-compatible v1");
}
void ExistingLinkTests(const fs::path &root) {
  namespace li=client_link_import;
  using Kind=li::Kind;
  const auto data=root/L"existing",live=data/L"Sites",folder=live/L"East";
  const auto cookie=folder/L"Browsers/edge/Profile/Default/Cookies";
  const auto bookmarks=cookie.parent_path()/L"Bookmarks";
  const auto notes=folder/L"ctSpaces-client-notes.txt",prefs=folder/client_setup::preference;
  const auto ws=folder/work::fileName;
  Put(cookie,"original-session");Put(bookmarks,"recipient-bookmarks");Put(notes,"private");Put(prefs,"3");
  Put(folder/L"client.ico","original-icon");Put(folder/L"ctSpaces-favorites-firefox","queued");
  Put(data/L"config.ini","local-settings");
  std::wstring why;
  Snapshot here,shared;
  Demand(Load(folder,here,why) && Save(here,local,why) && Load(data,shared,why,true) && Save(shared,global,why),
         why,"prepare existing client and a separate all-client link");
  const auto settings=[&](const Snapshot &book) {
    work::Record cur;
    Demand(work::Load(book,cur,why),why,"read saved startup choices for existing client");
    return cur;
  };
  work::Settings previous;
  Demand(work::Bind({false,true,{1}},ForClient(here.links,shared.links),previous) &&
         work::Save(here,settings(here),previous,why),why,"existing profile off, Notes and AT on");
  const std::string oldWorkspace=Get(ws);
  const auto matches=[&](){
    return Get(cookie)=="original-session" && Get(bookmarks)=="recipient-bookmarks" &&
           Get(notes)=="private" && Get(prefs)=="3" && Get(folder/L"client.ico")=="original-icon" &&
           Get(folder/L"ctSpaces-favorites-firefox")=="queued" && Get(data/L"config.ini")=="local-settings" &&
           Get(data/fileName)==shared.bytes;
  };
  const Link newDocs{L"docs",L"https://docs.example.test/organizations/37",Icon::Book,true};
  client_setup::Client incoming{L"east",0,std::string(client_setup::iconBytes,'x'),
     {newDocs,{L"Help desk",local[1].url,Icon::Globe},{L"One",global[0].url,Icon::Link},
      {L"Ticket",L"https://desk.example.test/customer/2",Icon::Ticket},
      {L"Alias",newDocs.url,Icon::Server}}, {}, {1,2,4}};
  li::Plan plan;
  client_setup::Client view;
  Demand(li::Review(live,here.parent,shared,incoming,view,plan,why),why,"match the correct folder ignoring case");
  Check(view.links.size()==4 && view.links[0].label==L"docs (2)" && view.links[1].label==L"Tickets" &&
        view.links[2].label==L"Portal" && view.openLinks==li::Indices{0,2} && view.pixels.empty() &&
        plan.kinds==std::vector<Kind>{Kind::Separate,Kind::Opens,Kind::Saved,Kind::Add},
        "keep a different Docs, reuse local and shared URLs, collapse aliases and already-opening links");
  li::Counts wrote;
  const li::Indices none,omit{3},checked{0,1,2,3};
  const li::Pick accepted{omit,checked,true};
  const auto expected=li::Count(plan,view,accepted);
  Check(expected.links==1 && expected.opening==2,"count only new links and eligible, checked startup suggestions");
  const auto run=[&](li::Phase phase) {return li::Apply(live,shared,view,plan,accepted,phase,wrote,why);};
  Demand(run(li::Phase::Check),why,"preflight accepted additions");
  Check(!wrote.Changed() && Get(folder/fileName)==here.bytes && Get(ws)==oldWorkspace && matches(),
        "preview and preflight make no changes");
  {
    File lock(CreateFileW(ws.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    Check(lock.h!=INVALID_HANDLE_VALUE && !run(li::Phase::Check) && !run(li::Phase::Save) &&
          !wrote.Changed() && Get(folder/fileName)==here.bytes,"busy startup file stops both writes");
  }
  // Combined import prepares only the missing client. Publishing its folder
  // must not invalidate an independently reviewed existing destination.
  const client_setup::Client west{L"West",1,{},local,{}, {0}};
  const auto setupRoot=data/L"mixed";
  fs::create_directories(setupRoot);
  StagedRestore staging;
  Demand(client_setup::Stage(setupRoot,{west},staging,why,client_setup::StartupConsent::Reviewed),
         why,"mixed setup stages only the missing client");
  Check(fs::exists(staging.payloadDir/L"West") && !fs::exists(staging.payloadDir/L"East") &&
        !fs::exists(live/L"West") && Get(ws)==oldWorkspace && matches(),"staging leaves both live targets untouched");
  Demand(run(li::Phase::Check) && !wrote.Changed(),why,"repeat the existing link check after staging");
  Check(MergeStagedRestore(staging,live,data/L"mixed-recovery",{{L"West",L"West"}}),
        "promote only the new folder, without a replacement identity");
  Snapshot added;
  Demand(Load(live/L"West",added,why),why,"read new client separately from existing links");
  const auto westSettings=settings(added);
  Check(westSettings.settings.profile && !westSettings.settings.notes && westSettings.settings.links.size()==1 &&
        westSettings.settings.links[0].label==L"Docs" && client_setup::Browser(live/L"West",0)==1 &&
        !fs::exists(live/L"West/Browsers") && !fs::exists(live/L"West/ctSpaces-client-notes.txt"),
        "new client receives approved startup and setup metadata only");
  Check(Get(ws)==oldWorkspace && Get(folder/fileName)==here.bytes && matches() && li::CheckShared(shared,why),
        "adding a missing client leaves existing metadata unchanged until the link save");
  Demand(run(li::Phase::Save),why,"save approved links on a client with its own browser and Notes choices");
  Check(Get(live/L"West"/work::fileName)==westSettings.original && Get(live/L"West"/fileName)==added.bytes,
        "updating existing links leaves the new client exactly as approved");
  Check(wrote.links==1 && wrote.opening==2 && matches(),"only reviewed metadata can change");
  Snapshot updated;
  Demand(Load(folder,updated,why),why,"reopen existing client links");
  Check(updated.links.size()==3 && updated.links[0]==local[0] && updated.links[1]==local[1] &&
        updated.links[2]==view.links[0] && !updated.links[2].primary,"keep original icons and primary, omit unchecked link");
  const auto now=settings(updated);
  const auto resolved=work::Resolve(now,ForClient(updated.links,shared.links));
  Check(!resolved.needsReview && resolved.notes && !resolved.profile && resolved.rows.size()==3 &&
        now.settings.links.front().label==L"Tickets" && now.settings.links.back().shared,
        "add approved startup URLs without changing the Notes-only profile choice or sharing scope");
  Check(!run(li::Phase::Save) && !wrote.Changed(),"reject a reused confirmation after a successful update");
  incoming.links.erase(incoming.links.begin()+3);
  incoming.openLinks={1,2,3};
  Demand(li::Review(live,here.parent,shared,incoming,view,plan,why),why,"review the same addresses a second time");
  Check(view.openLinks.empty() && !li::Count(plan,view,accepted).Changed() && run(li::Phase::Save) &&
        !wrote.Changed() && Get(ws)==now.original && Get(folder/fileName)==updated.bytes,
        "repeat does not duplicate links, rewrite files or reenable old settings");
  const auto blank=live/L"Blank";
  Put(blank/L"ctSpaces-client-v2","marker");
  Snapshot first;
  Demand(Load(blank,first,why),why,"client with no previous links or startup metadata");
  incoming={L"Blank",2,{},local,{}, {0,1}};
  Demand(li::Review(live,first.parent,shared,incoming,view,plan,why),why,"read suggestions for a new link list");
  const li::Indices removeFirst{0};
  Check(li::Apply(live,shared,view,plan,{removeFirst,checked,false},li::Phase::Save,wrote,why) &&
        wrote.links==1 && !wrote.opening && !fs::exists(blank/work::fileName),
        "unapproved suggestions add manual links only");
  Demand(li::Review(live,first.parent,shared,incoming,view,plan,why),why,"review a previously manual link");
  const auto before=Get(blank/fileName);
  Demand(li::Apply(live,shared,view,plan,{removeFirst,checked,true},li::Phase::Save,wrote,why),why,
         "approve one existing URL without adding the skipped first link");
  const auto fresh=settings(first);
  Check(wrote.links==0 && wrote.opening==1 && before==Get(blank/fileName) && fresh.settings.profile &&
        !fresh.settings.notes && fresh.settings.links.size()==1 && fresh.settings.links[0].label==L"Tickets",
        "startup-only changes preserve the original default profile launch and exact link file");
  Demand(li::Review(live,first.parent,shared,incoming,view,plan,why),why,"review before concurrent workspace changes");
  Demand(work::Save(first,fresh,{true,false,{}},why),why,"another editor updated startup");
  Check(!run(li::Phase::Save) && !wrote.Changed() && before==Get(blank/fileName),"decline stale startup preview");
  Demand(li::Review(live,first.parent,shared,incoming,view,plan,why),why,"review before concurrent shared changes");
  Snapshot replaced=shared;
  Demand(Save(replaced,{},why),why,"another editor updated a shared link");
  Check(!run(li::Phase::Save) && !wrote.Changed() && before==Get(blank/fileName),"decline a changed shared menu");
  Demand(Save(replaced,global,why),why,"restore synthetic shared menu");
  Demand(Load(blank,first,why) && Save(first,global,why),why,"another editor updated local links");
  Check(!run(li::Phase::Save) && !wrote.Changed() && first.bytes==Get(blank/fileName),"decline changed local links");
  Check(!li::Review(live,here.parent,shared,incoming,view,plan,why),"do not retarget review to another existing client");
  const auto broken=live/L"Broken";
  Put(broken/work::fileName,"corrupt");
  incoming.name=L"Broken";
  Snapshot brokenBook;
  Check(Load(broken,brokenBook,why) && !li::Review(live,brokenBook.parent,shared,incoming,view,plan,why) &&
        !fs::exists(broken/fileName) && Get(broken/work::fileName)=="corrupt","unreadable startup choices are preserved");
  const auto full=live/L"Full";
  Put(full/L"ctSpaces-client-v2","marker");
  Book many;
  for(unsigned i=0;i<maxLinks;++i)many.push_back({L"Link "+std::to_wstring(i),L"https://desk.example.test/"+std::to_wstring(i)});
  incoming.name=L"Full";
  Snapshot limit;
  Demand(Load(full,limit,why) && Save(limit,many,why) && li::Review(live,limit.parent,shared,incoming,view,plan,why),
         why,"read client at link quota");
  Check(!run(li::Phase::Check) && !run(li::Phase::Save) && Get(full/fileName)==limit.bytes && !fs::exists(full/work::fileName),
        "quota checked before adding anything");
  const auto moved=live/L"Moved";
  Put(moved/L"ctSpaces-client-v2","marker");
  incoming.name=L"Moved";
  Snapshot old;
  Demand(Load(moved,old,why) && li::Review(live,old.parent,shared,incoming,view,plan,why),why,
         "capture identity before replacement");
  fs::rename(moved,live/L"Retained");
  Put(moved/L"ctSpaces-client-v2","replacement");
  Check(!run(li::Phase::Save) && !wrote.Changed() && !fs::exists(moved/fileName) && matches(),
        "a replacement folder with the same name cannot receive the prior client's links");
  auto longName=std::wstring(43,L'x')+L"\U0001F680"+L"abc";
  auto shortened=li::SeparateName(longName,{},{},{});
  Check(Clean(shortened,maxLabel) && shortened.ends_with(L" (2)"),"numbering a conflicting long name preserves surrogate pairs");
}

void Tests(const fs::path &root) {
  ExistingLinkTests(root);
  BookmarkTests(root);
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
  WorkspaceTests(client,shared);
  auto combined=ForClient(local,global);
  Check(combined.size()==3 && combined[0].link==local[0] && combined[2].shared,"client primary wins over shared primary");
  Book override=global;override[0].label=L"PORTAL";override[0].url=L"https://local.example.test/";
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
  Check(!work::Save(moved,{},work::Settings{true,false,{}},why) && !fs::exists(beta/work::fileName),
        "workspace refuses a replaced client folder");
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
  Check(Get(stage.payloadDir/L"Alpha"/work::fileName)==Get(alpha/work::fileName) &&
        !fs::exists(stage.payloadDir/L"Beta"/work::fileName),"full backup preserves only the configured client's workspace");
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
  Check(!fs::exists(imported/work::fileName),"setup import cannot silently configure a workspace");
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
