// Enumerate the client's own browser slots, including legacy/hybrid clients.
// A not-yet-opened imported browser still owns an ordered pending tree.
struct CaptureStatus {
  size_t omitted=0;
  std::wstring unavailable;
};
static void CaptureBookmarks(const fs::path &root,Client &client,CaptureStatus &status,size_t &remaining) {
  namespace bm=client_bookmarks;
  std::wstring why;
  client_deletion_safety::BoundTree owner;
  std::vector<ClientBrowserProfileLocation> slots;
  if(!owner.CaptureNamespace(root,why) || !CollectClientBrowserProfileLocations(client.name,root,slots)) {
    status.unavailable=L"Could not verify this client's browser folders.";return;
  }
  const auto report=[&](unsigned b,const std::wstring &problem) {
    if(!status.unavailable.empty())status.unavailable+=L"\n";
    status.unavailable+=std::wstring(bm::browsers[b])+L" - "+(problem.empty()?L"Could not read bookmarks.":problem);
  };
  const auto append=[&](unsigned b,bm::Tree &tree) {
    if(tree.empty())return;
    std::string data;
    if(!bm::Encode(tree,data,why) || data.size()>remaining ||
        client.bookmarks.size()+tree.size()>bm::maxNodes) {
      report(b,L"Too many favorites for this setup. Share fewer clients at once.");return;
    }
    remaining-=data.size();
    client.bookmarks.insert(client.bookmarks.end(),std::make_move_iterator(tree.begin()),std::make_move_iterator(tree.end()));
  };
  for(unsigned b=0;b<=bm::firefox;++b) {
    bool present=false;
    for(const auto &slot:slots) {
      if(static_cast<unsigned>(slot.browser)!=b)continue;
      present=true;
      bm::Capture capture;
      why.clear();
      if(!bm::ReadSlot(slot.profileRoot,b,capture,why))report(b,why);
      else {
        status.omitted+=capture.skipped;
        append(b,capture.tree);
      }
    }
    if(!present) {
      bm::Tree pending;std::string bytes;
      why.clear();
      if(!bm::ReadPending(root,b,pending,bytes,why))report(b,why);
      else append(b,pending);
    }
  }
  if(!owner.Verify(why) || !bm::Valid(client.bookmarks)) {
    client.bookmarks.clear();status.unavailable=L"The client's browser folders changed. Try again.";
  }
}

// Included inside transfer_ui. Keep selections separate from the client's
// original tree so switching formats, cancelling, or unchecking a client is
// reversible. A bookmark is identified by its position, never just its title.
namespace view=client_links_ui::editor_view;
using Exclusions=std::vector<std::set<size_t>>;
struct SiteReview {
  const Package &clients;
  const std::vector<Action> &actions;
  const bool favorites;
  Exclusions marked;
  // The third review lists only eligible saved links. Here checked rows
  // are positive approvals, independent of the ordinary inclusion checks.
  const Exclusions *skippedLinks=nullptr;
  bool receiving=false,firstReview=false;
  const std::vector<client_link_import::Plan> *updates=nullptr;
  std::set<size_t> presented;
  view::Fonts fonts;
  struct Page { size_t client;unsigned browser;size_t end=0; };
  struct RowData {size_t client,index;std::wstring header;};
  std::vector<Page> pages;
  std::vector<RowData> rows;
  size_t page=0,included=0,total=0;
  UINT dpi=0;
  bool loading=false;
  RECT listFrame{},urlFrame{},notice{},bottomLine{};

  const std::wstring &Address(const RowData &row) const {
    const auto &c=clients.at(row.client);
    return favorites?c.bookmarks.at(row.index).url:c.links.at(row.index).url;
  }
  const std::wstring &Title(const RowData &row) const {
    const auto &c=clients.at(row.client);
    return favorites?c.bookmarks.at(row.index).title:c.links.at(row.index).label;
  }
  bool Offered(size_t client,size_t index) const {
    if(actions.at(client)==Action::Skip)return false;
    if(!skippedLinks)return updates!=nullptr;
    return !skippedLinks->at(client).contains(index) && (!receiving || clients.at(client).openLinks.contains(index));
  }
  const wchar_t *Status(const RowData &row) const {
    if(!updates)return L"";
    if(actions.at(row.client)==Action::Add)return L"New client";
    using enum client_link_import::Kind;
    switch(updates->at(row.client).kinds.at(row.index)) {
      case Add:return L"New";
      case Separate:return L"New name";
      case Saved:return L"Saved";
      case Opens:return L"Already opens";
    }
    return L"";
  }
  void Update(HWND dlg) {
    Label(dlg,IDC_REVIEW_TOTAL,std::format(L"{} of {} included",included,total));
    const auto cursor=SendDlgItemMessageW(dlg,IDC_REVIEW_ITEMS,LB_GETCARETINDEX,0,0);
    if(cursor>=0 && static_cast<size_t>(cursor)<rows.size())
      Label(dlg,IDC_MOVE_URLS,Address(rows[cursor]));
    else Label(dlg,IDC_MOVE_URLS,L"");
  }
  void ReadChecks(HWND dlg) {
    const auto list=GetDlgItem(dlg,IDC_REVIEW_ITEMS);
    for(size_t j=0;j<rows.size();++j) {
      const auto on=SendMessageW(list,LB_GETSEL,j,0);
      if(on==LB_ERR)throw std::runtime_error("Missing review item");
      auto &set=marked.at(rows[j].client);
      if(skippedLinks?on!=0:on==0)set.insert(rows[j].index);
      else set.erase(rows[j].index);
    }
  }
  void AddRow(HWND list,RowData row) {
    auto name=Title(row);
    if(name.empty())name=client_links::Authority(Address(row));
    std::wstring text=name+L" - "+Address(row);
    if(updates)text=Status(row)+(L" \u00b7 "+text);
    if(!row.header.empty())text=row.header+L" - "+text;
    const auto flag=marked.at(row.client).contains(row.index);
    rows.push_back(std::move(row));
    const auto at=SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
    if(at!=static_cast<LRESULT>(rows.size()-1) ||
       SendMessageW(list,LB_SETSEL,skippedLinks?flag:!flag,at)==LB_ERR)
      throw std::runtime_error("Could not display every site");
  }
  void Totals(HWND dlg) {
    const auto count=SendDlgItemMessageW(dlg,IDC_REVIEW_ITEMS,LB_GETSELCOUNT,0,0);
    if(count<0 || static_cast<size_t>(count)>rows.size())throw std::runtime_error("Missing selection");
    included=static_cast<size_t>(count);
    total=rows.size();
    // The count covers this client and browser. Changing pages retains each
    // page's exact choices, including two sites with identical names.
    Update(dlg);
  }
  void Fill(HWND dlg,size_t selected) {
    loading=true;
    auto list=GetDlgItem(dlg,IDC_REVIEW_ITEMS);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    page=selected;rows.clear();
    const auto &part=pages.at(page);
    if(skippedLinks || updates) {
      // A single overview for ordinary setups. For very large collections
      // the client chooser is paged at client boundaries to bound list size.
      for(size_t owner=part.client;owner<part.end;++owner) {
        const auto &c=clients.at(owner);
        bool first=true;
        // A large setup may span several groups. Never approve suggestions
        // from a group that wasn't presented to the recipient.
        const bool suggest=skippedLinks && firstReview && presented.insert(owner).second;
        for(size_t j=0;j<c.links.size();++j)if(Offered(owner,j)) {
          if(suggest)marked[owner].insert(j);
          AddRow(list,{owner,j,first?c.name:L""});
          first=false;
        }
      }
    } else {
      const auto &c=clients.at(part.client);
      std::vector<std::wstring> folders;
      unsigned lastRoot=~0u,lastDepth=0;
      bool changed=true;
      for(size_t i=0;i<(favorites?c.bookmarks.size():c.links.size());++i) {
        std::wstring heading;
        if(favorites) {
          const auto &n=c.bookmarks.at(i);
          if(n.browser!=part.browser)continue;
          folders.resize(n.depth);
          if(n.Folder()) {
            folders.push_back(n.title.empty()?L"Untitled folder":n.title);
            changed=true;
            continue;
          }
          if(changed || lastRoot!=n.root || lastDepth!=n.depth) {
            heading=client_bookmarks::Shelf(n);
            for(const auto &folder:folders)heading+=L"  /  "+folder;
            changed=false;
          }
          lastRoot=n.root;lastDepth=n.depth;
        } else if(rows.empty())heading=L"Your regular browser";
        AddRow(list,{part.client,i,std::move(heading)});
      }
    }
    SendMessageW(list,LB_SETCARETINDEX,0,FALSE);
    SendMessageW(list,LB_SETTOPINDEX,0,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(list,nullptr,TRUE);loading=false;Totals(dlg);
  }
  void Layout(HWND dlg) {
    const auto scale=GetDpiForWindow(dlg);
    const bool changed=scale!=dpi;
    dpi=scale;
    const auto px=[&](int size){return ScaleByDpi(size,dpi);};
    if(changed) {
      fonts.Apply(dlg,{},IDC_MOVE_BADGE,IDC_REVIEW_TITLE,{},{IDC_REVIEW_INFO,IDOK});
      const auto list=GetDlgItem(dlg,IDC_REVIEW_ITEMS);
      for(size_t j=0;j<rows.size();++j)
        SendMessageW(list,LB_SETITEMHEIGHT,j,px(rows[j].header.empty()?47:75));
    }
    RECT rc{};GetClientRect(dlg,&rc);
    const int w=MulDiv(rc.right,96,dpi),h=MulDiv(rc.bottom,96,dpi);
    const bool tight=h<495;
    const int left=20,right=w-left,span=right-left;
    const auto place=[&](int id,int x,int y,int width,int height,bool visible=true) {
      const auto ctrl=GetDlgItem(dlg,id);
      if(!visible){ShowWindow(ctrl,SW_HIDE);return;}
      SetWindowPos(ctrl,nullptr,px(x),px(y),px(width),px(height),SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    };
    const int combo=tight?55:86,top=combo+39;
    const int footer=h-(tight?56:69),end=footer-(tight?9:14);
    const int address=end-(tight?46:122);
    const int edge=address-8;
    place(IDC_REVIEW_TITLE,left,tight?10:17,span,29);
    place(IDC_REVIEW_LEAD,left,50,span,34,!tight);
    place(IDC_REVIEW_CLIENT,left,combo,span-152,220);
    place(IDC_REVIEW_TOTAL,right-148,combo,148,28);
    listFrame={px(left),px(top),px(right),px(edge)};
    place(IDC_REVIEW_ITEMS,left+4,top+4,span-8,edge-top-8);
    urlFrame={px(left),px(address),px(right),px(address+46)};
    place(IDC_MOVE_URLS,left+9,address+5,span-15,36);
    notice=tight?RECT{}:RECT{px(left),px(end-64),px(right),px(end)};
    place(IDC_REVIEW_INFO,left+44,end-54,span-54,21,!tight);
    place(IDC_REVIEW_DETAIL,left+44,end-31,span-54,20,!tight);
    bottomLine={px(left),px(footer),px(right),px(footer+1)};
    const int y=footer+(h-footer-34)/2;
    place(IDC_MOVE_ALL_ROWS,left,y,83,34);
    place(IDC_MOVE_CLEAR_ROWS,left+90,y,78,34);
    place(IDCANCEL,right-218,y,77,34);
    place(IDOK,right-132,y,132,34);
    RedrawWindow(dlg,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
  }
  void Init(HWND dlg) {
    const auto title=skippedLinks?L"Links that open with clients":
        favorites?L"Review favorites and bookmarks":L"Review ctSpaces links";
    SetWindowTextW(dlg,(std::wstring(L"ctSpaces  -  ")+title).c_str());
    Label(dlg,IDC_REVIEW_TITLE,title);
    Label(dlg,IDC_REVIEW_LEAD,skippedLinks?
        (receiving?L"Check the links you trust. They'll open in your regular browser when you open each client.":
                   L"Suggest which links open with each client. Your teammate chooses whether to use them."):
        favorites?
        L"Choose which sites to include. Each client keeps its browser folders and toolbar order.":
        L"Choose links for each client. These always open in your regular browser.");
    Label(dlg,IDC_REVIEW_INFO,favorites?L"Only titles, addresses and folders":L"ctSpaces links open in your regular browser");
    Label(dlg,IDC_REVIEW_DETAIL,skippedLinks?
        L"Unchecked links stay saved. Nothing opens during import.":
        receiving?L"Review addresses before adding them to this PC.":
                  L"Check for private details in the full address before sharing.");
    if(updates) {
      Label(dlg,IDC_REVIEW_LEAD,skippedLinks?
          L"Check the additional links you want to open with each client. Your current choices stay on.":
          L"Choose the links to include. A numbered name keeps both addresses when a name is taken.");
      Label(dlg,IDC_REVIEW_DETAIL,skippedLinks?
          L"Nothing opens during import. Existing choices stay on.":
          L"Clearing a check never removes a link from this PC.");
    }
    if(skippedLinks)Label(dlg,IDOK,receiving?L"Use checked links":L"Apply choices");
    SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))));
    ApplyCleanupDialogTheme(dlg);
    const auto combo=GetDlgItem(dlg,IDC_REVIEW_CLIENT);
    SetWindowTheme(combo,g_bThemeIsDark?L"DarkMode_CFD":L"Explorer",nullptr);
    const auto add=[&](size_t client,unsigned browser,size_t end=0,bool overview=false) {
      std::wstring label=clients[client].name;
      if(favorites)label+=std::wstring(L"   \u00b7   ")+client_bookmarks::browsers[browser];
      if(overview)label=L"All selected clients";
      else if((skippedLinks || updates) && end>client+1)
        label=std::format(L"{}  \u2013  {}",label,clients[end-1].name);
      if(SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()))!=static_cast<LRESULT>(pages.size()))
        throw std::runtime_error("Could not add a client to the review");
      pages.push_back({client,browser,end});
    };
    std::vector<size_t> owners;
    size_t start=0,last=0,pending=0;
    for(size_t i=0;i<clients.size();++i)if(actions[i]!=Action::Skip) {
      if(skippedLinks || updates) {
        size_t count=0;
        for(size_t j=0;j<clients[i].links.size();++j)if(Offered(i,j))++count;
        if(!count)continue;
        owners.push_back(i);
        if(pending+count>1500){add(start,0,last+1);pending=0;}
        if(!pending)start=i;
        pending+=count;last=i;
      } else if(favorites) {
        if(actions[i]==Action::Links)continue;
        std::array<bool,4> found{};
        for(const auto &n:clients[i].bookmarks)if(!n.Folder())found.at(n.browser)=true;
        for(unsigned b=0;b<found.size();++b)if(found[b])add(i,b);
      } else if(!clients[i].links.empty())add(i,0);
    }
    if(pending) {
      const bool singleGroup=pages.empty();
      add(start,0,last+1,singleGroup && owners.size()>1);
      if(singleGroup && owners.size()>1)
        for(auto i:owners)add(i,0,i+1);
    }
    if(pages.empty()){EndDialog(dlg,IDCANCEL);return;}
    SendMessageW(combo,CB_SETCURSEL,0,0);
    const auto dpiNow=GetDpiForWindow(dlg);
    MONITORINFO monitor{sizeof(monitor)};
    if(GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&monitor)) {
      const auto work=monitor.rcWork;
      const int width=(std::min)(ScaleByDpi(632,dpiNow),int(work.right-work.left-12));
      const int height=(std::min)(ScaleByDpi(690,dpiNow),int(work.bottom-work.top-12));
      SetWindowPos(dlg,nullptr,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    Layout(dlg);Fill(dlg,0);
  }
  void Draw(const DRAWITEMSTRUCT &ds) const {
    if(ds.itemID>=rows.size())return;
    const auto &row=rows.at(ds.itemID);
    const auto px=[&](int n){return ScaleByDpi(n,dpi);};
    const auto ink=g_themeColors.crControlText;
    const auto bg=g_themeColors.crControl;
    NotesPaintBuffer buffer(ds.hDC,ds.rcItem);HDC dc=buffer.dc();
    FillRect(dc,&ds.rcItem,g_hbrThemeControl);
    RECT rc=ds.rcItem;
    if(!row.header.empty()) {
      RECT band=rc;band.bottom=band.top+px(27);
      const auto tint=BlendColor(bg,ink,7);
      DrawRoundedRect(dc,band,tint,tint,px(5));
      client_links_ui::Glyph(dc,{band.left+px(8),band.top,band.left+px(31),band.bottom},
          favorites?0xE8B7:0xE71B,client_links_ui::IconInk(client_links::Icon::Link,true),px(14));
      band.left+=px(36);band.right-=px(8);
      view::Label(dc,band,row.header.c_str(),fonts.strong,ink);
      rc.top+=px(28);
    }
    rc.left+=px(11);
    view::Check(dc,rc,(ds.itemState&ODS_SELECTED)!=0,dpi);
    rc.left+=px(37);rc.right-=px(8);
    const int y=(rc.top+rc.bottom)/2;
    const auto &title=Title(row);
    const auto &url=Address(row);
    int titleEnd=rc.right;
    if(updates) {
      const bool add=actions.at(row.client)==Action::Add || updates->at(row.client).Adds(row.index);
      titleEnd-=px(108);
      view::Label(dc,{titleEnd+px(4),y-px(21),rc.right,y},Status(row),fonts.detail,
                  add?client_links_ui::IconInk(client_links::Icon::Globe,false):BlendColor(ink,bg,23),DT_RIGHT);
    }
    view::Label(dc,{rc.left,y-px(21),titleEnd,y},title.empty()?L"Untitled":title.c_str(),fonts.strong,ink);
    view::Label(dc,{rc.left,y,rc.right,y+px(19)},url.c_str(),fonts.detail,BlendColor(ink,bg,17));
    view::RowFocus(dc,ds,dpi);
  }
  static INT_PTR CALLBACK Dialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    try {
      auto *s=reinterpret_cast<SiteReview*>(GetWindowLongPtrW(dlg,DWLP_USER));
      if(msg==WM_INITDIALOG) {
        s=reinterpret_cast<SiteReview*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);s->Init(dlg);return TRUE;
      }
      if(!s)return FALSE;
      if(msg==WM_MEASUREITEM && wp==IDC_REVIEW_ITEMS && lp) {
        auto &m=*reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
        m.itemHeight=ScaleByDpi(m.itemID<s->rows.size() && !s->rows[m.itemID].header.empty()?75:47,GetDpiForWindow(dlg));
        return TRUE;
      }
      if(msg==WM_DRAWITEM && wp==IDC_REVIEW_ITEMS && lp){s->Draw(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}
      if(msg==WM_ERASEBKGND && wp) {
        const auto dc=reinterpret_cast<HDC>(wp);
        view::DrawPage(dlg,dc,s->notice);
        view::Frame(dlg,dc,IDC_REVIEW_ITEMS,s->listFrame);
        view::Frame(dlg,dc,IDC_MOVE_URLS,s->urlFrame);
        FillRect(dc,&s->bottomLine,g_hbrThemeBorder);
        if(!IsRectEmpty(&s->notice)) {
          auto icon=s->notice;icon.left+=ScaleByDpi(9,s->dpi);icon.right=icon.left+ScaleByDpi(26,s->dpi);
          client_links_ui::Glyph(dc,icon,0xE72E,client_links_ui::IconInk(client_links::Icon::Globe,false),ScaleByDpi(17,s->dpi));
        }
        return TRUE;
      }
      if(auto common=view::CommonMessage(dlg,msg,wp,lp))return *common;
      if(auto themed=HandleCleanupDialogTheme(dlg,msg,wp,lp))return *themed;
      if(msg==WM_SIZE && wp!=SIZE_MINIMIZED){s->Layout(dlg);return TRUE;}
      if(msg==WM_GETMINMAXINFO && lp) {
        const auto dpiNow=GetDpiForWindow(dlg);
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={ScaleByDpi(488,dpiNow),ScaleByDpi(370,dpiNow)};return TRUE;
      }
      if(msg==WM_DPICHANGED && lp) {
        const auto &r=*reinterpret_cast<const RECT*>(lp);
        SetWindowPos(dlg,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
        s->Layout(dlg);return TRUE;
      }
      if(msg==WM_CLOSE){EndDialog(dlg,IDCANCEL);return TRUE;}
      if(msg!=WM_COMMAND || s->loading)return FALSE;
      switch(LOWORD(wp)) {
        case IDC_REVIEW_CLIENT:
          if(HIWORD(wp)==CBN_SELCHANGE) {
            s->ReadChecks(dlg);
            s->Fill(dlg,static_cast<size_t>(SendDlgItemMessageW(dlg,IDC_REVIEW_CLIENT,CB_GETCURSEL,0,0)));
          }
          return TRUE;
        case IDC_REVIEW_ITEMS:
          if(HIWORD(wp)==LBN_SELCHANGE || HIWORD(wp)==LBN_SETFOCUS)s->Totals(dlg);
          return TRUE;
        case IDC_MOVE_CLEAR_ROWS:case IDC_MOVE_ALL_ROWS:
          SendDlgItemMessageW(dlg,IDC_REVIEW_ITEMS,LB_SETSEL,LOWORD(wp)==IDC_MOVE_ALL_ROWS,-1);
          s->Totals(dlg);return TRUE;
        case IDOK:s->ReadChecks(dlg);EndDialog(dlg,IDOK);return TRUE;
        case IDCANCEL:EndDialog(dlg,IDCANCEL);return TRUE;
      }
    } catch(...) {Warn(dlg,L"Could not display all the sites. Your previous choices are unchanged.");EndDialog(dlg,IDCANCEL);}
    return FALSE;
  }
};

enum class ImportMode { Add, Links, Both };
struct SetupPanel {
  view::Fonts fonts;
  bool send=false,full=false,hasMatches=false,mixed=false;
  ImportMode mode=ImportMode::Add;
  bool LinksOnly() const {return mode==ImportMode::Links;}
  bool Combined() const {return mode==ImportMode::Both;}
  bool Updates() const {return mode!=ImportMode::Add;}
  size_t adding=0,updating=0;
  UINT dpi=0;
  RECT topLine{},bottomLine{},table{},choices{},notice{};
  size_t count=0,conflicts=0;
  std::wstring sites,links,startup,hint;
  void Hint(HWND dlg) const {
    RECT r{};
    const auto field=GetDlgItem(dlg,IDC_MOVE_HINT);
    if(!field || !GetClientRect(field,&r))return;
    const bool shortForm=r.bottom<ScaleByDpi(38,GetDpiForWindow(dlg));
    Label(dlg,IDC_MOVE_HINT,shortForm?
        (full?L"Keep full backups private.":L"Links use your regular browser."):hint);
  }

  void Layout(HWND dlg,Style &style) {
    const auto scale=GetDpiForWindow(dlg);
    const auto list=GetDlgItem(dlg,IDC_MOVE_LIST);
    if(!list)return;
    if(dpi!=scale) {
      if(dpi)style.InitImages(list,scale);
      dpi=scale;
      fonts.Apply(dlg,{},IDC_MOVE_BADGE,IDC_MOVE_TITLE,{IDC_MOVE_ITEMS,IDC_MOVE_DESC},
                  {IDC_MOVE_TOTAL,IDC_MOVE_NOTICE,IDOK});
    }
    RECT rc{};GetClientRect(dlg,&rc);
    const int w=MulDiv(rc.right,96,dpi),h=MulDiv(rc.bottom,96,dpi);
    const bool compact=w<852 || h<500,tight=compact || h<609;
    const int margin=compact?12:24,gap=tight?8:12,right=w-margin;
    const int side=(std::min)(394,(std::max)(303,w*35/100));
    const int x=right-side,end=x-(compact?12:24),span=end-margin;
    const int header=compact?50:tight?62:76,footer=h-(compact?50:tight?62:74);
    const int body=header+(tight?10:18),bottom=footer-(tight?9:16);
    const int height=tight?34:40,tab=tight?30:34;
    const auto px=[&](int value){return ScaleByDpi(value,dpi);};
    const auto rect=[&](int a,int b,int c,int d){return RECT{px(a),px(b),px(c),px(d)};};
    const auto place=[&](int id,int l,int t,int width,int ht,bool visible=true) {
      auto control=GetDlgItem(dlg,id);
      if(!visible){ShowWindow(control,SW_HIDE);return;}
      SetWindowPos(control,nullptr,px(l),px(t),(std::max)(1,px(width)),(std::max)(1,px(ht)),
                   SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    };
    topLine=rect(margin,header,right,header+1);bottomLine=rect(margin,footer,right,footer+1);
    place(IDC_MOVE_BADGE,margin,header/2-19,38,38);
    place(IDC_MOVE_TITLE,margin+52,header/2-(compact?15:26),w-2*margin-214,30);
    place(IDC_MOVE_HEAD,margin+52,header/2+5,w-2*margin-214,21,!compact);
    place(IDC_MOVE_BACK,right-151,(header-height)/2,151,height);
    const bool modes=send || hasMatches;
    const int first=mixed?(span-16)*37/100:(span-8)/2;
    const int second=mixed?(span-16)*28/100:span-first-8;
    place(IDC_MOVE_MODE_MERGE,margin,body,first,tab,modes);
    place(IDC_MOVE_MODE_REPLACE,margin+first+8,body,second,tab,modes);
    place(IDC_MOVE_MODE_BOTH,margin+first+second+16,body,span-first-second-16,tab,mixed);
    place(IDC_MOVE_DESC,margin,body,span>415?175:145,tab,!modes);
    place(IDC_MOVE_DETAILS,margin+(span>415?180:150),body,span-(span>415?180:150),tab,!modes);
    const int start=body+tab+gap;
    const int summary=bottom-(tight?74:80);
    table=rect(margin,start,end,summary-8);
    place(IDC_MOVE_LIST,margin+4,start+4,span-8,summary-start-16);
    const auto btn=compact?74:102;
    place(IDC_MOVE_TOTAL,margin,summary,span-2*btn-14,tab);
    place(IDC_MOVE_ALL,end-btn*2-8,summary,btn,tab);
    place(IDC_MOVE_NONE,end-btn,summary,btn,tab);
    place(IDC_MOVE_SUMMARY,margin,summary+tab+6,span,bottom-summary-tab-6);
    place(IDC_MOVE_ITEMS,x,body,side-130,tab);
    place(IDC_MOVE_TAG,right-127,body,127,tab);
    const int col=compact?44:tight?48:56;
    place(IDC_MOVE_CONTENTS,x,start,side,col*2);
    const int top=start+col*2+gap,edge=top+col*(LinksOnly()?2:3)+6;
    choices=rect(x,top,right,edge);
    for(int i=0;i<2;++i) {
      const int y=top+3+(i && !LinksOnly()?col:0);
      place(i?IDC_MOVE_SCOPE:IDC_MOVE_FAVORITES,x+4,y,side-90,col,i || !LinksOnly());
      place(i?IDC_MOVE_REVIEW:IDC_MOVE_REVIEW_FAVORITES,right-79,y+(col-30)/2,70,30,i || !LinksOnly());
    }
    const int autoRow=edge-col-3;
    place(IDC_MOVE_START_LINKS,x+4,autoRow,side-90,col);
    place(IDC_MOVE_REVIEW_START,right-79,autoRow+(col-30)/2,70,30);
    const int info=bottom-(tight?55:64);
    const bool showNotice=info-edge>=39+2*gap;
    const int detail=showNotice?info-gap:bottom;
    place(IDC_MOVE_HINT,x,edge+gap,side,detail-edge-gap,detail-edge-gap>=17);
    Hint(dlg);
    notice=showNotice?rect(x,info,right,bottom):RECT{};
    place(IDC_MOVE_NOTICE,x+43,info+(tight?5:10),side-49,20,showNotice);
    place(IDC_MOVE_NOTICE_TEXT,x+43,info+(tight?27:32),side-49,20,showNotice);
    const int y=footer+(h-footer-height)/2;
    place(IDCANCEL,right-279,y,102,height);place(IDOK,right-165,y,165,height);
    RECT client{};GetClientRect(list,&client);
    int width=client.right-px(2);
    int browser=width>=px(507)?px(89):0,action=px(108);
    int bookmarks=width>=px(420)?px(92):0,saved=bookmarks?px(57):0;
    if(LinksOnly()) {
      browser=0;action=px(110);
      bookmarks=width>=px(413)?px(87):0;
      saved=width>=px(413)?px(85):0;
    }
    int opening=0;
    if(Combined()) {
      browser=width>=px(610)?px(74):0;action=px(102);
      bookmarks=width>=px(505)?px(90):0;
      saved=width>=px(422)?px(80):0;
      opening=width>=px(348)?px(71):0;
    }
    if(mixed)ListView_SetColumnWidth(list,5,opening);
    ListView_SetColumnWidth(list,0,(std::max)(px(95),width-browser-action-bookmarks-saved-opening));
    ListView_SetColumnWidth(list,1,browser);ListView_SetColumnWidth(list,2,action);
    ListView_SetColumnWidth(list,3,bookmarks);ListView_SetColumnWidth(list,4,saved);
    RedrawWindow(dlg,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
  }
  void Init(HWND dlg,Style &style,bool sharing) {
    send=sharing;
    const auto scale=GetDpiForWindow(dlg);
    MONITORINFO monitor{sizeof(monitor)};
    if(GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&monitor)) {
      const auto work=monitor.rcWork;
      const int width=(std::min)(ScaleByDpi(1136,scale),int(work.right-work.left-12));
      const int height=(std::min)(ScaleByDpi(719,scale),int(work.bottom-work.top-12));
      SetWindowPos(dlg,nullptr,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    Layout(dlg,style);
  }
  std::optional<INT_PTR> Paint(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    if(auto common=view::CommonMessage(dlg,msg,wp,lp))return common;
    const auto px=[&](int n){return ScaleByDpi(n,dpi);};
    if(msg==WM_ERASEBKGND && wp) {
      HDC dc=reinterpret_cast<HDC>(wp);
      view::DrawPage(dlg,dc,notice);
      FillRect(dc,&topLine,g_hbrThemeBorder);FillRect(dc,&bottomLine,g_hbrThemeBorder);
      view::Frame(dlg,dc,IDC_MOVE_LIST,table);
      DrawRoundedRect(dc,choices,g_themeColors.crControl,view::Border(false),px(8));
      const int sections=LinksOnly()?2:3;
      for(int i=1;i<sections;++i) {
        const int y=choices.top+px(3)+i*(choices.bottom-choices.top-px(6))/sections;
        RECT line{choices.left+px(5),y,choices.right-px(5),y+px(1)};
        FillRect(dc,&line,g_hbrThemeBorder);
      }
      if(!IsRectEmpty(&notice))
        client_links_ui::Glyph(dc,{notice.left+px(7),notice.top,notice.left+px(38),notice.bottom},
            full || !send?0xE72E:0xE7B3,client_links_ui::IconInk(client_links::Icon::Globe,false),px(17));
      return TRUE;
    }
    if(msg==WM_NOTIFY && lp) {
      const auto &draw=*reinterpret_cast<NMCUSTOMDRAW*>(lp);
      if(draw.hdr.code!=NM_CUSTOMDRAW || draw.dwDrawStage!=CDDS_PREPAINT)return std::nullopt;
      const auto id=draw.hdr.idFrom;
      if(id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE || id==IDC_MOVE_MODE_BOTH)view::DrawScope(dlg,draw,hasMatches);
      else if(id==IDC_MOVE_FAVORITES || id==IDC_MOVE_SCOPE || id==IDC_MOVE_START_LINKS) {
        const bool fav=id==IDC_MOVE_FAVORITES,autoOpen=id==IDC_MOVE_START_LINKS;
        view::ChoiceRow(draw,fonts.strong,fonts.detail,fav?0xE734:autoOpen?0xE8A7:0xE71B,
          client_links_ui::IconInk(autoOpen?client_links::Icon::Ticket:client_links::Icon::Globe,fav),
          fav?L"Favorites & bookmarks":autoOpen?L"Open with client":L"ctSpaces links",
          fav?sites:autoOpen?startup:links);
      } else return std::nullopt;
      SetWindowLongPtrW(dlg,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
      return TRUE;
    }
    if(msg==WM_DRAWITEM && lp) {
      const auto &ds=*reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
      if(wp==IDC_MOVE_BACK) {view::DrawAction(ds,0xE72B);return TRUE;}
      if(ds.CtlType==ODT_BUTTON && (ds.itemState&ODS_DISABLED)){view::DrawAction(ds);return TRUE;}
      if(wp==IDC_MOVE_CONTENTS) {
        HDC dc=ds.hDC;
        const auto &r=ds.rcItem;
        FillRect(dc,&r,g_hbrThemeWindow);
        DrawRoundedRect(dc,r,g_themeColors.crControl,view::Border(false),px(8));
        const int mid=(r.top+r.bottom)/2;
        const RECT line{r.left+px(5),mid,r.right-px(5),mid+px(1)};
        FillRect(dc,&line,g_hbrThemeBorder);
        for(int i=0;i<2;++i) {
          NMCUSTOMDRAW row{};row.hdr.hwndFrom=ds.hwndItem;row.hdc=dc;
          row.rc={r.left+px(5),i?mid+px(1):r.top+px(4),r.right-px(5),i?r.bottom-px(4):mid};
          const auto countText=std::format(L"{} client{}",count,count==1?L"":L"s");
          if(Combined()) {
            const auto amount=i?updating:adding;
            const auto title=std::format(L"{} client{} to {}",amount,amount==1?L"":L"s",i?L"update":L"add");
            view::ChoiceRow(row,fonts.strong,fonts.detail,i?0xE71B:0xE716,
              client_links_ui::IconInk(client_links::Icon::Ticket,i!=0),title,
              i?L"Links only. Profiles and Notes stay.":L"New clients get the selected setup.",false);
            continue;
          }
          const bool shortText=r.right-r.left<px(359);
          view::ChoiceRow(row,fonts.strong,fonts.detail,i?0xE72E:0xE716,
            client_links_ui::IconInk(client_links::Icon::Ticket,i!=0),
            !i?countText:LinksOnly()?L"Profiles stay intact":full?L"Includes private browser data":L"No profiles or Notes",
            LinksOnly()?(i?L"Notes and bookmarks stay as they are.":L"Only clients already on this PC."):
            !i?(full?L"Browser profiles, icons and Notes":L"Names, icons and browser choices"):
            full?L"Cookies, saved sessions and history":
            shortText?L"No passwords, cookies or sessions.":L"No passwords, cookies, history or sessions.",false);
        }
        return TRUE;
      }
    }
    if(msg==WM_CTLCOLORSTATIC && lp) {
      const auto id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
      if(id==IDC_MOVE_TAG || id==IDC_MOVE_HEAD || id==IDC_MOVE_SUMMARY || id==IDC_MOVE_DETAILS) {
        auto dc=reinterpret_cast<HDC>(wp);
        SetBkColor(dc,g_themeColors.crWindow);
        SetTextColor(dc,id==IDC_MOVE_TAG?client_links_ui::IconInk(client_links::Icon::Ticket,false):
            BlendColor(g_themeColors.crWindowText,g_themeColors.crWindow,16));
        return reinterpret_cast<INT_PTR>(g_hbrThemeWindow);
      }
    }
    return std::nullopt;
  }
};

