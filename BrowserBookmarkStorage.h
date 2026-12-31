#pragma once
#include "ClientBookmarks.h"
#include <map>
#include <set>
#include <format>
#include <roapi.h>
#include <winsqlite/winsqlite3.h>
#pragma push_macro("min")
#pragma push_macro("max")
#pragma push_macro("GetObject")
#undef min
#undef max
#undef GetObject
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#pragma pop_macro("GetObject")
#pragma pop_macro("max")
#pragma pop_macro("min")
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"winsqlite3.lib")

// These readers operate only inside a validated ctSpaces browser slot.
// The only output written to a slot is a fresh, locally generated tree, while
// that slot is still private staging. Never patch an existing profile.
namespace client_bookmarks {
namespace fs=std::filesystem;
namespace json=winrt::Windows::Data::Json;
inline constexpr size_t maxSource=32u*1024*1024;
inline constexpr const wchar_t *chromiumRoots[]{L"bookmark_bar",L"other",L"synced"};
inline constexpr const wchar_t *firefoxRoots[]{L"toolbar_____",L"unfiled_____",L"mobile______",L"menu________"};
struct Apartment {
  HRESULT status=RoInitialize(RO_INIT_MULTITHREADED);
  Apartment(){if(FAILED(status) && status!=RPC_E_CHANGED_MODE)winrt::throw_hresult(status);}
  ~Apartment(){
    if(SUCCEEDED(status)) {
      // Release cached WinRT activation factories before tearing down the
      // last apartment, including between headless import/export calls.
      winrt::clear_factory_cache();
      RoUninitialize();
    }
  }
};
struct Capture {
  Tree tree;
  size_t skipped=0;
  size_t visited=0;
  void Visit(unsigned depth) {
    if(++visited>maxNodes || depth>maxDepth)throw std::length_error("Bookmark limit");
  }
  static std::wstring Title(std::wstring value) {
    const size_t begin=value.find_first_not_of(L" \r\n\t");
    if(begin==value.npos)return {};
    value=value.substr(begin,value.find_last_not_of(L" \r\n\t")-begin+1);
    return client_links::Clean(value,maxTitle)?value:std::wstring{};
  }
  void Site(unsigned browser,unsigned shelf,unsigned depth,const std::wstring &title,const std::wstring &url) {
    if(!client_links::ValidUrl(url)){++skipped;return;}
    tree.push_back({browser,shelf,depth,Title(title),url});
  }
  template<class Children>
  void Folder(unsigned browser,unsigned shelf,unsigned depth,const std::wstring &title,Children populate) {
    const auto index=tree.size();
    tree.push_back({browser,shelf,depth,Title(title),{}});
    populate();
    if(tree.size()==index+1)tree.pop_back();
  }
};
inline void ChromiumChildren(const json::JsonArray &nodes,unsigned browser,unsigned root,
                             unsigned depth,Capture &capture) {
  const auto count=nodes.Size();
  for(uint32_t i=0;i<count;++i) {
    capture.Visit(depth);
    const auto obj=nodes.GetObjectAt(i);
    const auto type=obj.GetNamedString(L"type");
    const auto title=std::wstring(obj.GetNamedString(L"name",L""));
    if(type==L"url")capture.Site(browser,root,depth,title,std::wstring(obj.GetNamedString(L"url")));
    else if(type==L"folder")capture.Folder(browser,root,depth,title,[&]{
      ChromiumChildren(obj.GetNamedArray(L"children"),browser,root,depth+1,capture);
    });
    else ++capture.skipped;
  }
}
inline bool ParseChromium(std::string_view bytes,unsigned browser,Capture &capture,std::wstring &why) {
  if(bytes.starts_with("\xef\xbb\xbf"))bytes.remove_prefix(3);
  try {
    if(bytes.empty() || bytes.size()>maxSource || browser>=firefox ||
       !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),nullptr,0))
      return Error(why,L"Invalid browser bookmark text.");
    Apartment apartment;
    const auto data=json::JsonObject::Parse(winrt::to_hstring(bytes));
    const auto roots=data.GetNamedObject(L"roots");
    if(!roots.HasKey(L"bookmark_bar"))return Error(why,L"The bookmarks bar is missing.");
    for(unsigned i=0;i<3;++i)if(roots.HasKey(chromiumRoots[i]))
      ChromiumChildren(roots.GetNamedObject(chromiumRoots[i]).GetNamedArray(L"children"),browser,i,0,capture);
    return true;
  }catch(...) {return Error(why,L"Browser favorites could not be read or exceed the setup limits.");}
}
inline bool Missing(const fs::path &path) {
  return GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
}
inline bool ReadChromium(const fs::path &profile,unsigned browser,Capture &capture,std::wstring &why) {
  const fs::path root=profile/L"Default";
  if(Missing(root))return true;
  client_deletion_safety::BoundTree pin;
  if(!pin.CaptureNamespace(root,why))return false;
  for(const auto *name:{L"Bookmarks",L"AccountBookmarks"}) {
    std::string bytes;
    if(!client_links::ReadBytes(root/name,maxSource,bytes,true,why))return false;
    if(!bytes.empty() && !ParseChromium(bytes,browser,capture,why))return false;
  }
  return pin.Verify(why);
}

// Firefox's Places database is opened immutable, under an exclusive writer /
// replacement guard. Never replay a journal, create sidecars or copy a database.
inline bool ReadFirefox(const fs::path &profile,Capture &capture,std::wstring &why) {
  const fs::path path=profile/L"places.sqlite";
  if(Missing(path))return true;
  auto unavailable=[&](){return Error(why,L"Close the client's Firefox browser and retry. Its bookmarks are busy or unavailable.");};
  client_links::File file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  BY_HANDLE_FILE_INFORMATION info{};
  if(!client_links::SafeFile(file.h,1024u*1024*1024,info) || !info.nFileSizeLow)return unavailable();
  for(auto suffix:{L"-wal",L"-journal"}) {
    const fs::path sidecar=path.wstring()+suffix;
    if(Missing(sidecar))continue;
    client_links::File side(CreateFileW(sidecar.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!client_links::SafeFile(side.h,0,info))return unavailable();
  }
  std::string uri="file:/";
  for(unsigned char ch:winrt::to_string(path.generic_wstring())) {
    if((ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9') ||
       ch=='/' || ch==':' || ch=='-' || ch=='_' || ch=='.')uri.push_back(static_cast<char>(ch));
    else uri+=std::format("%{:02X}",ch);
  }
  uri+="?immutable=1&mode=ro";
  struct Connection {
    sqlite3 *db=nullptr;
    sqlite3_stmt *statement=nullptr;
    int budget=3000;
    ~Connection(){sqlite3_finalize(statement);if(db)sqlite3_close(db);}
  } db;
  if(sqlite3_open_v2(uri.c_str(),&db.db,SQLITE_OPEN_READONLY|SQLITE_OPEN_URI|SQLITE_OPEN_PRIVATECACHE,nullptr)!=SQLITE_OK)
    return unavailable();
  sqlite3_limit(db.db,SQLITE_LIMIT_LENGTH,512*1024);
  sqlite3_progress_handler(db.db,10000,[](void *p)->int{return --*static_cast<int*>(p)<=0;},&db.budget);
  // Read only user bookmark nodes. No history, cookies, tags or annotations.
  constexpr char sql[]="SELECT b.id,b.parent,b.type,b.guid,b.title,p.url FROM moz_bookmarks b "
                       "LEFT JOIN moz_places p ON b.fk=p.id WHERE b.type IN (1,2) ORDER BY b.parent,b.position,b.id LIMIT 50017";
  if(sqlite3_prepare_v2(db.db,sql,-1,&db.statement,nullptr)!=SQLITE_OK)return unavailable();
  struct Entry {sqlite3_int64 id;bool folder;std::wstring title,url;};
  std::map<sqlite3_int64,std::vector<Entry>> branches;
  std::array<sqlite3_int64,4> roots{};
  int step=SQLITE_OK;size_t count=0,units=0;
  const auto text=[&](int index) {
    const auto data=static_cast<const wchar_t*>(sqlite3_column_text16(db.statement,index));
    const size_t length=data?static_cast<size_t>(sqlite3_column_bytes16(db.statement,index))/sizeof(wchar_t):0;
    if((units+=length)>maxSource/2)throw std::length_error("Bookmarks too large");
    return data?std::wstring(data,length):std::wstring{};
  };
  while((step=sqlite3_step(db.statement))==SQLITE_ROW) {
    if(++count>maxNodes+16)return unavailable();
    const auto id=sqlite3_column_int64(db.statement,0),parent=sqlite3_column_int64(db.statement,1);
    const bool folder=sqlite3_column_int(db.statement,2)==2;
    const auto guid=text(3);
    if(folder)for(size_t i=0;i<roots.size();++i)if(guid==firefoxRoots[i])roots[i]=id;
    branches[parent].push_back({id,folder,text(4),folder?std::wstring{}:text(5)});
  }
  if(step!=SQLITE_DONE || !roots[bar])return unavailable();
  std::set<sqlite3_int64> visited;
  auto walk=[&](const auto &self,sqlite3_int64 parent,unsigned root,unsigned depth)->void{
    if(!visited.insert(parent).second)throw std::runtime_error("Repeated bookmark folder");
    const auto it=branches.find(parent);
    if(it==branches.end())return;
    for(const auto &e:it->second) {
      capture.Visit(depth);
      if(e.folder)capture.Folder(firefox,root,depth,e.title,[&]{self(self,e.id,root,depth+1);});
      else capture.Site(firefox,root,depth,e.title,e.url);
    }
  };
  for(unsigned i=0;i<roots.size();++i)if(roots[i])walk(walk,roots[i],i,0);
  return true;
}
inline bool ReadSlot(const fs::path &profile,unsigned browser,Capture &out,std::wstring &why) {
  try {
    client_deletion_safety::BoundTree pin;
    Capture capture;
    if(browser>firefox || !pin.CaptureNamespace(profile,why) ||
       !(browser==firefox?ReadFirefox(profile,capture,why):ReadChromium(profile,browser,capture,why)) ||
       !pin.Verify(why) || !Valid(capture.tree))return false;
    out=std::move(capture);return true;
  }catch(...) {return Error(why,L"Could not review browser favorites safely.");}
}

// Build new records from typed fields. An untrusted setup cannot supply
// filenames, object keys, SQL, native JSON, sync GUIDs or startup arguments.
inline json::JsonObject NewNode(const std::wstring &title,const std::wstring &url,bool ff,
                                unsigned id,unsigned position) {
  json::JsonObject obj;
  const auto str=[&](const wchar_t *name,const std::wstring &s){
    obj.Insert(name,json::JsonValue::CreateStringValue(s));
  };
  const bool folder=url.empty();
  if(ff) {
    obj.Insert(L"id",json::JsonValue::CreateNumberValue(id));
    obj.Insert(L"index",json::JsonValue::CreateNumberValue(position));
    str(L"title",title);
    str(L"type",folder?L"text/x-moz-place-container":L"text/x-moz-place");
    if(!folder)str(L"uri",url);
  } else {
    str(L"id",std::to_wstring(id));
    str(L"name",title);
    str(L"type",folder?L"folder":L"url");
    if(!folder)str(L"url",url);
  }
  if(folder)obj.Insert(L"children",json::JsonArray{});
  return obj;
}
inline bool BuildNative(const Tree &tree,unsigned browser,std::string &out,std::wstring &why) {
  if(browser>firefox || tree.empty() || !Valid(tree) ||
     std::ranges::any_of(tree,[&](const Node &n){return n.browser!=browser;}))
    return Error(why,L"Bookmark folder selection is not valid for this browser.");
  try {
    Apartment apartment;
    const bool ff=browser==firefox;
    json::JsonObject data,roots;
    if(ff) {
      data=NewNode(L"",{},true,1,0);
      data.Insert(L"guid",json::JsonValue::CreateStringValue(L"root________"));
      data.Insert(L"root",json::JsonValue::CreateStringValue(L"placesRoot"));
    } else data.Insert(L"version",json::JsonValue::CreateNumberValue(1));
    unsigned next=10;
    for(unsigned i=0;i<(ff?4u:3u);++i) {
      auto top=NewNode(Shelf(Node{browser,i,0,{},{}}),{},ff,ff?i+2:i+1,i);
      std::vector<json::JsonArray> stack{top.GetNamedArray(L"children")};
      for(const auto &n:tree)if(n.root==i) {
        stack.resize(n.depth+1);
        auto child=NewNode(n.title,n.url,ff,next++,stack.back().Size());
        stack.back().Append(child);
        if(n.Folder())stack.push_back(child.GetNamedArray(L"children"));
      }
      if(ff) {
        top.Insert(L"guid",json::JsonValue::CreateStringValue(firefoxRoots[i]));
        data.GetNamedArray(L"children").Append(top);
      } else roots.Insert(chromiumRoots[i],top);
    }
    if(!ff)data.Insert(L"roots",roots);
    out=winrt::to_string(data.Stringify());
    if(out.size()<=maxSource)return true;
  }catch(...) {}
  return Error(why,L"Could not prepare the browser's bookmark file.");
}

// This runs only between creating a fresh slot and committing its directory.
// The first Firefox Places startup imports a JSON backup into an empty profile.
inline bool SeedFreshSlot(const fs::path &profile,unsigned browser,const Tree &tree,std::wstring &why) {
  std::string bytes;
  if(!BuildNative(tree,browser,bytes,why))return false;
  client_deletion_safety::BoundTree owner,folder;
  if(!owner.CaptureNamespace(profile,why))return false;
  fs::path target;
  if(browser==firefox) {
    const fs::path backups=profile/L"bookmarkbackups";
    if(!Missing(profile/L"places.sqlite") || !CreateDirectoryW(backups.c_str(),nullptr) ||
       !folder.CaptureNamespace(backups,why))return Error(why,L"Could not create a new Firefox bookmarks folder.");
    SYSTEMTIME date{};GetLocalTime(&date);
    target=backups/std::format(L"bookmarks-{:04}-{:02}-{:02}.json",date.wYear,date.wMonth,date.wDay);
  } else {
    if(!folder.CaptureNamespace(profile/L"Default",why))return false;
    target=profile/L"Default"/L"Bookmarks";
  }
  std::string before,check;
  if(!client_links::ReadBytes(target,maxSource,before,true,why) || (browser==firefox && !before.empty()) ||
     !client_links::Publish(target,bytes,maxSource,&before,why) ||
     !client_links::ReadBytes(target,maxSource,check,false,why) || bytes!=check ||
     !owner.Verify(why) || !folder.Verify(why))return Error(why,L"Could not verify the new browser bookmarks.");
  return true;
}

// Consume only the exact pending record that was staged, and only after
// committing its slot. A crash or changed file never rewrites a live browser.
inline void RetirePending(const fs::path &client,unsigned browser,const std::string &original) noexcept {
  if(original.empty() || browser>firefox)return;
  try {
    client_links::File file(CreateFileW((client/pendingNames[browser]).c_str(),GENERIC_READ|DELETE,0,nullptr,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if(!client_links::SafeFile(file.h,maxBytes,info) || info.nFileSizeLow!=original.size())return;
    std::string data(original.size(),'\0');
    DWORD count=0;
    if(!ReadFile(file.h,data.data(),info.nFileSizeLow,&count,nullptr) || count!=original.size() || data!=original)return;
    FILE_DISPOSITION_INFO disposition{TRUE};
    SetFileInformationByHandle(file.h,FileDispositionInfo,&disposition,sizeof(disposition));
  }catch(...) {}
}
} // namespace client_bookmarks
