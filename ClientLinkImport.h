#pragma once
#include "ClientSetup.h"

// Links-only import is an additive metadata edit. It never stages a restore,
// writes a browser slot, copies an incoming shortcut or edits the shared book.
namespace client_link_import {
namespace fs=std::filesystem;
namespace work=client_workspace;
using client_links::Error;
using client_links::Snapshot;
using client_setup::Client;
using Indices=std::set<size_t>;

enum class Kind { Add, Separate, Saved, Opens };
struct Plan {
  BY_HANDLE_FILE_INFORMATION folder{};
  std::string linksStamp,startupStamp;
  std::vector<Kind> kinds;
  bool Adds(size_t j) const {return kinds.at(j)==Kind::Add || kinds.at(j)==Kind::Separate;}
};
struct Counts {
  size_t links=0,opening=0;
  bool Changed() const {return links || opening;}
};
struct Pick {
  const Indices &excluded;
  const Indices &checked;
  bool approved;
  bool Opens(const Client &c,size_t j) const {
    return approved && c.openLinks.contains(j) && checked.contains(j) && !excluded.contains(j);
  }
};

inline Counts Count(const Plan &plan,const Client &c,const Pick &pick) {
  Counts count;
  for(size_t i=0;i<plan.kinds.size();++i) {
    if(pick.excluded.contains(i))continue;
    if(plan.Adds(i))++count.links;
    if(pick.Opens(c,i))++count.opening;
  }
  return count;
}

// A large setup can refer to thousands of local books. Keep a bounded
// change detector for each one instead of retaining every existing address.
inline bool Stamp(const std::string &bytes,std::string &stamp) {
  if(bytes.empty()){stamp.clear();return true;}
  stamp.resize(work::digestBytes);
  return BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,
      reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),static_cast<ULONG>(bytes.size()),
      reinterpret_cast<PUCHAR>(stamp.data()),static_cast<ULONG>(stamp.size()))>=0;
}
inline bool Changed(std::wstring &why) {
  return Error(why,L"The client or its links changed. Reopen Import setup to review the current addresses.");
}
inline bool Existing(const fs::path &live,const std::wstring &name,const BY_HANDLE_FILE_INFORMATION &expected,
                     Snapshot &local,work::Record &record,std::wstring &why) {
  std::optional<BY_HANDLE_FILE_INFORMATION> identity;
  const auto result=CtBackup::InspectRestoreTarget(live,name,identity);
  if(!result.ok() || !identity || !client_links::Same(*identity,expected))return Changed(why);
  if(!client_links::Load(live/name,local,why))return false;
  if(!client_links::Same(local.parent,expected))return Changed(why);
  return work::Load(local,record,why);
}

// Never shadow an all-client link or replace the recipient's existing label.
// Reserve all incoming labels too, so a later entry keeps its reviewed name.
inline std::wstring SeparateName(const std::wstring &label,const work::Menu &menu,
                                 const client_links::Book &incoming,const client_links::Book &planned) {
  for(unsigned suffix=2;;++suffix) {
    const auto tail=L" ("+std::to_wstring(suffix)+L")";
    auto name=label.substr(0,client_links::maxLabel-tail.size());
    if(!name.empty() && IS_HIGH_SURROGATE(name.back()))name.pop_back();
    name+=tail;
    const auto same=[&](const client_links::Link &link){return client_links::Equal(link.label,name);};
    if(std::ranges::none_of(menu,[&](const auto &item){return same(item.link);}) &&
       std::ranges::none_of(incoming,same) && std::ranges::none_of(planned,same))return name;
  }
}

inline bool Review(const fs::path &live,const BY_HANDLE_FILE_INFORMATION &expected,
                   const Snapshot &shared,const Client &source,Client &visible,Plan &out,std::wstring &why) {
  if(!shared.shared || shared.path!=live.parent_path()/client_links::fileName ||
     !client_setup::Eligible(source) || !client_links::Valid(source.links,why) ||
     (!source.openLinks.empty() && *source.openLinks.rbegin()>=source.links.size()))
    return Error(why,L"The client link list is invalid.");
  Snapshot local;
  work::Record record;
  if(!Existing(live,source.name,expected,local,record,why))return false;
  const auto menu=client_links::ForClient(local.links,shared.links);
  const auto active=work::Resolve(record,menu);
  // Even adding a manual link could revive an old, missing startup choice.
  if(!record.original.empty() && active.needsReview)
    return Error(why,L"Review this client's startup choices in Manage clients first.");
  Plan plan;
  plan.folder=local.parent;
  if(!Stamp(local.bytes,plan.linksStamp) || !Stamp(record.original,plan.startupStamp))
    return Error(why,L"Could not verify the current client settings.");
  Client view;
  view.name=source.name;
  for(size_t j=0;j<source.links.size();++j) {
    const auto &incoming=source.links[j];
    const auto sameUrl=[&](const auto &link){return link.url==incoming.url;};
    auto row=std::ranges::find_if(view.links,sameUrl);
    if(row==view.links.end()) {
      // Prefer a link which already opens, then a matching label. URL
      // comparison is exact including path case, query strings and fragments.
      const client_links::Item *match=nullptr;
      bool opens=false,collision=false;
      for(size_t k=0;k<menu.size();++k) {
        const auto &item=menu[k];
        const bool sameName=client_links::Equal(item.link.label,incoming.label);
        collision|=sameName;
        if(!sameUrl(item.link))continue;
        opens=std::ranges::find(active.rows,k)!=active.rows.end();
        if(!match || opens || sameName)match=&item;
        if(opens)break;
      }
      if(match) {
        view.links.push_back(match->link);
        plan.kinds.push_back(opens?Kind::Opens:Kind::Saved);
      } else {
        auto next=incoming;
        next.primary=false;
        if(collision)next.label=SeparateName(incoming.label,menu,source.links,view.links);
        view.links.push_back(std::move(next));
        plan.kinds.push_back(collision?Kind::Separate:Kind::Add);
      }
      row=std::prev(view.links.end());
    }
    const auto index=static_cast<size_t>(row-view.links.begin());
    if(source.openLinks.contains(j) && plan.kinds[index]!=Kind::Opens)view.openLinks.insert(index);
  }
  visible=std::move(view);
  out=std::move(plan);
  return true;
}

inline bool CheckShared(const Snapshot &expected,std::wstring &why) {
  Snapshot current;
  if(!expected.shared || !client_links::Load(expected.path.parent_path(),current,why,true))return false;
  return (client_links::Same(expected.parent,current.parent) && current.bytes==expected.bytes) || Changed(why);
}

// Check for a reader that would deny atomic replacement before writing either
// file. The existing guarded writers still recheck bytes and directory IDs.
inline bool Available(const fs::path &path,std::wstring &why) {
  client_links::File probe(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|DELETE,
      FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  BY_HANDLE_FILE_INFORMATION info{};
  return (client_links::SafeFile(probe.h,client_links::maxFile,info) && !(info.dwFileAttributes&FILE_ATTRIBUTE_READONLY)) ||
         Error(why,L"The link settings are busy or read-only. Close other editors and retry.");
}

enum class Phase { Check, Save };
// Check the entire selection first. Recheck each client at publication time.
// New links are committed before their optional startup references, so a
// late write failure can leave only manual links, never a dangling launch.
inline bool Apply(const fs::path &live,const Snapshot &shared,const Client &reviewed,const Plan &plan,
                  const Pick &pick,Phase phase,Counts &written,std::wstring &why) {
  written={};
  if(plan.kinds.size()!=reviewed.links.size() || !shared.shared ||
     shared.path!=live.parent_path()/client_links::fileName || !client_setup::Eligible(reviewed))
    return Changed(why);
  const auto count=Count(plan,reviewed,pick);
  if(!count.Changed())return true;
  Snapshot local;
  work::Record record;
  client_deletion_safety::BoundTree guard;
  const auto folder=live/reviewed.name;
  if(!guard.CaptureNamespace(folder,why) ||
     !Existing(live,reviewed.name,plan.folder,local,record,why))return false;
  std::string stamp;
  if(!Stamp(local.bytes,stamp) || stamp!=plan.linksStamp ||
     !Stamp(record.original,stamp) || stamp!=plan.startupStamp || record.needsRepair)return Changed(why);
  if(local.links.size()+count.links>client_links::maxLinks)
    return Error(why,L"This would exceed 40 client links. Choose fewer links in Review.");
  auto next=local.links;
  auto startup=record.settings;
  if(record.original.empty())startup.profile=true;
  for(size_t j=0;j<reviewed.links.size();++j) {
    if(pick.excluded.contains(j) || !plan.Adds(j))continue;
    auto link=reviewed.links[j];
    link.primary=next.empty() && shared.links.empty();
    next.push_back(std::move(link));
  }
  if(!client_links::Valid(next,why))return false;
  const auto menu=client_links::ForClient(next,shared.links);
  if(!record.original.empty() && work::Resolve(record,menu).needsReview)return Changed(why);
  for(size_t j=0;j<reviewed.links.size();++j) {
    if(!pick.Opens(reviewed,j))continue;
    const auto &link=reviewed.links[j];
    const auto found=std::ranges::find_if(menu,[&](const auto &item){
      return client_links::Equal(link.label,item.link.label) && link.url==item.link.url;
    });
    if(found==menu.end())return Changed(why);
    work::Reference ref{found->link.label,found->shared,{}};
    if(!work::AddressDigest(found->link.url,ref.addressDigest))return Changed(why);
    startup.links.push_back(std::move(ref));
  }
  if(count.opening && !work::Valid(startup))return Changed(why);
  if(count.links && !local.bytes.empty() && !Available(local.path,why))return false;
  if(count.opening && !record.original.empty() && !Available(folder/work::fileName,why))return false;
  if(!guard.Verify(why))return false;
  if(phase==Phase::Check)return true;
  if(!CheckShared(shared,why))return false;
  if(count.links) {
    if(!client_links::Save(local,next,why))return false;
    written.links=count.links;
  }
  if(count.opening) {
    std::string current;
    if(!client_links::ReadBytes(local.path,client_links::maxFile,current,true,why) ||
       current!=local.bytes || !guard.Verify(why) || !CheckShared(shared,why))return Changed(why);
    if(!work::Save(local,record,startup,why))return false;
    written.opening=count.opening;
  }
  return true;
}
} // namespace client_link_import
