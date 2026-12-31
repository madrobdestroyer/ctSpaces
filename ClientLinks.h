#pragma once

#include "BackupEngine.h"
#include "ClientDeletionSafety.h"
#include "ClientNameComparison.h"
#include "ConfigPersistence.h"
#include "WebAddress.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Separate, bounded records for the client and the PC. Never place launcher
// metadata inside a browser slot. Browser selection is independent of scope.
namespace client_links {
namespace fs = std::filesystem;
inline constexpr wchar_t fileName[] = L"ctSpaces-client-links";
// Only known direct children may protect a first metadata save in a folder
// already open for writing. Never choose an anchor from a user-supplied URL.
inline constexpr std::wstring_view clientAnchors[] = {
    L"ctSpaces-client-v2", L"Browsers", L"ctSpaces-client-notes.txt",
    L"ctSpaces-client-activity", fileName, L"ctSpaces-setup-browser", L"client.ico"};
inline constexpr std::wstring_view dataAnchors[] = {L"Sites", L"config.ini"};
inline constexpr size_t maxFile = 384 * 1024, maxShared = CtBackup::kMaxSharedLinksBytes;
inline constexpr size_t maxLabel = 48, maxUrl = 2048, maxLinks = 40;
inline constexpr size_t maxSetup = 32 * 1024 * 1024;
enum class Icon : unsigned { Link, Windows, Ticket, Book, Server, Globe };
struct Link {
  std::wstring label, url;
  Icon icon = Icon::Link;
  bool primary = false;
  bool operator==(const Link &) const = default;
};
using Book = std::vector<Link>;
inline bool Equal(std::wstring_view a, std::wstring_view b) {
  return CompareStringOrdinal(a.data(),static_cast<int>(a.size()),
             b.data(),static_cast<int>(b.size()),TRUE)==CSTR_EQUAL;
}
inline bool Error(std::wstring &why, const wchar_t *message) {
  why=message;return false;
}
inline bool Clean(std::wstring_view text, size_t limit) {
  if(text.empty() || text.size()>limit || iswspace(text.front()) || iswspace(text.back())) return false;
  for(wchar_t c:text)
    if(c<32 || (c>=127 && c<=159) || (c>=0x2028 && c<=0x202e) ||
       (c>=0x2066 && c<=0x2069) || c==0xfeff) return false;
  return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),
      static_cast<int>(text.size()),nullptr,0,nullptr,nullptr)>0;
}
inline std::wstring_view Authority(std::wstring_view url) {
  const auto start=url.find(L"://");
  if(start==url.npos)return {};
  url.remove_prefix(start+3);
  return url.substr(0,url.find_first_of(L"/?#"));
}
inline bool ValidUrl(std::wstring_view url) {
  if(!Clean(url,maxUrl) || !web_address::Valid(url,maxUrl))return false;
  const auto authority=Authority(url);
  // Accept web bookmarks only. Do not store userinfo, encoded host aliases,
  // shell paths or ambiguous browser command lines.
  return !authority.empty() && authority.find_first_of(L"@%")==authority.npos;
}
// There is deliberately no target, executable path, browser profile or
// command line in the record. All links use the regular Notes browser.
inline bool Valid(const Book &book,std::wstring &why) {
  if(book.size()>maxLinks)return Error(why,L"Use at most 40 links in each list.");
  bool primary=false;
  for(size_t i=0;i<book.size();++i) {
    const auto &link=book[i];
    if(!Clean(link.label,maxLabel))return Error(why,L"Enter a name of 1 to 48 characters without surrounding spaces.");
    if(!ValidUrl(link.url))return Error(why,L"Enter a complete HTTP or HTTPS address without embedded sign-in details.");
    if(link.icon>Icon::Globe || (link.primary && primary))
      return Error(why,L"Invalid icon or main link.");
    primary|=link.primary;
    for(size_t j=0;j<i;++j)
      if(Equal(link.label,book[j].label))return Error(why,L"Choose a distinct link name within this list.");
  }
  return true;
}
struct Item {
  Link link;
  bool shared=false;
  size_t index=0;
};
inline std::vector<Item> ForClient(const Book &local,const Book &shared) {
  std::vector<Item> result;
  for(size_t i=0;i<local.size();++i)result.push_back({local[i],false,i});
  for(size_t i=0;i<shared.size();++i){
    if(std::none_of(local.begin(),local.end(),[&](const Link& l){return Equal(l.label,shared[i].label);}))
      result.push_back({shared[i],true,i});
  }
  const auto first=std::find_if(result.begin(),result.end(),[](const Item &i){return i.link.primary;});
  if(first!=result.end())std::rotate(result.begin(),first,first+1);
  return result;
}

// Small versioned UTF-8 records. A bounded, length-delimited format preserves
// URLs verbatim, including query strings, fragments, ampersands and '='.
struct Writer {
  std::string bytes;
  void Number(unsigned n) {
    for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<char>((n>>(8*i))&255));
  }
  void Blob(std::string_view data) {
    Number(static_cast<unsigned>(data.size()));bytes.append(data);
  }
  void Text(std::wstring_view text) {
    const int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),
        static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
    std::string data(size,'\0');
    if(!size || !WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),
         static_cast<int>(text.size()),data.data(),size,nullptr,nullptr))
      throw std::runtime_error("Invalid text");
    Blob(data);
  }
};
struct Reader {
  std::string_view bytes;
  bool Number(unsigned &n) {
    if(bytes.size()<4)return false;
    n=0;
    for(unsigned i=0;i<4;++i)n|=static_cast<unsigned>(static_cast<unsigned char>(bytes[i]))<<(8*i);
    bytes.remove_prefix(4);return true;
  }
  bool Blob(std::string &out,size_t maxSize) {
    unsigned length;
    if(!Number(length) || length>maxSize || length>bytes.size())return false;
    out.assign(bytes.substr(0,length));bytes.remove_prefix(length);return true;
  }
  bool Text(std::wstring &out,size_t limit) {
    std::string text;
    if(!Blob(text,4*limit) || text.empty())return false;
    out.resize(limit);
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),
                      static_cast<int>(text.size()),out.data(),static_cast<int>(limit));
    if(!n)return false;
    out.resize(n);return Clean(out,limit);
  }
};
inline bool Encode(const Book &book,std::string &bytes,std::wstring &why,bool shared=false) {
  if(!Valid(book,why))return false;
  Writer w{"CTL1"};w.Number(static_cast<unsigned>(book.size()));
  for(const auto &link:book){
    w.Text(link.label);w.Text(link.url);
    w.Number(static_cast<unsigned>(link.icon));w.Number(link.primary);
  }
  if(w.bytes.size()>(shared?maxShared:maxFile))
    return Error(why,L"The shared links exceed the backup limit. Shorten the addresses or save fewer links for all clients.");
  bytes=std::move(w.bytes);return true;
}
inline bool Decode(std::string_view bytes,Book &out,std::wstring &why,bool shared=false) {
  const auto bad=[&](){return Error(why,L"The saved link list is incomplete or has an unknown format. It was left untouched.");};
  if(bytes.size()>(shared?maxShared:maxFile) || !bytes.starts_with("CTL1"))return bad();
  Reader r{bytes.substr(4)};unsigned count;
  if(!r.Number(count) || count>maxLinks)return bad();
  Book result;
  for(unsigned i=0;i<count;++i) {
    Link link;unsigned icon,primary;
    if(!r.Text(link.label,maxLabel) || !r.Text(link.url,maxUrl) ||
       !r.Number(icon) || !r.Number(primary) || primary>1)return bad();
    link.icon=static_cast<Icon>(icon);
    link.primary=primary!=0;
    result.push_back(std::move(link));
  }
  if(!r.bytes.empty())return bad();
  if(!Valid(result,why))return false;
  out=std::move(result);return true;
}

struct File {
  HANDLE h;
  explicit File(HANDLE value):h(value){}
  File(const File&)=delete;
  ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
inline bool SafeFile(HANDLE file,size_t limit,BY_HANDLE_FILE_INFORMATION &info){
  return file!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(file,&info) &&
      !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) &&
      info.nNumberOfLinks==1 && !info.nFileSizeHigh && info.nFileSizeLow<=limit;
}
// The caller holds a lease on the directory or uses a private atomic stage.
inline bool ReadBytes(const fs::path &path,size_t limit,std::string &bytes,
                      bool mayBeMissing,std::wstring &why) {
  File file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                        FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(file.h==INVALID_HANDLE_VALUE && mayBeMissing && GetLastError()==ERROR_FILE_NOT_FOUND) {
    bytes.clear();return true;
  }
  BY_HANDLE_FILE_INFORMATION info{};
  if(!SafeFile(file.h,limit,info) || !info.nFileSizeLow)
    return Error(why,L"The link or setup file is busy, empty, too large or unsafe. Check the file and try again.");
  bytes.resize(info.nFileSizeLow);
  DWORD received=0;
  return (ReadFile(file.h,bytes.data(),info.nFileSizeLow,&received,nullptr) &&
          received==info.nFileSizeLow) || Error(why,L"The complete link data could not be read.");
}
inline bool Publish(const fs::path &path,const std::string &value,size_t limit,
                    const std::string *expected,std::wstring &why,
                    std::span<const std::wstring_view> creationAnchors={},
                    const wchar_t *conflict=L"These links have changed. Reopen Configure links before saving.") {
  if(value.empty() || value.size()>limit)return Error(why,L"The new file is empty or exceeds its limit.");
  return config_persistence::MutateRawFileAtomically(path,
    [&](const fs::path &stage,std::wstring &error) {
      File file(CreateFileW(stage.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
      BY_HANDLE_FILE_INFORMATION info{};
      if(!SafeFile(file.h,limit,info))return Error(error,L"The staged file is not safe to update.");
      DWORD n=0;
      if(expected) {
        std::string old(info.nFileSizeLow,'\0');
        if(old.size()!=expected->size() ||
           (!old.empty() && (!ReadFile(file.h,old.data(),info.nFileSizeLow,&n,nullptr) ||
               n!=info.nFileSizeLow || old!=*expected)))
          return Error(error,conflict);
      }
      LARGE_INTEGER zero{};
      if(!SetFilePointerEx(file.h,zero,nullptr,FILE_BEGIN) ||
         !WriteFile(file.h,value.data(),static_cast<DWORD>(value.size()),&n,nullptr) ||
         n!=value.size() || !SetEndOfFile(file.h) || !FlushFileBuffers(file.h))
        return Error(error,L"The link data could not be saved completely.");
      return true;
    },limit,true,&why,creationAnchors);
}
struct Snapshot {
  Book links;
  std::string bytes;
  fs::path path;
  BY_HANDLE_FILE_INFORMATION parent{};
  bool shared=false;
};
inline bool DirectoryIdentity(const fs::path &path,BY_HANDLE_FILE_INFORMATION &info) {
  File dir(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
                      FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  return dir.h!=INVALID_HANDLE_VALUE && GetFileInformationByHandle(dir.h,&info) &&
         (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool Same(const BY_HANDLE_FILE_INFORMATION &a,const BY_HANDLE_FILE_INFORMATION &b){
  return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber && a.nFileIndexHigh==b.nFileIndexHigh && a.nFileIndexLow==b.nFileIndexLow;
}
inline bool Load(const fs::path &root,Snapshot &out,std::wstring &why,bool shared=false){
  client_deletion_safety::BoundTree pin;
  if(!pin.CaptureNamespace(root,why))return false;
  Snapshot next;next.shared=shared;next.path=root/fileName;
  if(!DirectoryIdentity(root,next.parent))return Error(why,L"The link folder is unavailable.");
  if(!ReadBytes(next.path,shared?maxShared:maxFile,next.bytes,true,why) ||
     (!next.bytes.empty() && !Decode(next.bytes,next.links,why,shared)) || !pin.Verify(why))return false;
  out=std::move(next);return true;
}
inline bool Save(Snapshot &source,const Book &next,std::wstring &why){
  std::string bytes;
  if(!Encode(next,bytes,why,source.shared))return false;
  client_deletion_safety::BoundTree pin;
  BY_HANDLE_FILE_INFORMATION identity{};
  const auto root=source.path.parent_path();
  if(!pin.CaptureNamespace(root,why) || !DirectoryIdentity(root,identity) || !Same(identity,source.parent))
    return Error(why,L"The client folder changed. Reopen the client before saving.");
  using Anchors=std::span<const std::wstring_view>;
  if(!Publish(source.path,bytes,source.shared?maxShared:maxFile,&source.bytes,why,
              source.shared?Anchors(dataAnchors):Anchors(clientAnchors)))return false;
  source.links=next;source.bytes=std::move(bytes);return true;
}
} // namespace client_links
