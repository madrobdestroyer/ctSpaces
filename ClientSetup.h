#pragma once
#include "ClientLinks.h"
#include <map>

// A setup package is deliberately a small, typed list. No archive traversal,
// relative paths, executable paths, profile files or opaque ICO payloads.
namespace client_setup {
namespace fs=std::filesystem;
using client_links::Error;
inline constexpr char magic[]="ctSpaces-setup-v1\n";
inline constexpr wchar_t preference[]=L"ctSpaces-setup-browser";
inline constexpr unsigned iconSide=32,iconBytes=iconSide*iconSide*4;
inline constexpr size_t maxClients=10000;
struct Client {
  std::wstring name;
  unsigned browser=0;
  std::string pixels; // Only 32 x 32 bottom-up BGRA, or absent.
  client_links::Book links;
  bool operator==(const Client &) const=default;
};
using Package=std::vector<Client>;
struct Order {
  bool operator()(std::wstring_view a,std::wstring_view b)const noexcept {
    return client_name_comparison::CompareIgnoringCase(a,b)<0;
  }
};
inline bool Eligible(const Client &c) {
  return c.browser<4 && (c.pixels.empty() || c.pixels.size()==iconBytes) &&
      client_links::Clean(c.name,240) && CtBackup::Detail::IsValidClientDirectoryName(c.name);
}
inline bool Encode(const Package &clients,std::string &bytes,std::wstring &why) {
  if(clients.empty() || clients.size()>maxClients)return Error(why,L"Choose 1 to 10,000 clients for a setup file.");
  client_links::Writer w{magic};w.Number(static_cast<unsigned>(clients.size()));
  std::set<std::wstring,Order> names;
  for(const auto &client:clients) {
    if(!Eligible(client) || !names.insert(client.name).second)
      return Error(why,L"Setup includes an invalid or duplicate name, browser or icon.");
    std::string links;
    if(!client_links::Encode(client.links,links,why))return false;
    w.Text(client.name);w.Number(client.browser);w.Blob(client.pixels);w.Blob(links);
    if(w.bytes.size()>client_links::maxSetup)
      return Error(why,L"Setup exceeds 32 MB. Select fewer clients.");
  }
  bytes=std::move(w.bytes);return true;
}
inline bool Decode(std::string_view bytes,Package &out,std::wstring &why) {
  auto bad=[&](){return Error(why,L"This setup is incomplete, has conflicting clients or uses an unsupported format.");};
  if(bytes.size()>client_links::maxSetup || !bytes.starts_with(magic))return bad();
  client_links::Reader reader{bytes.substr(sizeof(magic)-1)};
  unsigned count=0;
  if(!reader.Number(count) || !count || count>maxClients)return bad();
  Package result;
  std::set<std::wstring,Order> names;
  for(unsigned i=0;i<count;++i) {
    Client c;
    std::string links;
    if(!reader.Text(c.name,240) || !reader.Number(c.browser) ||
       !reader.Blob(c.pixels,iconBytes) || !Eligible(c) || !names.insert(c.name).second ||
       !reader.Blob(links,client_links::maxFile) || !client_links::Decode(links,c.links,why))return bad();
    result.push_back(std::move(c));
  }
  if(!reader.bytes.empty())return bad();
  out=std::move(result);return true;
}
inline std::string IconFile(const std::string &pixels) {
  if(pixels.size()!=iconBytes)return {};
  // One DIB image, followed by a monochrome AND mask. All offsets are local.
  constexpr unsigned maskBytes=iconSide*iconSide/8;
  static_assert(sizeof(BITMAPINFOHEADER)==40 && iconSide==32);
  const unsigned char header[]={0,0,1,0,1,0,iconSide,iconSide,0,0,1,0,32,0};
  client_links::Writer w{std::string(reinterpret_cast<const char*>(header),sizeof(header))};
  w.Number(sizeof(BITMAPINFOHEADER)+iconBytes+maskBytes);w.Number(22);
  BITMAPINFOHEADER dib{};
  dib.biSize=sizeof(dib);dib.biWidth=iconSide;dib.biHeight=iconSide*2;
  dib.biPlanes=1;dib.biBitCount=32;dib.biSizeImage=iconBytes;
  w.bytes.append(reinterpret_cast<const char*>(&dib),sizeof(dib));w.bytes+=pixels;
  std::string mask(maskBytes,0);
  for(size_t i=0;i<iconSide*iconSide;++i)
    if(!pixels[4*i+3])mask[i/8]|=static_cast<char>(0x80>>(i%8));
  w.bytes+=mask;
  return std::move(w.bytes);
}
inline unsigned Browser(const fs::path &folder,unsigned fallback) {
  client_deletion_safety::BoundTree pin;
  std::string value;std::wstring why;
  if(pin.CaptureNamespace(folder,why) && client_links::ReadBytes(folder/preference,1,value,true,why) &&
      value.size()==1 && value[0]>='0' && value[0]<='3')return value[0]-'0';
  return fallback;
}
inline bool Read(const fs::path &path,Package &out,std::wstring &why) {
  client_deletion_safety::BoundTree pin;
  std::string bytes;
  return client_links::Equal(path.extension().native(),L".ctsetup") &&
      pin.CaptureNamespace(path.parent_path(),why) &&
      client_links::ReadBytes(path,client_links::maxSetup,bytes,false,why) && Decode(bytes,out,why);
}
inline bool Write(const fs::path &path,const Package &clients,const fs::path &sites,std::wstring &why) {
  if(!client_links::Equal(path.extension().native(),L".ctsetup"))
    return Error(why,L"Choose a file with the .ctsetup extension.");
  std::string bytes;
  if(!Encode(clients,bytes,why))return false;
  auto check=CtBackup::ValidateSetupDestination(sites,path);
  if(!check.ok()){why=check.details;return false;}
  client_deletion_safety::BoundTree pin;
  if(!pin.CaptureNamespace(path.parent_path(),why))return false;
  std::string previous;
  if(!client_links::ReadBytes(path,client_links::maxSetup,previous,true,why))return false;
  return client_links::Publish(path,bytes,client_links::maxSetup,&previous,why);
}
using Files=std::map<std::wstring,std::string>;
inline bool Contents(const Client &c,Files &out,std::wstring &why) {
  out.clear();
  out.emplace(L"ctSpaces-client-v2","ctSpaces-client-schema=2\r\n");
  out.emplace(preference,std::string(1,static_cast<char>('0'+c.browser)));
  if(!c.pixels.empty())out.emplace(L"client.ico",IconFile(c.pixels));
  if(!c.links.empty() && !client_links::Encode(c.links,out[client_links::fileName],why))return false;
  return true;
}
inline bool NewFile(const fs::path &path,const std::string &bytes) {
  client_links::File file(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
      FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  DWORD count=0;
  return file.h!=INVALID_HANDLE_VALUE && WriteFile(file.h,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr)
      && count==bytes.size() && FlushFileBuffers(file.h);
}
// The caller owns a new, reserved staging folder beneath the data root.
// Only this allowlist is materialized. Check each byte against the reviewed
// record after sealing, before the normal add-only merge rechecks its seal.
inline bool Stage(const fs::path &root,const Package &clients,CtBackup::StagedRestore &stage,
                  std::wstring &why) {
  std::string bytes;
  if(!Encode(clients,bytes,why))return false;
  client_deletion_safety::BoundTree outer,payload;
  const fs::path sites=root/L"Sites";
  if(!outer.CaptureNamespace(root,why) || !CreateDirectoryW(sites.c_str(),nullptr) ||
     !payload.CaptureNamespace(sites,why))return Error(why,L"Could not reserve the setup staging directory.");
  auto failed=[&](){return Error(why,L"Setup could not be written and verified. No clients were added.");};
  for(const auto &c:clients) {
    const fs::path folder=sites/c.name;
    client_deletion_safety::BoundTree pin;
    if(!CreateDirectoryW(folder.c_str(),nullptr) || !pin.CaptureNamespace(folder,why))return failed();
    Files files;
    if(!Contents(c,files,why))return false;
    for(const auto &[name,value]:files)if(!NewFile(folder/name,value))return failed();
  }
  CtBackup::StagedRestore pending{root,sites,clients.size()};
  const auto sealed=CtBackup::CaptureStagedRestoreIdentity(pending);
  if(!sealed.ok()){why=sealed.details;return false;}
  for(const auto &entry:fs::directory_iterator(root))if(entry.path()!=sites)return failed();
  for(const auto &c:clients) {
    const fs::path folder=sites/c.name;
    client_deletion_safety::BoundTree pin;
    if(!pin.CaptureNamespace(folder,why))return false;
    Files files;
    if(!Contents(c,files,why))return false;
    for(const auto &entry:fs::directory_iterator(folder)) {
      auto it=files.find(entry.path().filename().wstring());
      std::string actual;
      if(it==files.end() || !client_links::ReadBytes(entry.path(),client_links::maxFile,actual,false,why) ||
         actual!=it->second)return failed();
      files.erase(it);
    }
    if(!files.empty())return failed();
  }
  stage=std::move(pending);
  return true;
}
} // namespace client_setup
