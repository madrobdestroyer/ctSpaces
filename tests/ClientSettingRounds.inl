static void ConfigRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  const auto config=root/L"settings.ini";
  const auto name=std::wstring(row.client),key=L"profile"+std::to_wstring(n);
  const std::string bom=n%2==0?"\xef\xbb\xbf":"";
  const auto section=L"Client "+std::to_wstring(n);
  WriteBytes(config,bom+"[user]\r\nkeep=original\r\n");
  const auto read=[&](const std::wstring &group,const std::wstring &field) {
    wchar_t value[256]{};
    GetPrivateProfileStringW(group.c_str(),field.c_str(),L"missing",value,256,config.c_str());
    return std::wstring(value);
  };
  const auto encoded=client_preference_encoding::ForIni(name);
  Check(cp::ApplyIniMutationsAtomically(config,{{section,key,encoded},{section,L"label",row.label},
        {L"browser",L"slot",name+L"|firefox"}}),"Persist a Unicode client, nickname and slot in one operation");
  Check(read(section,key)==name && read(section,L"label")==row.label && read(L"browser",L"slot")==name+L"|firefox" &&
        read(L"user",L"keep")==L"original","The Windows reader sees the complete names and the unrelated setting");
  const auto previous=ReadBytes(config);
  const std::wstring badKeys[]={L";profile",L"profile ",L" profile",L"[profile]",L"profile=next",
                               L"\tprofile",L"profile\t",L" ",L";",L"[]",L"="};
  std::wstring error;
  Check(!cp::ApplyIniMutationsAtomically(config,{{section,key,std::nullopt},{L"user",badKeys[n],L"value"}},&error) &&
        !error.empty() && ReadBytes(config)==previous,"A malformed rename target cannot delete an earlier item");
  Check(cp::ApplyIniMutationsAtomically(config,{{section,key,std::nullopt},{section,L"next",encoded},
        {L"browser",std::nullopt,std::nullopt}}),"A corrected retry deletes one field and a separate section");
  Check(read(section,L"next")==name && read(section,key)==L"missing" && read(L"browser",L"slot")==L"missing" &&
        read(L"user",L"keep")==L"original","Re-read the retry with the native profile API");
  const auto folder=root/row.client;
  fs::create_directory(folder);
  std::wstring resolved;
  Check(cp::ProbeDirectChildDirectory(root,read(section,L"next"),resolved)==cp::DirectChildDirectoryState::Present &&
        resolved==name,"The saved client identity resolves the exact child folder");
}
static void TabLayoutRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  using Override=tab::Override;
  using Layout=tab::Layout;
  const auto owner=root/row.client,other=root/(std::wstring(row.client)+L" 2"),path=owner/tab::kFileName;
  fs::create_directory(owner);
  fs::create_directory(other);
  const auto first=n%2?Override::Vertical:Override::Horizontal;
  const auto second=n%2?Override::Horizontal:Override::Vertical;
  const auto saved=n%2?Layout::Vertical:Layout::Horizontal;
  const auto global=static_cast<Layout>(n%3);
  Override value=first;
  Check(tab::Read(owner,value) && value==Override::FollowGlobal && tab::Resolve(global,value)==global,
        "A missing client layout inherits the global setting");
  Check(tab::Write(owner,first) && tab::Write(other,second) && tab::ValidateFile(path),
        "Adjacent clients save independent native layout overrides");
  Check(tab::Read(owner,value) && tab::Resolve(global,value)==saved,"The explicit layout takes precedence");
  const auto bytes=ReadBytes(path);
  const auto neighbor=ReadBytes(other/tab::kFileName);
  const std::string invalid=n%3==0?bytes.substr(0,bytes.size()-1):
     n%3==1?bytes+std::string(1,'\0')+bytes:std::string(tab::kMaximumBytes+1,' ');
  WriteBytes(path,invalid);
  value=second;
  Check(!tab::Read(owner,value) && value==second && !tab::Write(owner,Override::FollowGlobal) &&
        ReadBytes(path)==invalid,"An unreadable override is never treated as permission to reset it");
  WriteBytes(path,bytes);
  Check(tab::Write(owner,Override::FollowGlobal) && tab::Read(owner,value) && value==Override::FollowGlobal &&
        tab::Resolve(global,value)==global,"Release a repaired override and use the original global layout");
  Check(tab::Read(other,value) && value==second && ReadBytes(other/tab::kFileName)==neighbor,
        "Layout failures and retries preserve the neighboring client");
}
static void ShortcutRound(const WorkflowSample &row,unsigned n) {
  namespace shortcut=client_shortcut_name;
  const std::wstring base=row.client;
  const auto suffix=n%3==0?std::wstring(L".lnk"):L" - "+std::wstring(row.brand)+L".lnk";
  Check(shortcut::Build(base,suffix)==base+suffix,"Use the original name whenever there is enough space");
  const auto prefix=base+std::wstring(2*n+4,L'x');
  const auto veryLong=prefix+L"\U0001f4bb"+std::wstring(240,L'd')+base;
  const size_t limit=prefix.size()+1+17+suffix.size();
  const auto shortened=shortcut::Build(veryLong,suffix,limit);
  Check(shortened.starts_with(prefix+L"~") && shortened.ends_with(suffix) &&
        shortened.size()+1==limit && md::ValidText(shortened),"Shortening at a UTF-16 boundary never splits a symbol");
  Check(shortcut::Build(veryLong+L"2",suffix,limit)!=shortened &&
        shortcut::Build(veryLong,suffix,limit)==shortened,"Distinguish long names that differ only in the hidden tail");
  const auto exact=shortcut::Build(veryLong,suffix,limit+1);
  Check(exact.starts_with(prefix+L"\U0001f4bb~") && exact.size()==limit+1 && md::ValidText(exact),
        "One extra unit retains the complete supplementary character");
  Check(shortcut::Build(veryLong,suffix,suffix.size()+16).empty() &&
        shortcut::Build(veryLong,suffix,suffix.size()+17).size()==suffix.size()+17,
        "No truncated hash is used when the path is too short");
  Check(shortcut::Build(veryLong,suffix,300).size()<=shortcut::kMaxFileNameLength,
        "A permissive caller still observes the shell component limit");
}
