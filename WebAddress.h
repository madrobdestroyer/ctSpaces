#pragma once

#include <string_view>

// Syntactic checks shared by web actions and the portable Markdown reader.
// Never resolves a name or normalizes the original address.
namespace web_address {
// Pasted text can contain line separators and spaces outside the ASCII
// range. Treat these like an ordinary space, independently of the locale.
inline bool SpaceOrControl(unsigned c) {
  return c<=0x20 || (c>=0x7f && c<=0xa0) || c==0x1680 ||
         (c>=0x2000 && c<=0x200b) || c==0x2028 || c==0x2029 ||
         c==0x202f || c==0x205f || c==0x3000 || c==0xfeff;
}

// A label or host made entirely of formatting controls has no visible text.
// Leave joiners, direction marks and variation selectors intact when they
// accompany real text, including emoji and non-Latin scripts.
inline bool HasVisibleText(std::wstring_view text) {
  for(size_t i=0;i<text.size();++i) {
    unsigned c=static_cast<unsigned>(text[i]);
    if constexpr(sizeof(wchar_t)==2) {
      if(c>=0xd800 && c<=0xdbff && i+1<text.size()) {
        const auto lo=static_cast<unsigned>(text[i+1]);
        if(lo>=0xdc00 && lo<=0xdfff) {
          c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);
          ++i;
        }
      }
    }
    if(SpaceOrControl(c) || c==0xad || c==0x34f || c==0x61c ||
       (c>=0x180b && c<=0x180f) || (c>=0x200c && c<=0x200f) ||
       (c>=0x202a && c<=0x202e) || (c>=0x2060 && c<=0x206f) ||
       (c>=0xfe00 && c<=0xfe0f) || (c>=0xe0000 && c<=0xe007f) ||
       (c>=0xe0100 && c<=0xe01ef))continue;
    return true;
  }
  return false;
}

inline bool Decimal(std::wstring_view field,unsigned limit) {
  if(field.empty())return false;
  unsigned value=0;
  for(wchar_t ch:field) {
    if(ch<L'0' || ch>L'9')return false;
    value=value*10+(ch-L'0');
    if(value>limit)return false;
  }
  return true;
}
inline bool IPv6(std::wstring_view host) {
  const auto zone=host.find(L'%');
  if(zone!=host.npos) {
    if(zone+1==host.size() || host.substr(zone+1).find_first_of(L":[]")!=host.npos)return false;
    host=host.substr(0,zone);
  }
  unsigned words=0;
  bool compressed=host.starts_with(L"::");
  if(compressed)host.remove_prefix(2);
  while(!host.empty()) {
    const auto end=host.find(L':');
    auto part=host.substr(0,end);
    if(part.empty() || ++words>8)return false;
    if(end==host.npos && part.find(L'.')!=part.npos) {
      // An IPv4 tail takes the last two words.
      for(unsigned i=0;i<4;++i) {
        const auto dot=part.find(L'.');
        if((dot==part.npos)!=(i==3) || !Decimal(part.substr(0,dot),255))return false;
        if(i!=3)part.remove_prefix(dot+1);
      }
      ++words;break;
    }
    if(part.size()>4 || part.find_first_not_of(L"0123456789abcdefABCDEF")!=part.npos)return false;
    if(end==host.npos)break;
    host.remove_prefix(end+1);
    if(host.empty())return false;
    if(host.front()==L':') {
      if(compressed)return false;
      compressed=true;host.remove_prefix(1);
    }
  }
  return compressed ? words<8 : words==8;
}
inline bool Valid(std::wstring_view url,size_t limit) {
  if(url.size()<8 || url.size()>limit)return false;
  const auto scheme=url[4]==L':' ? std::wstring_view(L"http://") : std::wstring_view(L"https://");
  for(size_t i=0;i<scheme.size();++i) {
    const auto c=url[i];
    if((c>=L'A' && c<=L'Z'?c+32:c)!=scheme[i])return false;
  }
  for(const wchar_t ch:url)
    if(SpaceOrControl(ch) || ch==L'"' || ch==L'<' || ch==L'>' || ch==L'\\')return false;
  auto authority=url.substr(scheme.size());
  authority=authority.substr(0,authority.find_first_of(L"/?#"));
  const auto at=authority.rfind(L'@');
  if(at!=authority.npos)authority.remove_prefix(at+1);
  if(authority.empty())return false;
  if(authority.front()==L'[') {
    const auto end=authority.find(L']');
    if(end==authority.npos || !IPv6(authority.substr(1,end-1)))return false;
    authority.remove_prefix(end+1);
    if(authority.empty())return true;
    return authority.front()==L':' && Decimal(authority.substr(1),65535);
  }
  if(authority.find_first_of(L"[]")!=authority.npos)return false;
  const auto colon=authority.find(L':');
  return HasVisibleText(authority.substr(0,colon)) &&
         (colon==authority.npos || Decimal(authority.substr(colon+1),65535));
}
} // namespace web_address
