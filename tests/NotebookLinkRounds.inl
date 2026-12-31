static void MarkdownRound(const WorkflowSample &row,unsigned n) {
  const std::wstring mark=row.delim;
  const auto target=std::wstring(L"https://example.test/")+row.path;
  const auto prefix=L"[ID-"+std::to_wstring(100+n)+L"] ";
  const std::wstring text=row.label;
  const auto destination=n%2?target:L"<"+target+L">";
  const auto syntax=prefix+mark+L"Review ["+text+L"]("+destination+L") at noon"+mark;
  const auto parsed=md::Parse(syntax);
  const auto rendered=md::Render(parsed.document);
  const unsigned style=mark.front()==L'~'?md::Strike:mark.size()==3?md::Bold|md::Italic:
                       mark.size()==2?md::Bold:md::Italic;
  Check(parsed.ok && parsed.warnings.empty() && rendered.ok && rendered.plain==prefix+L"Review "+text+L" at noon",
        "Retain a literal ticket outside the emphasized sentence");
  Check(rendered.links.size()==1 && rendered.links.front().first==prefix.size()+7 &&
        rendered.links.front().label==text && rendered.links.front().url==target &&
        rendered.links.front().last==prefix.size()+7+text.size(),"The exact label owns the full link");
  Check(parsed.document.blocks.size()==1 && parsed.document.blocks[0].spans.size()==4 &&
        parsed.document.blocks[0].spans.front().style==0 &&
        std::all_of(parsed.document.blocks.front().spans.begin()+1,parsed.document.blocks.front().spans.end(),
                    [&](const auto &s){return s.style==style;}),"The address never closes the surrounding style");
  const auto direct=md::Parse(L"1. ["+mark+text+mark+L"]("+destination+L")\n\n- [x] "+prefix+L"done\n");
  std::wstring output,error;
  Check(direct.ok && direct.warnings.empty() && md::Write(direct.document,output,error),
        "Export the styled link in a numbered item beside a checklist");
  const auto reopened=md::Parse(output);
  const auto preview=md::Render(reopened.document);
  Check(reopened.ok && md::Canonical(direct.document)==md::Canonical(reopened.document) &&
        preview.links.size()==1 && preview.links.front().first==3 && preview.links.front().url==target &&
        preview.plain.ends_with(L"done\r"),"Round-trip list offsets, emphasis and a final newline");
  Check(client_notes::ValidRichText(preview.rtf),"The exported list is usable native RTF");
}
static void NotebookRound(const fs::path &root,const WorkflowSample &row,unsigned n) {
  namespace cn=client_notes;
  const std::wstring label=row.label;
  const auto target=std::wstring(L"https://example.test/")+row.path;
  const auto makeLink=[&](const std::wstring &suffix){return L"["+label+L"]("+target+suffix+L")";};
  const auto syntax=L"# "+std::wstring(row.client)+L"\n- "+makeLink(L"#1")+L" / "+makeLink(L"#2")+
                    L"\n\n"+makeLink(L"#1");
  const auto parsed=md::Parse(syntax);
  const auto preview=md::Render(parsed.document);
  Check(parsed.ok && parsed.warnings.empty() && preview.ok && preview.links.size()==3 &&
        preview.links.front().url==preview.links.back().url,"Same friendly name appears three times for two destinations");
  if(preview.links.size()!=3) return;
  cn::NotePage page{L"Main",true,preview.rtf,{}};
  page.id=100+n;
  page.active=true;
  page.pinned=n%2!=0;
  page.zoom=n%2==0?25:400;
  page.status=n%5;
  page.tags={std::wstring(row.client),L"Follow up"};
  page.linkRangesKnown=true;
  page.links={{label,target+L"#1"},{label,target+L"#2"}};
  for(unsigned i=0;i<3;++i) {
    const auto &link=preview.links[i];
    Check(preview.plain.substr(link.first,link.last-link.first)==label && link.url==page.links[i%2].second,
          "Rendered UTF-16 positions resolve the exact friendly text and destination");
    page.linkRanges.push_back({link.first,link.last,i%2});
  }
  const auto client=root/row.client;
  fs::create_directory(client);
  Check(cn::WriteNotebook(client,{page},cn::ReadNotebook(client)),"Save the original notebook");
  const auto first=cn::ReadNotebook(client);
  Check(first.status==cn::ReadStatus::Ok && first.pages.size()==1 &&
        first.pages.front().linkRanges==page.linkRanges,"Open the original v5 occurrence map");
  auto moved=page;
  for(auto &range:moved.linkRanges)range.target=1-range.target;
  cn::RememberRevision(moved,page.rtf,true,&page.links,&page.linkRanges,true);
  Check(moved.history.size()==1 && moved.history.front().linkRanges==page.linkRanges,
        "Changing only the link ownership retains the preceding map in history");
  Check(cn::WriteNotebook(client,{moved},first),"Commit the changed occurrence order");
  const auto current=cn::ReadNotebook(client);
  Check(current.status==cn::ReadStatus::Ok && current.pages.size()==1 &&
        current.pages.front().linkRanges==moved.linkRanges && current.pages.front().links==page.links &&
        current.pages.front().history.size()==1 && current.pages.front().history.front().links==page.links &&
        current.pages.front().history.front().linkRanges==page.linkRanges && current.pages.front().tags==page.tags &&
        current.pages.front().zoom==page.zoom && current.pages.front().status==page.status,
        "Reload the new and previous targets independently with all metadata");
  const auto bytes=ReadBytes(client/cn::kNotebookFileName);
  auto invalid=moved;
  if(n%3==0)invalid.linkRanges[1].first=invalid.linkRanges[0].last-1;
  else if(n%3==1)invalid.history[0].linkRanges.back().target=2;
  else invalid.linkRangesKnown=false;
  Check(!cn::WriteNotebook(client,{invalid},current) && !cn::WriteNotebook(client,{page},first) &&
        ReadBytes(client/cn::kNotebookFileName)==bytes,"Reject malformed occurrences and a stale save without rewriting history");
}
