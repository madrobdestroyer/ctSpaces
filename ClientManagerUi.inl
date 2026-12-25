// Expanded view of the same checkbox selection used by the backup command.
namespace manager_ui {
using transfer_ui::Label;
using transfer_ui::Cell;
using transfer_ui::Show;
using transfer_ui::Warn;
constexpr UINT_PTR inventoryTimer=0x31A0;
struct Summary {
  std::wstring last,storage;
  int image=-1;
};
static std::wstring LastUsed(const fs::path &root) {
  const auto activity=client_activity::Read(root);
  if(!activity || activity->baseline)return L"\u2014";
  auto stamp=client_activity::ToFileTime(activity->time);
  FILETIME local{};SYSTEMTIME system{};
  wchar_t label[90]{};
  if(!FileTimeToLocalFileTime(&stamp,&local) || !FileTimeToSystemTime(&local,&system) ||
     !GetDateFormatEx(LOCALE_NAME_USER_DEFAULT,DATE_SHORTDATE,&system,nullptr,label,90,nullptr))return L"\u2014";
  return label;
}
static std::wstring SizeText(unsigned long long n) {
  if(n>=1073741824)return std::format(L"{:.1f} GB",n/1073741824.);
  if(n>=1048576)return std::format(L"{:.1f} MB",n/1048576.);
  if(n>=1024)return std::format(L"{} KB",(n+1023)/1024);
  return std::format(L"{} B",n);
}
// Cooperatively scan one client at a time. No background thread can outlive
// the dialog. Refuse junctions, and release all pins before starting a backup.
struct Inventory {
  struct Level {
    fs::path path;
    client_links::File guard;
    WIN32_FIND_DATAW entry{};
    HANDLE search=INVALID_HANDLE_VALUE;
    bool ready=false,valid=false;
    explicit Level(const fs::path &p):path(p),guard(CreateFileW(p.c_str(),FILE_LIST_DIRECTORY|FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)) {
      BY_HANDLE_FILE_INFORMATION info{};
      if(guard.h==INVALID_HANDLE_VALUE || !GetFileInformationByHandle(guard.h,&info) ||
         !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) || info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)return;
      search=FindFirstFileExW((p/L"*").c_str(),FindExInfoBasic,&entry,FindExSearchNameMatch,nullptr,0);
      ready=search!=INVALID_HANDLE_VALUE;
      valid=ready || GetLastError()==ERROR_FILE_NOT_FOUND;
    }
    ~Level(){if(search!=INVALID_HANDLE_VALUE)FindClose(search);}
  };
  client_deletion_safety::BoundTree root;
  std::vector<std::unique_ptr<Level>> stack;
  unsigned long long bytes=0;
  bool complete=true;
  explicit Inventory(const fs::path &folder) {
    std::wstring why;
    if(!root.CaptureNamespace(folder,why))complete=false;
    else stack.push_back(std::make_unique<Level>(folder));
  }
  bool Step() {
    if(stack.empty())return true;
    auto &level=*stack.back();
    if(!level.ready) {complete&=level.valid;stack.pop_back();return stack.empty();}
    auto data=level.entry;
    level.ready=FindNextFileW(level.search,&level.entry)!=FALSE;
    if(!level.ready && GetLastError()!=ERROR_NO_MORE_FILES)complete=false;
    if(!wcscmp(data.cFileName,L".") || !wcscmp(data.cFileName,L".."))return false;
    if(data.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)complete=false;
    else if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) {
      if(stack.size()>=128)complete=false;
      else stack.push_back(std::make_unique<Level>(level.path/data.cFileName));
    } else bytes+=(static_cast<unsigned long long>(data.nFileSizeHigh)<<32)+data.nFileSizeLow;
    return false;
  }
};
struct Panel {
  transfer_ui::Style style;
  std::vector<Summary> rows;
  int row=-1,scanning=-1;
  size_t next=0;
  std::unique_ptr<Inventory> inventory;
  client_links_ui::Books books;
  std::vector<client_links::Item> links;
  HICON logo=nullptr;
  ~Panel(){if(logo)DestroyIcon(logo);}
};
static void Restyle(HWND list) {transfer_ui::ThemeList(list);}
static void Columns(HWND dlg) {
  HWND list=GetDlgItem(dlg,IDC_BACKUP_CLIENTS);RECT rc{};GetClientRect(list,&rc);
  const auto dpi=GetDpiForWindow(dlg);
  const int available=rc.right-GetSystemMetricsForDpi(SM_CXVSCROLL,dpi)-ScaleByDpi(5,dpi);
  const int status=ScaleByDpi(96,dpi);
  const int date=available>=ScaleByDpi(440,dpi)?ScaleByDpi(104,dpi):0;
  const int size=available>=ScaleByDpi(390,dpi)?ScaleByDpi(85,dpi):0;
  ListView_SetColumnWidth(list,0,(std::max)(ScaleByDpi(90,dpi),available-status-date-size));
  ListView_SetColumnWidth(list,1,status);
  ListView_SetColumnWidth(list,2,date);
  ListView_SetColumnWidth(list,3,size);
}
static void Layout(HWND dlg) {
  auto *s=reinterpret_cast<BackupClientSelection*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if(!s || !s->panel)return;
  const auto dpi=GetDpiForWindow(dlg);
  const auto px=[dpi](int dip){return ScaleByDpi(dip,dpi);};
  RECT rc{};GetClientRect(dlg,&rc);
  const int w=MulDiv(rc.right,96,dpi),h=MulDiv(rc.bottom,96,dpi);
  const bool full=w>=838 && h>=512,compact=w<670 || h<475;
  const int side=full?(std::min)(378,w*34/100):0;
  const int left=18,right=w-18,divider=right-side;
  const int end=full?divider-24:right,span=end-left;
  const int footer=h-52;
  const auto place=[&](int id,int x,int y,int width,int height,bool visible=true){
    HWND ctrl=GetDlgItem(dlg,id);
    if(!ctrl)return;
    if(visible)SetWindowPos(ctrl,nullptr,px(x),px(y),px((std::max)(1,width)),px((std::max)(1,height)),
        SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
    else ShowWindow(ctrl,SW_HIDE);
  };
  place(IDC_MGR_TITLE,left,12,(std::max)(222,w-475),35);
  place(IDC_MGR_SHARE,right-402,15,126,32,s->managing && !compact);
  place(IDC_MGR_IMPORT,right-266,15,126,32,s->managing && !compact);
  place(IDC_MGR_NEW,right-130,15,130,32,s->managing && !compact);
  place(IDC_MGR_LEAD,left,61,span,19,!compact);
  const int query=compact?52:85;
  place(IDC_BACKUP_QUERY,left,query,span,29);
  for(int i=0;i<4;++i) {
    const int x=left+(span+6)*i/4;
    place(IDC_MGR_TAB_ALL+i,x,query+40,left+(span+6)*(i+1)/4-x-6,30,!compact);
  }
  const int table=compact?90:query+81;
  const int summary=footer-84;
  place(IDC_BACKUP_CLIENTS,left,table,span,summary-table-10);
  place(IDC_BACKUP_SUMMARY,left,summary,span-216,29);
  place(IDC_BACKUP_ALL,end-210,summary,100,29);
  place(IDC_BACKUP_NONE,end-102,summary,102,29);
  place(IDC_BACKUP_HINT,left,summary+38,span,40);
  place(IDC_MGR_LOGO,divider,63,40,42,full);
  place(IDC_MGR_NAME,divider+47,64,side-124,36,full);
  place(IDC_MGR_PIN,right-68,67,68,29,full && s->managing);
  place(IDC_MGR_OPEN,divider,120,side-102,36,full && s->managing);
  place(IDC_MGR_PICK,right-94,120,94,36,full && s->managing);
  const int profiles=s->managing?174:126;
  place(IDC_MGR_PROFILE_TITLE,divider,profiles,side,24,full);
  place(IDC_MGR_PROFILES,divider,profiles+31,side,45,full);
  const int links=profiles+88;
  place(IDC_MGR_LINK_TITLE,divider,links,side-121,26,full);
  place(IDC_MGR_CONFIG,right-107,links-4,107,29,full && s->managing);
  const int bottom=footer-(s->managing?116:68);
  place(IDC_MGR_LINKS,divider,links+36,side,bottom-links-36,full);
  place(IDC_MGR_INFO,divider,bottom+8,side,49,full);
  place(IDC_MGR_NOTES,divider,footer-49,(side-10)/2,31,full && s->managing);
  place(IDC_MGR_FOLDER,divider+(side-10)/2+10,footer-49,(side-10)/2,31,full && s->managing);
  place(IDC_MGR_RESTORE,left,footer,152,34,s->managing && w>=500);
  place(IDCANCEL,right-270,footer,94,34);
  place(IDOK,right-166,footer,166,34);
  Columns(dlg);InvalidateRect(dlg,nullptr,TRUE);
}
static bool Included(const BackupClientChoice &client,int filter) {
  switch(filter){
    case 1:return IsClientActiveAnyBrowser(client.name);
    case 2:return IsClientPinned(client.name);
    case 3:return client.archived;
    default:return true;
  }
}
static void Header(HWND dlg,BackupClientSelection &s) {
  if(!s.panel)return;
  static constexpr const wchar_t *titles[]={L"All clients",L"Open",L"Pinned",L"Archived"};
  for(int i=0;i<4;++i) {
    const auto n=std::count_if(s.clients.begin(),s.clients.end(),[&](const auto &c){return Included(c,i);});
    auto button=GetDlgItem(dlg,IDC_MGR_TAB_ALL+i);
    if(i==s.filter)SetPropW(button,L"ctSpaces.active-filter",reinterpret_cast<HANDLE>(1));
    else RemovePropW(button,L"ctSpaces.active-filter");
    Label(dlg,IDC_MGR_TAB_ALL+i,std::format(L"{}   {}",titles[i],n));
  }
  s.panel->inventory.reset();s.panel->next=0;s.panel->scanning=-1;
}
static void PaintRow(HWND dlg,BackupClientSelection &s,int row,size_t index) {
  const auto &c=s.clients.at(index);const auto &info=s.panel->rows.at(index);
  HWND list=GetDlgItem(dlg,IDC_BACKUP_CLIENTS);
  const auto status=c.archived?L"Archived":IsClientActiveAnyBrowser(c.name)?L"Open":IsClientPinned(c.name)?L"Pinned":L"Ready";
  Cell(list,row,1,status);
  Cell(list,row,2,info.last.empty()?L"\u2014":info.last);
  Cell(list,row,3,info.storage.empty()?L"\u2026":info.storage);
  LVITEMW item{};item.mask=LVIF_IMAGE;item.iImage=(std::max)(0,info.image);item.iItem=row;
  ListView_SetItem(list,&item);
}
static const wchar_t *ShortName(BrowserKind b) {
  switch(b){
    case BrowserKind::Chrome:return L"Chrome";
    case BrowserKind::Brave:return L"Brave";
    case BrowserKind::Firefox:return L"Firefox";
    default:return L"Edge";
  }
}
static void Select(HWND dlg,BackupClientSelection &s,int row) {
  auto &p=*s.panel;
  const bool selected=row>=0 && static_cast<size_t>(row)<s.shown.size();
  p.row=selected?row:-1;
  const auto *record=selected?&s.clients.at(s.shown[row]):nullptr;
  s.focus=record?record->name:std::wstring();
  fs::path root;
  const bool real=record && TryGetSafeClientProfilePath(s.focus,root) && IsSafeExistingDirectory(root);
  const bool available=real && !record->archived;
  const bool openable=available && s.managing;
  Label(dlg,IDC_MGR_NAME,selected?s.focus:L"No matching clients");
  Label(dlg,IDC_MGR_PIN,selected && IsClientPinned(s.focus)?L"Unpin":L"Pin");
  for(int id:{IDC_MGR_OPEN,IDC_MGR_PICK,IDC_MGR_CONFIG,IDC_MGR_NOTES,IDC_MGR_FOLDER,IDC_MGR_PIN})
    EnableWindow(GetDlgItem(dlg,id),openable);
  const UINT dpi=GetDpiForWindow(dlg);
  const HICON icon=real?GetClientIconForUi(s.focus,ScaleByDpi(36,dpi)):nullptr;
  HICON next=CopyIcon(icon?icon:LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES)));
  SendDlgItemMessageW(dlg,IDC_MGR_LOGO,STM_SETICON,reinterpret_cast<WPARAM>(next),0);
  if(p.logo)DestroyIcon(p.logo);
  p.logo=next;
  std::wstring profiles;
  if(real) {
    s.browser=static_cast<BrowserKind>(client_setup::Browser(root,static_cast<unsigned>(g_selectedBrowser)));
    for(auto b:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}) {
      fs::path slot,profile;
      if(GetNestedBrowserSlotPaths(root,b,slot,profile) && IsSafeExistingDirectory(slot)) {
        if(!profiles.empty())profiles+=L"   \u00B7   ";
        profiles+=ShortName(b);
      }
    }
    if(!IsV2ClientContainer(root)){
      if(!profiles.empty())profiles+=L"   \u00B7   ";
      profiles+=L"Legacy profile";
    }
  }
  Label(dlg,IDC_MGR_OPEN,L"Open in "+std::wstring(ShortName(s.browser)));
  Label(dlg,IDC_MGR_PROFILES,profiles.empty()?(real?L"Created on first open":L"\u2014"):profiles);
  HWND links=GetDlgItem(dlg,IDC_MGR_LINKS);
  SendMessageW(links,LB_RESETCONTENT,0,0);p.links.clear();p.books={};
  std::wstring why;
  if(available && p.books.LoadBoth(s.focus,why))p.links=p.books.Menu();
  else if(real && !available)why=L"Archived client";
  for(const auto &l:p.links) {
    auto detail=LinkDescription(l);
    const std::wstring caption=l.link.label+(detail.empty()?L"":L"     "+detail);
    if(SendMessageW(links,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(caption.c_str()))<0)
      throw std::runtime_error("Cannot show a saved link");
  }
  if(p.links.empty())SendMessageW(links,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(why.empty()?L"No saved links":L"Links unavailable"));
  EnableWindow(links,openable && !p.links.empty());
  Label(dlg,IDC_MGR_CONFIG,p.links.empty()?L"+ Add link":L"Edit links...");
  Label(dlg,IDC_MGR_INFO,!selected?L"Change your search or filter.":record->archived?
        L"Archived clients can still be backed up.":!s.managing?L"Selected backups include all saved links.":
        !why.empty()?why:p.links.empty()?L"Add work shortcuts for this client.":
        L"Double-click a link to open it in your work browser.");
}
static void OnFilter(HWND dlg,BackupClientSelection &s) {
  int row=-1;
  if(!s.shown.empty()) {
    row=0;
    for(size_t i=0;i<s.shown.size();++i)
      if(client_links::Equal(s.clients[s.shown[i]].name,s.focus)){row=static_cast<int>(i);break;}
    auto list=GetDlgItem(dlg,IDC_BACKUP_CLIENTS);
    ListView_SetItemState(list,row,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
    ListView_EnsureVisible(list,row,FALSE);
  }
  Select(dlg,s,row);
  if(!s.shown.empty())SetTimer(dlg,inventoryTimer,32,nullptr);
  else KillTimer(dlg,inventoryTimer);
}
static void Init(HWND dlg,BackupClientSelection &s) {
  HWND list=GetDlgItem(dlg,IDC_BACKUP_CLIENTS);
  s.panel=std::make_shared<Panel>();
  auto &p=*s.panel;
  p.rows.resize(s.clients.size());
  p.style.Init(dlg,list,IDC_MGR_TITLE,IDC_MGR_NAME);
  for(int id:{IDC_MGR_LINK_TITLE,IDC_MGR_PROFILE_TITLE})
    transfer_ui::Style::SetFont(dlg,id,p.style.subhead);
  transfer_ui::Column(list,2,L"Last used",102);transfer_ui::Column(list,3,L"Storage",85);
  s.focus=GetClientInputText();s.browser=g_selectedBrowser;
  if(s.managing)SetWindowTextW(dlg,L"ctSpaces  -  Manage clients");
  Label(dlg,IDC_MGR_TITLE,s.managing?L"Manage clients":L"Back up clients");
  Label(dlg,IDCANCEL,s.managing?L"Close":L"Cancel");
  Label(dlg,IDOK,s.managing?L"Back up selected...":L"Choose location...");
  Label(dlg,IDC_MGR_LEAD,s.managing?L"Search clients":L"Check the clients to include in this backup.");
  SendDlgItemMessageW(dlg,IDC_MGR_LINKS,LB_SETITEMHEIGHT,0,ScaleByDpi(32,GetDpiForWindow(dlg)));
  SetWindowTheme(GetDlgItem(dlg,IDC_MGR_LINKS),g_bThemeIsDark?L"DarkMode_Explorer":L"Explorer",nullptr);
  MONITORINFO monitor{sizeof(monitor)};RECT area{};GetWindowRect(dlg,&area);
  if(GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&monitor)){
    auto work=monitor.rcWork;
    int width=(std::min)(area.right-area.left,work.right-work.left-12);
    int height=(std::min)(area.bottom-area.top,work.bottom-work.top-12);
    SetWindowPos(dlg,nullptr,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
  }
}
static void Inspect(HWND dlg,BackupClientSelection &s) {
  auto &p=*s.panel;
  const auto until=GetTickCount64()+5;
  int budget=360;
  while(budget-->0 && GetTickCount64()<=until) {
    if(p.scanning<0) {
      while(p.next<s.shown.size() && !p.rows[s.shown[p.next]].storage.empty())++p.next;
      if(p.next==s.shown.size()){KillTimer(dlg,inventoryTimer);return;}
      p.scanning=static_cast<int>(p.next++);
    }
    const auto row=p.scanning;
    const auto index=s.shown.at(row);auto &result=p.rows.at(index);
    const auto &name=s.clients.at(index).name;
    if(!p.inventory) {
      const auto folder=g_sDataDir/L"Sites"/name;
      p.inventory=std::make_unique<Inventory>(folder);
      if(p.inventory->complete) {
        result.last=LastUsed(folder);
        if(result.image<0 && p.style.images && ImageList_GetImageCount(p.style.images)<1024){
          HICON icon=GetClientIconForUi(name,ScaleByDpi(22,GetDpiForWindow(dlg)));
          result.image=icon?ImageList_AddIcon(p.style.images,icon):0;
        }
      }
    }
    if(p.inventory->Step()) {
      result.storage=p.inventory->complete?SizeText(p.inventory->bytes):L"\u2014";
      p.inventory.reset();p.scanning=-1;PaintRow(dlg,s,row,index);
    }
  }
}
static void ChooseBrowser(HWND dlg,BackupClientSelection &s) {
  HMENU menu=CreatePopupMenu();if(!menu)return;
  struct Close {HMENU m;~Close(){DestroyMenu(m);}} close{menu};
  for(auto browser:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}){
    const bool installed=IsExactBrowserExecutable(GetBrowserExecutable(browser),browser);
    AppendMenuW(menu,MF_STRING|(installed?0:MF_GRAYED)|(browser==s.browser?MF_CHECKED:0),
                1+static_cast<int>(browser),GetBrowserDisplayName(browser));
  }
  RECT rect{};GetWindowRect(GetDlgItem(dlg,IDC_MGR_PICK),&rect);
  auto id=TrackThemedNotesMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN,rect.right,rect.bottom,dlg);
  if(id<1 || id>4)return;
  fs::path folder;std::wstring why;
  client_deletion_safety::BoundTree pin;
  std::string old;
  if(!TryGetSafeClientProfilePath(s.focus,folder) || !pin.CaptureNamespace(folder,why) ||
      !client_links::ReadBytes(folder/client_setup::preference,1,old,true,why) ||
      !client_links::Publish(folder/client_setup::preference,std::string(1,static_cast<char>('0'+id-1)),1,&old,why,
                             client_links::clientAnchors)) {
    Warn(dlg,why);return;
  }
  Select(dlg,s,s.panel->row);
}
static bool Handle(HWND dlg,BackupClientSelection &s,UINT msg,WPARAM wp,LPARAM lp) {
  if(client_links_ui::LinkListMessage(dlg,msg,lp,IDC_MGR_LINKS,s.panel?&s.panel->links:nullptr,true))return true;
  if(!s.panel || s.filling)return false;
  auto &p=*s.panel;
  if(msg==WM_DESTROY) {
    KillTimer(dlg,inventoryTimer);p.inventory.reset();
    for(int id=IDC_MGR_TAB_ALL;id<=IDC_MGR_TAB_ARCHIVE;++id)
      RemovePropW(GetDlgItem(dlg,id),L"ctSpaces.active-filter");
    return false;
  }
  if(msg==WM_TIMER && wp==inventoryTimer) {Inspect(dlg,s);return true;}
  if(msg==WM_NOTIFY && lp) {
    if(transfer_ui::PaintList(dlg,lp))return true;
    auto &n=*reinterpret_cast<NMLISTVIEW*>(lp);
    if(n.hdr.idFrom==IDC_BACKUP_CLIENTS && n.hdr.code==LVN_ITEMCHANGED &&
       (n.uChanged&LVIF_STATE) && ((n.uOldState^n.uNewState)&LVIS_SELECTED) &&
       (n.uNewState&LVIS_SELECTED))Select(dlg,s,n.iItem);
    if(n.hdr.idFrom==IDC_BACKUP_CLIENTS && n.hdr.code==NM_DBLCLK && s.managing &&
        n.iItem>=0 && !s.clients.at(s.shown.at(n.iItem)).archived) {
      Select(dlg,s,n.iItem);EndDialog(dlg,IDC_MGR_OPEN);return true;
    }
    return false;
  }
  if(msg!=WM_COMMAND)return false;
  const auto id=LOWORD(wp);
  if(id>=IDC_MGR_TAB_ALL && id<=IDC_MGR_TAB_ARCHIVE) {
    s.filter=id-IDC_MGR_TAB_ALL;FillBackupSelection(dlg,s);return true;
  }
  if(!s.managing)return false;
  if(id==IDC_MGR_SHARE) {
    if(!s.failed && !BackupSelectedNames(s).empty())EndDialog(dlg,id);
    return true;
  }
  if(id==IDC_MGR_NEW || id==IDC_MGR_RESTORE || id==IDC_MGR_IMPORT) {
    EndDialog(dlg,id);return true;
  }
  if(s.focus.empty() || IsClientArchived(s.focus))return false;
  if(id==IDC_MGR_PIN) {
    if(SelectPinnedClient(s.focus))ToggleSelectedClientPin();
    FillBackupSelection(dlg,s);return true;
  }
  if(id==IDC_MGR_PICK){ChooseBrowser(dlg,s);return true;}
  if(id==IDC_MGR_OPEN || id==IDC_MGR_NOTES || id==IDC_MGR_FOLDER) {
    EndDialog(dlg,id);return true;
  }
  if(id==IDC_MGR_CONFIG) {
    client_links_ui::Configure(dlg,s.focus);Select(dlg,s,p.row);return true;
  }
  if((id==IDC_MGR_LINKS && HIWORD(wp)==LBN_DBLCLK) ||
      (id==IDOK && GetFocus()==GetDlgItem(dlg,IDC_MGR_LINKS))) {
    auto row=SendDlgItemMessageW(dlg,IDC_MGR_LINKS,LB_GETCURSEL,0,0);
    if(row<0 || static_cast<size_t>(row)>=p.links.size())return true;
    client_links_ui::Books fresh;std::wstring why;
    if(!fresh.LoadBoth(s.focus,why) || !p.books.Unchanged(fresh)) {
      Select(dlg,s,p.row);Warn(dlg,L"These links changed. Choose the link again.");return true;
    }
    client_links_ui::Open(dlg,p.links[row].link.url);return true;
  }
  return false;
}
} // namespace manager_ui

static void ManageClients() {
  if(!transfer_ui::CanTransfer())return;
  try {
    BackupClientSelection s;std::wstring why;
    const auto sites=g_sDataDir/L"Sites";
    if(!ReadBackupClientChoices(sites,s,why)) {
      std::error_code error;
      if(fs::exists(sites,error) && (!IsSafeExistingDirectory(sites) || !fs::is_empty(sites,error))) {
        transfer_ui::Warn(g_hGui,why);return;
      }
      if(error){transfer_ui::Warn(g_hGui,why);return;}
      s={};
    }
    s.managing=true;
    const auto name=client_links_ui::Current();
    for(auto &c:s.clients)c.checked=client_links::Equal(c.name,name);
    const auto action=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_BACKUP_CLIENTS),g_hGui,
        BackupClientsDlgProc,reinterpret_cast<LPARAM>(&s));
    s.panel.reset();
    if(!transfer_ui::CanTransfer() || s.failed)return;
    switch(action) {
      case -1:transfer_ui::Warn(g_hGui,L"Manage clients could not be opened.");break;
      case IDC_MGR_NEW:
        SelectSessionTab(0,false);SetClientInputText(L"");FilterClientList(L"",false);
        UpdateIconPreviewForSelection(false);UpdatePinButtonState();FocusClientEdit();break;
      case IDC_MGR_SHARE:ShareSetup(BackupSelectedNames(s));break;
      case IDC_MGR_IMPORT:ImportSetup();break;
      case IDC_MGR_RESTORE:GuiProfRestoreAll();break;
      case IDOK: {
        const auto selected=BackupSelectedNames(s);
        if(s.accepted && !selected.empty())ExportChosenClients(&selected);
        break;
      }
      case IDC_MGR_OPEN:
        if(!IsClientArchived(s.focus))OpenPinnedClient(s.focus,s.browser);
        break;
      case IDC_MGR_FOLDER:
        if(SelectPinnedClient(s.focus))OpenSelectedClientFolder();
        break;
      case IDC_MGR_NOTES:
        if(SelectPinnedClient(s.focus))ShowClientNotes(s.focus);
        break;
    }
  } catch(...) {transfer_ui::Warn(g_hGui,L"ctSpaces could not complete the selected client action.");}
}
