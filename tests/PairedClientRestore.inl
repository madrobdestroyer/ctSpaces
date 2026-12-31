// Recover a full previous collection after first applying a selected-client
// backup. Names are deliberately similar. Both clients own the same paths,
// page IDs and link labels, but have distinct files and link destinations.
static void PairedClientRestore(const fs::path &root, unsigned round) {
  struct Pair {const char *label; const wchar_t *first,*second,*browser;};
  constexpr Pair inputs[]={
    {"pilot-digits",L"Delta",L"Delta2",L"chrome"},
    {"number-order",L"Clinic 02",L"Clinic 2",L"edge"},
    {"accent-spellings",L"Caf\u00e9",L"Cafe\u0301",L"firefox"},
    {"squared-office",L"Office",L"Office [2]",L"chrome"},
    {"plus-vs-space",L"A+B",L"A B",L"brave"},
    {"dot-vs-dash",L"Client.v2",L"Client-v2",L"chrome"},
    {"name-in-parentheses",L"West (1)",L"West (10)",L"edge"},
    {"japanese-prefix",L"\u6771\u4eac",L"\u6771\u4eac\u652f\u5e97",L"firefox"},
    {"two-supplementary",L"Site \U0001f680",L"Site \U0001f681",L"brave"},
    {"individual-spaces",L"Team Blue",L"Team  Blue",L"edge"},
    {"apostrophe-types",L"O'Neil",L"O\u2019Neil",L"firefox"}
  };
  const auto &input=inputs[round];
  std::cout<<"PAIRED_RESTORE "<<input.label<<'\n';
  const auto sites=root/L"source/Sites",live=root/L"local/Sites",prior=root/L"local/RFA23";
  const auto selected=root/L"backup/partial.7z",undo=root/L"recovery/full.7z";
  const auto displaced=root/L"local/displaced";
  fs::create_directories(selected.parent_path());
  fs::create_directories(undo.parent_path());
  const fs::path leaf=fs::path(L"Browsers")/input.browser/L"Profile/Default/State.bin";
  const std::wstring chosen=round%2?input.second:input.first,other=round%2?input.first:input.second;
  const auto notebook=client_notes::kNotebookFileName;
  const auto fill=[&](const fs::path &folder, unsigned owner) {
    std::string bytes((1u<<(round+4))+owner,'\0');
    bytes.front()=static_cast<char>(owner);
    bytes.back()='X';
    Put(folder/leaf,bytes);
    const auto target=L"https://example.test/client/"+std::to_wstring(owner);
    const auto parsed=notes_markdown::Parse(L"[go]("+target+L"/a) then [go]("+target+L"/b)");
    const auto rich=notes_markdown::Render(parsed.document);
    Require(parsed.ok && rich.ok && rich.links.size()==2 && rich.plain==L"go then go",
            "Convert two independent link destinations with the same friendly name");
    client_notes::NotePage page{L"Checklist",true,rich.rtf,{}};
    page.active=true;
    page.id=42;
    page.tags={L"Ready",L"Client "+std::to_wstring(owner)};
    page.linkRangesKnown=true;
    for(const auto &link:rich.links) {
      page.linkRanges.push_back({static_cast<uint32_t>(link.first),static_cast<uint32_t>(link.last),
                                 static_cast<uint32_t>(page.links.size())});
      page.links.emplace_back(link.label,link.url);
    }
    Require(client_notes::WriteNotebook(folder,{page},client_notes::ReadNotebook(folder)),
            "Store a distinct notebook with the same page ID for each owner");
    return std::make_pair(Read(folder/notebook),bytes);
  };
  const auto matches=[&](const fs::path &folder,const auto &expected) {
    return Read(folder/notebook)==expected.first && Read(folder/leaf)==expected.second;
  };
  const auto incoming=fill(sites/chosen,1),excluded=fill(sites/other,2);
  const auto saved=fill(live/chosen,3),neighbor=fill(live/other,4);
  const auto editor=client_notes::ReadNotebook(live/chosen);
  Require(editor.status==client_notes::ReadStatus::Ok && editor.pages.size()==1,
          "Open the earlier destination client independently");
  RoundBackup(sites,selected,std::vector<std::wstring>{chosen});
  const auto one=RoundStage(selected,root/L"stage1",1);
  Require(matches(one.payloadDir/chosen,incoming) && !fs::exists(one.payloadDir/other),
          "Selection includes only the exact client, even with very similar names");
  bool moved=false;
  Require(CtBackup::CommitStagedRestore(one,live,prior,nullptr,nullptr,&moved).ok() && moved,
          "Replace the collection with the selected client and keep the complete previous set");
  Require(matches(live/chosen,incoming) && !fs::exists(live/other) &&
          matches(prior/chosen,saved) && matches(prior/other,neighbor),"Recovery contains both former owners");
  auto modified=editor.pages;
  modified.front().name=L"Stale editor";
  Require(!client_notes::WriteNotebook(live/chosen,modified,editor) && matches(live/chosen,incoming),
          "A stale save cannot override restored client notes with the same page ID");
  const auto current=client_notes::ReadNotebook(live/chosen);
  Require(current.status==client_notes::ReadStatus::Ok && current.pages.size()==1 &&
          current.pages.front().linkRanges==editor.pages.front().linkRanges &&
          current.pages.front().links!=editor.pages.front().links &&
          current.pages.front().links.at(1).second==L"https://example.test/client/1/b",
          "Restore precise friendly-link occurrences and incoming targets");
  // The backup writer takes a Sites tree. Reopen a copy of the recovery
  // folder as the Sites collection in another synthetic data directory.
  const auto reopened=root/L"reopened/Sites";
  fs::create_directories(reopened.parent_path());
  fs::copy(prior,reopened,fs::copy_options::recursive);
  Require(matches(reopened/chosen,saved) && matches(reopened/other,neighbor),
          "The reopened recovery copy is byte-identical before its own backup");
  RoundBackup(reopened,undo,std::nullopt);
  const auto both=RoundStage(undo,root/L"stage2",2);
  moved=false;
  Require(CtBackup::CommitStagedRestore(both,live,displaced,nullptr,nullptr,&moved).ok() && moved,
          "Restore both original clients from a second backup made from the recovery directory");
  Require(matches(live/chosen,saved) && matches(live/other,neighbor) &&
          matches(displaced/chosen,incoming) && !fs::exists(displaced/other),
          "After the second restore each notebook and browser file matches the right generation");
  Require(!client_notes::WriteNotebook(live/chosen,modified,current) &&
          matches(prior/chosen,saved) && matches(prior/other,neighbor) &&
          matches(sites/chosen,incoming) && matches(sites/other,excluded) && matches(live/chosen,saved),
          "No stale edit changed restored content, prior data or original source files");
  Require(_7zTest7z(undo.c_str(),nullptr,nullptr)==S_OK && _7zTest7z(selected.c_str(),nullptr,nullptr)==S_OK,
          "Both archives remain readable after the full recovery");
}
