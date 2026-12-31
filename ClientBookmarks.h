#pragma once
#include "ClientLinks.h"
#include <algorithm>
#include <array>
#include <functional>
#include <vector>

// Transport only the visible tree. Profile databases, browser identifiers,
// icons, sync state and visit times never enter a setup package.
namespace client_bookmarks {
using client_links::Error;
inline constexpr size_t maxBytes=16u*1024*1024, maxNodes=50000, maxDepth=24, maxTitle=1024;
inline constexpr unsigned firefox=3,bar=0,other=1,mobile=2,menu=3;
inline constexpr const wchar_t *pendingNames[]{
    L"ctSpaces-favorites-edge",L"ctSpaces-favorites-chrome",
    L"ctSpaces-favorites-brave",L"ctSpaces-favorites-firefox"};
inline constexpr const wchar_t *browsers[]{L"Edge",L"Chrome",L"Brave",L"Firefox"};
struct Node {
  unsigned browser=0,root=0,depth=0;
  std::wstring title,url; // An empty address denotes a folder.
  bool Folder() const {return url.empty();}
  bool operator==(const Node &) const=default;
};
using Tree=std::vector<Node>;
inline const wchar_t *Shelf(const Node &node) {
  switch(node.root) {
    case bar:return node.browser==0?L"Favorites bar":node.browser==firefox?L"Bookmarks toolbar":L"Bookmarks bar";
    case mobile:return node.browser==0?L"Mobile favorites":L"Mobile bookmarks";
    case menu:return L"Bookmarks menu";
    default:return node.browser==0?L"Other favorites":L"Other bookmarks";
  }
}
inline size_t Count(const Tree &nodes) {
  return static_cast<size_t>(std::count_if(nodes.begin(),nodes.end(),[](const auto &n){return !n.Folder();}));
}
inline bool Valid(const Tree &tree) {
  if(tree.size()>maxNodes)return false;
  for(size_t i=0;i<tree.size();++i) {
    const auto &n=tree[i];
    if(n.browser>firefox || n.root>(n.browser==firefox?menu:mobile) || n.depth>maxDepth ||
       (!n.title.empty() && !client_links::Clean(n.title,maxTitle)))return false;
    if(n.depth) {
      if(!i)return false;
      const auto &prev=tree[i-1];
      if(n.browser!=prev.browser || n.root!=prev.root ||
         n.depth>prev.depth+(prev.Folder()?1u:0u))return false;
    }
    if(n.Folder()) {
      if(i+1==tree.size() || tree[i+1].depth!=n.depth+1)return false;
    } else if(!client_links::ValidUrl(n.url))return false;
  }
  return true;
}
// Emit ancestors only for selected sites. Duplicate names and sibling order
// are significant. A deselected folder must not leak its name into the file.
template<class Keep>
inline Tree Filter(const Tree &tree,Keep keep) {
  Tree result;
  std::array<size_t,maxDepth+1> ancestors{};
  unsigned emitted=0;
  for(size_t i=0;i<tree.size();++i) {
    const auto &n=tree[i];
    emitted=(std::min)(emitted,n.depth);
    if(n.Folder())ancestors.at(n.depth)=i;
    else if(keep(n,i)) {
      while(emitted<n.depth)result.push_back(tree.at(ancestors.at(emitted++)));
      result.push_back(n);
    }
  }
  return result;
}

inline bool Encode(const Tree &tree,std::string &bytes,std::wstring &why) {
  if(!Valid(tree))return Error(why,L"Check the selected bookmark folders, names and web addresses.");
  client_links::Writer w{"CTB1"};
  w.Number(static_cast<unsigned>(tree.size()));
  for(const Node &n:tree) {
    w.Number(n.browser);w.Number(n.root);w.Number(n.depth);
    if(n.title.empty())w.Number(0);else w.Text(n.title);
    if(n.Folder())w.Number(0);else w.Text(n.url);
    if(w.bytes.size()>maxBytes)return Error(why,L"Too many bookmarks. Include fewer sites.");
  }
  bytes=std::move(w.bytes);
  return true;
}
inline bool Decode(std::string_view bytes,Tree &out,std::wstring &why) {
  auto bad=[&](){return Error(why,L"This setup has incomplete or invalid browser bookmarks.");};
  if(bytes.size()>maxBytes || !bytes.starts_with("CTB1"))return bad();
  client_links::Reader r{bytes.substr(4)};
  unsigned count=0;
  if(!r.Number(count) || count>maxNodes || count>r.bytes.size()/20)return bad();
  const auto read=[&](std::wstring &s,size_t limit) {
    if(r.bytes.starts_with(std::string_view("\0\0\0\0",4))) {
      r.bytes.remove_prefix(4);return true;
    }
    return r.Text(s,limit);
  };
  Tree parsed;
  for(unsigned i=0;i<count;++i) {
    Node n;
    if(!r.Number(n.browser) || !r.Number(n.root) || !r.Number(n.depth) ||
       !read(n.title,maxTitle) || !read(n.url,client_links::maxUrl))return bad();
    parsed.push_back(std::move(n));
  }
  if(!r.bytes.empty() || !Valid(parsed))return bad();
  out=std::move(parsed);return true;
}
inline bool ReadPending(const std::filesystem::path &client,unsigned browser,
                        Tree &tree,std::string &original,std::wstring &why) {
  if(browser>firefox || !client_links::ReadBytes(client/pendingNames[browser],maxBytes,original,true,why))return false;
  if(original.empty()){tree.clear();return true;}
  if(!Decode(original,tree,why) || tree.empty() ||
     std::ranges::any_of(tree,[browser](const Node &n){return n.browser!=browser;}))
    return Error(why,L"Invalid pending bookmarks for this browser.");
  return true;
}
} // namespace client_bookmarks
