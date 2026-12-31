// Expanded view of the same checkbox selection used by the backup command.
namespace manager_ui {
namespace view=client_links_ui::editor_view;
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
  view::Fonts fonts;
  UINT dpi=0;
  RECT search{},table{},linkFrame{},topLine{},bottomLine{},notice{},actions{};
  BY_HANDLE_FILE_INFORMATION identity{};
  bool details=false,ready=false,dirty=false,prompt=false,review=false;
  std::wstring query,profileTitle,profileDetail,notesDetail;
  BrowserKind beforeBrowser=BrowserKind::Edge;
  std::string preference;
  client_workspace::Record record;
  client_workspace::Selection initial;
  wchar_t noticeIcon=0xE8A7;
  bool pinned=false;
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
  // The list's client rectangle already excludes a visible scrollbar.
  const int available=rc.right-ScaleByDpi(2,dpi);
  const int status=ScaleByDpi(96,dpi);
  const int date=available>=ScaleByDpi(440,dpi)?ScaleByDpi(104,dpi):0;
  const int size=available>=ScaleByDpi(390,dpi)?ScaleByDpi(85,dpi):0;
  ListView_SetColumnWidth(list,0,(std::max)(ScaleByDpi(90,dpi),available-status-date-size));
  ListView_SetColumnWidth(list,1,status);
  ListView_SetColumnWidth(list,2,date);
  ListView_SetColumnWidth(list,3,size);
}
// Both the manager and the backup picker keep native list, search and button
// behavior. Bounds are in logical pixels and the painted frames follow the
// same layout, including in the compact single-column view.
static void Layout(HWND dlg) {
  auto *s=reinterpret_cast<BackupClientSelection*>(GetWindowLongPtrW(dlg,DWLP_USER));
  if(!s || !s->panel)return;
  auto &p=*s->panel;
  const UINT dpi=GetDpiForWindow(dlg);
  const auto px=[dpi](int dip){return ScaleByDpi(dip,dpi);};
  RECT rc{};GetClientRect(dlg,&rc);
  const int w=MulDiv(rc.right,96,dpi),h=MulDiv(rc.bottom,96,dpi);
  if(!w || !h)return;
  if(p.dpi!=dpi) {
    p.dpi=dpi;
    p.fonts.Apply(dlg,{},IDC_MGR_BADGE,IDC_MGR_TITLE,
        {IDC_MGR_NAME,IDC_MGR_LINK_TITLE,IDC_MGR_PROFILE_TITLE},
        {IDC_MGR_INFO_TITLE,IDC_BACKUP_SUMMARY,IDC_MGR_NEW,IDC_MGR_OPEN,IDOK});
    p.style.InitImages(GetDlgItem(dlg,IDC_BACKUP_CLIENTS),dpi);
  }
  const bool full=w>=812 && h>=484;
  const bool compact=w<670 || h<475;
  const bool tight=compact || h<616;
  const bool narrow=s->managing && !full;
  const bool detail=full || (narrow && p.details);
  const bool master=!narrow || !p.details;
  const bool filters=master && (!compact || (w>=466 && h>=389));
  const int left=compact?14:full?24:20,right=w-left;
  const int side=full?(std::min)(394,(std::max)(310,w*35/100)):right-left;
  const int divider=right-side;
  const int end=full?divider-24:right,span=end-left;
  const int header=compact?50:tight?62:76;
  const int footer=h-(compact?54:tight?62:74);
  const int body=header+(tight?10:18),bottom=footer-(tight?8:16);
  const int field=tight?34:40,gap=tight?7:12,tabHeight=tight?30:34;
  const int tabs=body+field+gap;
  const auto rect=[&](int l,int t,int r,int b){return RECT{px(l),px(t),px(r),px(b)};};
  const auto place=[&](int id,int x,int y,int width,int height,bool visible=true){
    HWND ctrl=GetDlgItem(dlg,id);
    if(!ctrl)return;
    if(visible)SetWindowPos(ctrl,nullptr,px(x),px(y),(std::max)(1,px(x+width)-px(x)),
        (std::max)(1,px(y+height)-px(y)),SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
    else ShowWindow(ctrl,SW_HIDE);
  };
  const bool tools=s->managing && master;
  const int headingWidth=(tools?right-422:right)-left-52-(narrow && !tools?148:0);
  const bool subtitle=!compact && headingWidth>=418;
  p.topLine=rect(left,header,right,header+1);
  p.bottomLine=rect(left,footer,right,footer+1);
  place(IDC_MGR_BADGE,left,header/2-19,38,38,!tools || !compact);
  place(IDC_MGR_TITLE,left+52,header/2-(subtitle?26:15),headingWidth,30,!tools || !compact);
  place(IDC_MGR_LEAD,left+52,header/2+5,headingWidth,20,subtitle);
  const int toolY=(header-field)/2;
  place(IDC_MGR_SHARE,right-410,toolY,116,field,tools);
  place(IDC_MGR_IMPORT,right-282,toolY,138,field,tools);
  place(IDC_MGR_NEW,right-132,toolY,132,field,tools);
  Label(dlg,IDC_MGR_SWITCH,master?L"Client settings":L"All clients");
  place(IDC_MGR_SWITCH,right-132,master?body:toolY,132,field,narrow);
  const int searchEnd=end-(narrow?142:0);
  p.search=master?rect(left,body,searchEnd,body+field):RECT{};
  place(IDC_BACKUP_QUERY,left+38,body+(field-20)/2,searchEnd-left-49,20,master);
  for(int i=0;i<4;++i) {
    const int x=left+(span+8)*i/4;
    place(IDC_MGR_TAB_ALL+i,x,tabs,left+(span+8)*(i+1)/4-x-8,tabHeight,filters);
  }
  const int table=filters?tabs+tabHeight+gap:tabs;
  const int summary=bottom-(tight?74:76);
  p.table=master?rect(left,table,end,summary-8):RECT{};
  place(IDC_BACKUP_CLIENTS,left+4,table+4,span-8,summary-table-16,master);
  place(IDC_BACKUP_SUMMARY,left,summary,span-222,tabHeight,master);
  place(IDC_BACKUP_ALL,end-216,summary,106,tabHeight,master);
  place(IDC_BACKUP_NONE,end-102,summary,102,tabHeight,master);
  const int hint=summary+tabHeight+5;
  place(IDC_BACKUP_HINT,left,hint,span,bottom-hint,master);

  const bool actions=detail && s->managing;
  place(IDC_MGR_LOGO,divider,body,40,field,detail);
  place(IDC_MGR_NAME,divider+49,body,side-(actions?182:49),field,detail);
  place(IDC_MGR_PIN,right-126,body+(field-tabHeight)/2,84,tabHeight,actions);
  place(IDC_MGR_MORE,right-34,body+(field-tabHeight)/2,34,tabHeight,actions);
  place(IDC_MGR_OPEN,right-114,tabs,114,tabHeight,actions);
  place(IDC_MGR_PROFILE_TITLE,divider,tabs,actions?side-117:128,tabHeight,detail);
  place(IDC_MGR_PROFILES,divider+130,tabs+2,side-130,39,detail && !s->managing);
  const int start=tabs+tabHeight+gap;
  const int row=tight?42:47;
  p.actions=actions?rect(divider,start,right,start+2*row+8):RECT{};
  const int actionWidth=side<350?86:94;
  for(int i=0;i<2;++i) {
    const int y=start+4+i*row;
    place(i?IDC_MGR_START_NOTES:IDC_MGR_PROFILE,divider+4,y,side-actionWidth-18,row,actions);
    place(i?IDC_MGR_NOTES:IDC_MGR_PICK,right-actionWidth-9,y+(row-30)/2,actionWidth,30,actions);
  }
  const int links=s->managing?start+row*2+8+gap:tabs+46;
  place(IDC_MGR_LINK_TITLE,divider,links,side-(actions?120:0),tabHeight,detail);
  place(IDC_MGR_CONFIG,right-96,links,96,tabHeight,actions);
  const int linkTop=links+tabHeight+(tight?6:8);
  const int infoEnd=bottom;
  const int infoTop=infoEnd-(tight?54:64);
  const bool info=detail && infoTop-gap-linkTop>=49;
  const int linkEnd=info?infoTop-gap:bottom;
  p.linkFrame=detail?rect(divider,linkTop,right,linkEnd):RECT{};
  place(IDC_MGR_LINKS,divider+4,linkTop+4,side-8,linkEnd-linkTop-8,detail);
  if(detail) {
    HWND list=GetDlgItem(dlg,IDC_MGR_LINKS);
    RECT bounds{};GetClientRect(list,&bounds);
    const int rows=(std::max)(1,(int)bounds.bottom/px(43));
    const int height=(std::clamp)((int)bounds.bottom/rows,px(39),px(52));
    if(SendMessageW(list,LB_GETITEMHEIGHT,0,0)!=height)SendMessageW(list,LB_SETITEMHEIGHT,0,height);
  }
  p.notice=info?rect(divider,infoTop,right,infoEnd):RECT{};
  place(IDC_MGR_INFO_TITLE,divider+43,infoTop+(tight?5:10),side-49,20,info);
  place(IDC_MGR_INFO,divider+43,infoTop+(tight?26:32),side-49,22,info);
  const int y=footer+(h-footer-field)/2;
  const bool slim=w<960;
  const int a=narrow?110:slim?124:151,b=narrow?118:slim?139:159,c=narrow?109:slim?115:128;
  Label(dlg,IDC_MGR_RESTORE,narrow?L"Restore...":L"Restore backup...");
  Label(dlg,IDC_MGR_BACKUP,narrow?L"Back up...":L"Back up selected...");
  place(IDC_MGR_RESTORE,left,y,a,field,tools);
  place(IDC_MGR_BACKUP,left+a+8,y,b,field,tools);
  place(IDC_MGR_MAINTENANCE,left+a+b+16,y,c,field,tools);
  const int save=slim?132:165,close=slim?78:102;
  const bool primary=!s->managing || detail;
  const int closeRight=right-(primary?save+10:0);
  place(IDC_MGR_FOLDER,closeRight-close-128,y,118,field,actions);
  place(IDCANCEL,closeRight-close,y,close,field);
  place(IDOK,right-save,y,save,field,primary);
  Columns(dlg);
  RedrawWindow(dlg,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
// Native cue text can be nearly invisible against a dark edit background.
static LRESULT CALLBACK Search(HWND edit,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
  if(msg==WM_NCDESTROY)RemoveWindowSubclass(edit,Search,id);
  const auto result=DefSubclassProc(edit,msg,wp,lp);
  if((msg==WM_PAINT || msg==WM_PRINTCLIENT) && g_bThemeIsDark && !GetWindowTextLengthW(edit)) {
    wchar_t cue[80]{};
    if(!SendMessageW(edit,EM_GETCUEBANNER,reinterpret_cast<WPARAM>(cue),std::size(cue)))return result;
    HDC dc=msg==WM_PAINT?GetDC(edit):reinterpret_cast<HDC>(wp);
    if(!dc)return result;
    const bool caret=msg==WM_PAINT && GetFocus()==edit && HideCaret(edit);
    RECT r{};GetClientRect(edit,&r);
    const auto saved=SaveDC(dc);
    FillRect(dc,&r,g_hbrThemeControl);
    r.left=ScaleByDpi(2,GetDpiForWindow(edit));
    view::Label(dc,r,cue,GetOwnerDrawFont(edit),BlendColor(g_themeColors.crControlText,g_themeColors.crControl,30));
    RestoreDC(dc,saved);
    if(caret)ShowCaret(edit);
    if(msg==WM_PAINT)ReleaseDC(edit,dc);
  }
  return result;
}
static void DrawFilter(const DRAWITEMSTRUCT &ds,bool selected) {
  const UINT dpi=GetDpiForWindow(ds.hwndItem);
  const auto px=[dpi](int x){return ScaleByDpi(x,dpi);};
  const auto &theme=g_themeColors;
  const bool hot=(ds.itemState&(ODS_HOTLIGHT|ODS_SELECTED)) || g_hHotButton==ds.hwndItem;
  const bool focus=(ds.itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS;
  const auto bg=selected?BlendColor(theme.crControl,theme.crAccent,g_bThemeIsDark?45:12):
                hot?theme.crControlHot:theme.crControl;
  NotesPaintBuffer buffer(ds.hDC,ds.rcItem);HDC dc=buffer.dc();
  FillRect(dc,&ds.rcItem,g_hbrThemeWindow);
  DrawRoundedRect(dc,ds.rcItem,bg,view::Border(selected || hot || focus),px(7));
  const auto ink=theme.crControlText;
  wchar_t text[80]{};
  const int length=GetWindowTextW(ds.hwndItem,text,static_cast<int>(std::size(text)));
  const HFONT font=GetOwnerDrawFont(ds.hwndItem);
  const auto old=SelectObject(dc,font);
  SIZE extent{};GetTextExtentPoint32W(dc,text,length,&extent);
  SelectObject(dc,old);
  RECT label=ds.rcItem;
  if(extent.cx+px(36)<=label.right-label.left) {
    static constexpr wchar_t symbols[]={0xE716,0xE7F4,0xE718,0xE7B8};
    const int x=(label.left+label.right-extent.cx-px(24))/2;
    client_links_ui::Glyph(dc,{x,label.top,x+px(16),label.bottom},
        selected?0xE73E:symbols[ds.CtlID-IDC_MGR_TAB_ALL],ink,px(14));
    label.left=x+px(24);
    view::Label(dc,label,text,font,ink);
  } else view::Label(dc,label,text,font,ink,DT_CENTER);
  if(focus) {
    RECT ring=ds.rcItem;InflateRect(&ring,-px(3),-px(3));DrawFocusRect(dc,&ring);
  }
}
static std::optional<INT_PTR> Paint(HWND dlg,BackupClientSelection *s,UINT msg,WPARAM wp,LPARAM lp) {
  if(msg==WM_MEASUREITEM && wp==IDC_MGR_LINKS && lp) {
    reinterpret_cast<MEASUREITEMSTRUCT*>(lp)->itemHeight=ScaleByDpi(46,GetDpiForWindow(dlg));
    return TRUE;
  }
  if(!s || !s->panel)return std::nullopt;
  auto &p=*s->panel;
  if(auto common=view::CommonMessage(dlg,msg,wp,lp))return common;
  if(msg==WM_ERASEBKGND && wp) {
    const auto dc=reinterpret_cast<HDC>(wp);
    const UINT dpi=GetDpiForWindow(dlg);
    const auto px=[dpi](int v){return ScaleByDpi(v,dpi);};
    view::DrawPage(dlg,dc,p.notice);
    FillRect(dc,&p.topLine,g_hbrThemeBorder);
    FillRect(dc,&p.bottomLine,g_hbrThemeBorder);
    if(!IsRectEmpty(&p.search))view::Frame(dlg,dc,IDC_BACKUP_QUERY,p.search);
    if(!IsRectEmpty(&p.table))view::Frame(dlg,dc,IDC_BACKUP_CLIENTS,p.table);
    if(!IsRectEmpty(&p.actions))DrawRoundedRect(dc,p.actions,g_themeColors.crControl,view::Border(false),px(7));
    const auto muted=BlendColor(g_themeColors.crControlText,g_themeColors.crControl,22);
    const auto q=p.search;
    if(!IsRectEmpty(&q))client_links_ui::Glyph(dc,{q.left+px(8),q.top,q.left+px(34),q.bottom},0xE721,muted,px(16));
    if(!IsRectEmpty(&p.linkFrame)) {
      view::Frame(dlg,dc,IDC_MGR_LINKS,p.linkFrame);
      const auto n=p.notice;
      if(!IsRectEmpty(&n))client_links_ui::Glyph(dc,{n.left+px(8),n.top,n.left+px(38),n.bottom},
          p.noticeIcon,client_links_ui::IconInk(client_links::Icon::Globe,false),px(17));
    }
    return TRUE;
  }
  if(msg==WM_CTLCOLORSTATIC && lp) {
    const auto id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    if(id==IDC_MGR_LEAD || id==IDC_BACKUP_HINT || id==IDC_MGR_PROFILES) {
      const auto dc=reinterpret_cast<HDC>(wp);
      SetBkColor(dc,g_themeColors.crWindow);
      SetTextColor(dc,BlendColor(g_themeColors.crWindowText,g_themeColors.crWindow,18));
      return reinterpret_cast<INT_PTR>(g_hbrThemeWindow);
    }
  }
  if(msg==WM_DRAWITEM && lp) {
    const auto &ds=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
    if(wp==IDC_MGR_LINKS && ds.CtlType==ODT_LISTBOX) {
      if(ds.itemID<p.links.size()) {
        const auto &item=p.links[ds.itemID];
        auto detail=LinkServiceName(item);
        if(detail.empty())detail=client_links::Authority(item.link.url);
        view::PaintRow(ds,item,p.fonts.strong,p.fonts.detail,detail.c_str());
      }
      return TRUE;
    }
    if(ds.CtlType==ODT_BUTTON) {
      if(wp>=IDC_MGR_TAB_ALL && wp<=IDC_MGR_TAB_ARCHIVE) {
        DrawFilter(ds,static_cast<int>(wp)-IDC_MGR_TAB_ALL==s->filter);
        return TRUE;
      }
      wchar_t symbol=0;
      switch(wp) {
        case IDC_MGR_SHARE:symbol=0xE72D;break;
        case IDC_MGR_IMPORT:symbol=0xE896;break;
        case IDC_MGR_PIN:symbol=p.pinned?0xE77A:0xE718;break;
        case IDC_MGR_OPEN:symbol=0xE768;break;
        case IDC_MGR_BACKUP:symbol=0xE74E;break;
        case IDC_MGR_MAINTENANCE:symbol=0xE70D;break;
        case IDC_MGR_FOLDER:symbol=0xE8B7;break;
        case IDC_MGR_RESTORE:symbol=0xE81C;break;
      }
      if(symbol || (ds.itemState&ODS_DISABLED)){view::DrawAction(ds,symbol);return TRUE;}
    }
  }
  return std::nullopt;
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
static void RefreshChoices(HWND dlg,BackupClientSelection &s) {
  auto &p=*s.panel;
  p.profileTitle=std::wstring(ShortName(s.browser))+L" profile";
  p.profileDetail=ShouldRestoreTabsForClient(s.focus,s.browser)?L"Restore tabs on":L"Restore tabs off";
  p.notesDetail=s.focus.empty()?L"Client notebook":s.focus+L" notebook";
  Label(dlg,IDC_MGR_PROFILE,p.profileTitle+L", "+p.profileDetail);
  Label(dlg,IDC_MGR_START_NOTES,L"Notes, "+p.notesDetail);
  for(int id:{IDC_MGR_PROFILE,IDC_MGR_START_NOTES})InvalidateRect(GetDlgItem(dlg,id),nullptr,TRUE);
}
static client_workspace::Selection Choices(HWND dlg,const Panel &p) {
  client_workspace::Selection next;
  next.profile=IsDlgButtonChecked(dlg,IDC_MGR_PROFILE)==BST_CHECKED;
  next.notes=IsDlgButtonChecked(dlg,IDC_MGR_START_NOTES)==BST_CHECKED;
  for(size_t i=0;i<p.links.size();++i)
    if(SendDlgItemMessageW(dlg,IDC_MGR_LINKS,LB_GETSEL,i,0)>0)next.rows.push_back(i);
  return next;
}
static void Changed(HWND dlg,BackupClientSelection &s) {
  if(!s.managing)return;
  auto &p=*s.panel;
  const auto draft=Choices(dlg,p);
  p.dirty=p.ready && (draft.profile!=p.initial.profile || draft.notes!=p.initial.notes ||
      draft.rows!=p.initial.rows || s.browser!=p.beforeBrowser);
  const bool valid=p.ready && (draft.profile || draft.notes || !draft.rows.empty());
  EnableWindow(GetDlgItem(dlg,IDOK),valid && (p.dirty || p.review));
  EnableWindow(GetDlgItem(dlg,IDC_MGR_OPEN),valid);
  Label(dlg,IDC_MGR_OPEN,p.dirty || p.review?L"Save + open":L"Open now");
  if(p.ready) {
    p.noticeIcon=p.review || !valid?0xE7BA:0xE8A7;
    Label(dlg,IDC_MGR_INFO_TITLE,!valid?L"Choose at least one action":
        p.review?L"Review your startup choices":L"Links open in your regular browser");
    Label(dlg,IDC_MGR_INFO,!valid?L"Check the profile, Notes or a link.":
        p.review?L"Some settings changed. Check and save.":
        L"Only checked links open with this client.");
    InvalidateRect(dlg,&p.notice,TRUE);
  }
}
static bool Save(HWND dlg,BackupClientSelection &s) {
  auto &p=*s.panel;
  if(!p.ready)return false;
  auto next=Choices(dlg,p);
  client_workspace::Settings settings;
  if(!client_workspace::Bind(next,p.links,settings)) {
    Warn(dlg,L"Check a browser profile, Notes or a saved link.");return false;
  }
  client_links_ui::Books fresh;
  std::wstring why;
  std::string pref;
  const auto path=p.books.local.path.parent_path()/client_setup::preference;
  client_deletion_safety::BoundTree guard;
  if(!guard.CaptureNamespace(path.parent_path(),why) || !fresh.LoadBoth(s.focus,why) ||
     !fresh.Unchanged(p.books) || !client_links::ReadBytes(path,1,pref,true,why) || pref!=p.preference ||
     !guard.Verify(why)) {
    Warn(dlg,L"This client or its links changed. Reopen Manage clients and review the choices.");return false;
  }
  if(!client_workspace::Save(p.books.local,p.record,settings,why)) {Warn(dlg,why);return false;}
  p.record.settings=std::move(settings);
  client_workspace::Encode(p.record.settings,p.record.original);
  p.record.needsRepair=false;
  p.initial=std::move(next);p.review=false;
  if(s.browser!=p.beforeBrowser) {
    const std::string value(1,static_cast<char>('0'+static_cast<int>(s.browser)));
    if(!guard.Verify(why) || !client_links::Publish(path,value,1,&p.preference,why,client_links::clientAnchors)){
      Warn(dlg,L"The opening choices were saved. The browser could not be changed. "+why);
      Changed(dlg,s);return false;
    }
    p.preference=value;p.beforeBrowser=s.browser;
  }
  if(client_links::Equal(s.focus,g_browserChoiceClient))g_browserOverridden=false;
  RefreshClientLinks();UpdateRestoreTabsToggleState();
  Changed(dlg,s);
  return true;
}
static bool BeforeLeaving(HWND dlg,BackupClientSelection &s) {
  auto &p=*s.panel;
  if(!s.managing || !p.dirty)return true;
  if(p.prompt)return false;
  p.prompt=true;
  struct Reset {bool &flag;~Reset(){flag=false;}} reset{p.prompt};
  const auto answer=MessageBoxW(dlg,(L"Save changes to what opens for "+s.focus+L"?").c_str(),
      L"Manage clients",MB_YESNOCANCEL|MB_ICONQUESTION);
  if(answer==IDYES)return Save(dlg,s);
  if(answer!=IDNO)return false;
  p.dirty=false;
  return true;
}
static void Select(HWND dlg,BackupClientSelection &s,int row,bool reload=false) {
  auto &p=*s.panel;
  const bool selected=row>=0 && static_cast<size_t>(row)<s.shown.size();
  p.row=selected?row:-1;
  const auto *record=selected?&s.clients.at(s.shown[row]):nullptr;
  if(!reload && p.dirty && selected && client_links::Equal(record->name,s.focus))return;
  p.dirty=p.ready=p.review=false;
  p.record={};p.initial={};p.preference.clear();
  s.focus=record?record->name:std::wstring();
  fs::path root;
  const bool real=record && TryGetSafeClientProfilePath(s.focus,root) && IsSafeExistingDirectory(root);
  p.identity={};
  const bool available=real && !record->archived && client_links::DirectoryIdentity(root,p.identity);
  const bool openable=available && s.managing;
  Label(dlg,IDC_MGR_NAME,selected?s.focus:L"Client details");
  p.pinned=selected && IsClientPinned(s.focus);
  Label(dlg,IDC_MGR_PIN,p.pinned?L"Unpin":L"Pin");
  for(int id:{IDC_MGR_CONFIG,IDC_MGR_NOTES,IDC_MGR_FOLDER,IDC_MGR_PIN,IDC_MGR_MORE})
    EnableWindow(GetDlgItem(dlg,id),openable);
  EnableWindow(GetDlgItem(dlg,IDC_MGR_SWITCH),selected || p.details);
  const UINT dpi=GetDpiForWindow(dlg);
  const HICON icon=real?GetClientIconForUi(s.focus,ScaleByDpi(36,dpi)):nullptr;
  HICON next=CopyIcon(icon?icon:LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES)));
  SendDlgItemMessageW(dlg,IDC_MGR_LOGO,STM_SETICON,reinterpret_cast<WPARAM>(next),0);
  if(p.logo)DestroyIcon(p.logo);
  p.logo=next;
  std::wstring profiles;
  if(real) {
    s.browser=static_cast<BrowserKind>(client_setup::Browser(root,static_cast<unsigned>(g_selectedBrowser)));
    if(!s.managing)for(auto b:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}) {
      fs::path slot,profile;
      if(GetNestedBrowserSlotPaths(root,b,slot,profile) && IsSafeExistingDirectory(slot)) {
        if(!profiles.empty())profiles+=L"   \u00B7   ";
        profiles+=ShortName(b);
      }
    }
    if(!s.managing && !IsV2ClientContainer(root)){
      if(!profiles.empty())profiles+=L"   \u00B7   ";
      profiles+=L"Legacy profile";
    }
  }

  Label(dlg,IDC_MGR_PROFILES,profiles.empty()?(real?L"Created on first open":L"\u2014"):profiles);
  HWND links=GetDlgItem(dlg,IDC_MGR_LINKS);
  SendMessageW(links,LB_RESETCONTENT,0,0);p.links.clear();p.books={};
  std::wstring why;
  if(available && p.books.LoadBoth(s.focus,why)) {
    p.links=p.books.Menu();
    if(s.managing && client_workspace::Load(p.books.local,p.record,why) &&
       client_links::ReadBytes(root/client_setup::preference,1,p.preference,true,why)) {
      p.initial=client_workspace::Resolve(p.record,p.links);
      p.review=p.initial.needsReview && !p.record.original.empty();
      p.ready=true;
    }
  } else if(real && !available)why=L"Archived client";
  if(!real)s.browser=g_selectedBrowser;
  p.beforeBrowser=s.browser;
  for(int id:{IDC_MGR_PICK,IDC_MGR_PROFILE,IDC_MGR_START_NOTES})EnableWindow(GetDlgItem(dlg,id),p.ready);
  CheckDlgButton(dlg,IDC_MGR_PROFILE,p.initial.profile?BST_CHECKED:BST_UNCHECKED);
  CheckDlgButton(dlg,IDC_MGR_START_NOTES,p.initial.notes?BST_CHECKED:BST_UNCHECKED);
  RefreshChoices(dlg,s);
  for(const auto &l:p.links) {
    auto detail=LinkServiceName(l);
    if(detail.empty())detail=client_links::Authority(l.link.url);
    const std::wstring caption=l.link.label+L" - "+detail+(l.shared?L" - All clients":L" - This client only");
    if(SendMessageW(links,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(caption.c_str()))<0)
      throw std::runtime_error("Cannot show a saved link");
  }
  const bool empty=p.links.empty();
  if(empty) {
    SetWindowTextW(links,!selected?L"No client selected":!available || !why.empty()?L"Links unavailable":L"No saved links");
  }

  for(auto i:p.initial.rows)SendMessageW(links,LB_SETSEL,TRUE,i);
  SendMessageW(links,LB_SETTOPINDEX,0,0);
  EnableWindow(links,p.ready && !empty);
  InvalidateRect(links,nullptr,TRUE);
  Label(dlg,IDC_MGR_CONFIG,available && empty && why.empty()?L"+ Add link":L"Edit links...");
  const auto notice=[&](wchar_t symbol,const wchar_t *title,const std::wstring &description) {
    p.noticeIcon=symbol;
    Label(dlg,IDC_MGR_INFO_TITLE,title);
    Label(dlg,IDC_MGR_INFO,description);
    InvalidateRect(dlg,&p.notice,TRUE);
  };
  if(!selected)notice(0xE946,L"Client selection",s.clients.empty()?
      L"Create or import a client to start.":L"Checks are kept while you filter.");
  else if(record->archived)notice(0xE7B8,L"Archived client",L"You can still back up this client.");
  else if(!real || !why.empty())notice(0xE946,L"Settings unavailable",why.empty()?L"Check this client's folder.":why);
  else if(!s.managing)notice(0xE74E,L"Backup contents",L"Profiles, Notes and saved links.");

  Changed(dlg,s);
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
  SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))));
  if(!SetWindowSubclass(GetDlgItem(dlg,IDC_BACKUP_QUERY),Search,3,0))
    throw std::runtime_error("Cannot initialize client search");
  for(int id:{IDC_BACKUP_QUERY,IDC_BACKUP_CLIENTS,IDC_MGR_LINKS})
    if(!SetWindowSubclass(GetDlgItem(dlg,id),view::Field,2,0))
      throw std::runtime_error("Cannot initialize client list controls");
  transfer_ui::Column(list,2,L"Last used",102);transfer_ui::Column(list,3,L"Storage",85);
  if(!s.managing)s.focus=GetClientInputText();
  s.browser=g_selectedBrowser;
  if(s.managing)SetWindowTextW(dlg,L"ctSpaces  -  Manage clients");
  Label(dlg,IDC_MGR_TITLE,s.managing?L"Manage clients":L"Back up clients");
  Label(dlg,IDCANCEL,s.managing?L"Close":L"Cancel");
  Label(dlg,IDOK,s.managing?L"Save changes":L"Choose location...");
  Label(dlg,IDC_MGR_PROFILE_TITLE,s.managing?L"When I open this client":L"Browser profiles");
  Label(dlg,IDC_MGR_LEAD,s.managing?L"Select a row to set what opens. Check clients to share or back up.":
      L"Check the clients to include in this backup.");
  MONITORINFO monitor{sizeof(monitor)};RECT area{};GetWindowRect(dlg,&area);
  if(GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&monitor)){
    auto work=monitor.rcWork;
    const auto dpi=GetDpiForWindow(dlg);
    const int width=(std::min)(s.managing?ScaleByDpi(1136,dpi):int(area.right-area.left),int(work.right-work.left-12));
    const int height=(std::min)(s.managing?ScaleByDpi(719,dpi):int(area.bottom-area.top),int(work.bottom-work.top-12));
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
  if(id<1 || id>4 || !s.panel->ready)return;
  s.browser=static_cast<BrowserKind>(id-1);
  RefreshChoices(dlg,s);Changed(dlg,s);
}
// These menus live for a single tracking operation. None of their handles or
// item data belongs to the launcher's longer-lived Settings menu.
struct ActionMenu {
  HMENU root=CreatePopupMenu();
  std::vector<std::unique_ptr<MenuItemData>> entries;
  ~ActionMenu(){if(root)DestroyMenu(root);}
  void Add(HMENU menu,UINT id,const wchar_t *label,bool enabled=true,wchar_t icon=0,
           HMENU child=nullptr,bool checked=false) {
    auto entry=std::make_unique<MenuItemData>();
    entry->text=label;entry->symbol=icon;entry->isSubmenu=child!=nullptr;
    MENUITEMINFOW item{sizeof(item)};
    item.fMask=MIIM_ID|MIIM_FTYPE|MIIM_DATA|MIIM_STATE|MIIM_STRING;
    if(child){item.fMask|=MIIM_SUBMENU;item.hSubMenu=child;}
    item.fType=MFT_OWNERDRAW;item.wID=id;item.dwTypeData=entry->text.data();
    item.dwItemData=reinterpret_cast<ULONG_PTR>(entry.get());
    item.fState=(enabled?MFS_ENABLED:MFS_DISABLED)|(checked?MFS_CHECKED:MFS_UNCHECKED);
    entries.push_back(std::move(entry));
    if(!InsertMenuItemW(menu,UINT(-1),TRUE,&item)) {
      if(child)DestroyMenu(child);
      throw std::runtime_error("Could not create a client command");
    }
  }
  void Separator() {
    auto entry=std::make_unique<MenuItemData>();
    entry->separator=true;
    MENUITEMINFOW item{sizeof(item)};
    item.fMask=MIIM_FTYPE|MIIM_DATA;
    item.fType=MFT_OWNERDRAW|MFT_SEPARATOR;
    item.dwItemData=reinterpret_cast<ULONG_PTR>(entry.get());
    entries.push_back(std::move(entry));
    if(!InsertMenuItemW(root,UINT(-1),TRUE,&item))
      throw std::runtime_error("Could not add a client menu separator");
  }
  HMENU Submenu(const wchar_t *title,bool enabled,wchar_t glyph,UINT id=0) {
    const auto sub=CreatePopupMenu();
    if(!sub)throw std::runtime_error("Could not create submenu");
    Add(root,id,title,enabled,glyph,sub);
    return sub;
  }
  void Build(bool maintenance,const std::wstring &name,const fs::path &folder) {
    if(!root)throw std::runtime_error("Could not create client menu");
    if(maintenance) {
      Add(root,IDM_CTX_ARCHIVED_CLIENTS,L"Restore archived client...",!g_archivedClients.empty(),0xE81C);
      Add(root,IDM_CTX_CLEANUP_INACTIVE,L"Clean up inactive clients...",true,0xE74D);
      Add(root,IDM_CTX_DELETE_MULTIPLE,L"Delete multiple clients...",true,0xE74D);
    } else {
      const bool closed=!IsClientActiveAnyBrowser(name);
      Add(root,IDM_CTX_RENAME_PROFILE,L"Rename client...",closed,0xE70F);
      const auto icons=Submenu(L"Profile icon",true,0xEB9F);
      Add(icons,IDM_CTX_SET_PROFILE_ICON,L"Choose icon...");
      Add(icons,IDM_CTX_FETCH_ICON,L"Auto-fetch icon...");
      Add(icons,IDM_CTX_REMOVE_ICON,L"Remove custom icon",IsSafeExistingRegularFile(folder/L"client.ico"));
      Add(root,IDM_CTX_CREATE_SHORTCUT,L"Create desktop shortcut",true,0xE8A7);
      client_tab_layout::Override choice{};
      const bool available=client_tab_layout::Read(folder,choice);
      const auto tabs=Submenu(L"Tab layout for this client",available,0xE8A1,IDM_TAB_LAYOUT_CLIENT);
      Add(tabs,IDM_TAB_LAYOUT_CLIENT_FOLLOW,L"Follow global setting",available,0,nullptr,
          choice==client_tab_layout::Override::FollowGlobal);
      Add(tabs,IDM_TAB_LAYOUT_CLIENT_VERTICAL,L"Vertical tabs",available,0,nullptr,
          choice==client_tab_layout::Override::Vertical);
      Add(tabs,IDM_TAB_LAYOUT_CLIENT_HORIZONTAL,L"Horizontal tabs",available,0,nullptr,
          choice==client_tab_layout::Override::Horizontal);
      Add(root,IDM_CTX_QUICK_NOTE,L"Quick note...",true,0xE70B);
      Separator();
      Add(root,IDM_CTX_VACUUM_PROFILE,L"Clear cache...",closed,0xE894);
      Add(root,IDM_CTX_ARCHIVE_PROFILE,L"Archive client...",closed,0xE7B8);
      Separator();
      Add(root,IDM_CTX_RESET_PROFILE,L"Reset profile (unavailable)",false,0xE777);
      Add(root,IDM_CTX_DELETE_PROFILE,L"Delete profile...",closed,0xE74D);
    }
    MENUINFO info{sizeof(info)};info.fMask=MIM_BACKGROUND|MIM_APPLYTOSUBMENUS;
    info.hbrBack=g_hbrThemeMenu?g_hbrThemeMenu:GetSysColorBrush(COLOR_MENU);
    SetMenuInfo(root,&info);
  }
};
static bool SameFolder(const BackupClientSelection &s) {
  fs::path path;
  BY_HANDLE_FILE_INFORMATION id{};
  return !s.focus.empty() && !IsClientArchived(s.focus) && TryGetSafeClientProfilePath(s.focus,path) &&
      client_links::DirectoryIdentity(path,id) && client_links::Same(id,s.panel->identity);
}
static void Actions(HWND dlg,BackupClientSelection &s,bool maintenance) {
  const auto name=s.focus;
  fs::path folder;
  std::wstring why;
  client_deletion_safety::BoundTree guard;
  if(!maintenance && (!SameFolder(s) || !TryGetSafeClientProfilePath(name,folder) ||
      !guard.CaptureNamespace(folder,why))) {
    Warn(dlg,L"The selected client changed. Reopen Manage clients.");return;
  }
  ActionMenu menu;
  menu.Build(maintenance,name,folder);
  RECT r{};GetWindowRect(GetDlgItem(dlg,maintenance?IDC_MGR_MAINTENANCE:IDC_MGR_MORE),&r);
  const auto command=TrackPopupMenuEx(menu.root,TPM_RETURNCMD|TPM_NONOTIFY|
      (maintenance?TPM_LEFTALIGN:TPM_RIGHTALIGN),maintenance?r.left:r.right,r.bottom,dlg,nullptr);
  if(!command || !transfer_ui::CanTransfer())return;
  if(maintenance) {
    if(command==IDM_CTX_ARCHIVED_CLIENTS || command==IDM_CTX_CLEANUP_INACTIVE ||
        command==IDM_CTX_DELETE_MULTIPLE)EndDialog(dlg,command);
    return;
  }
  if(!ConfigCommandUsesSelectedClient(command) || !client_links::Equal(s.focus,name) ||
      !guard.Verify(why) || !SameFolder(s)) {
    Warn(dlg,L"The selected client changed. Reopen Manage clients.");return;
  }
  if(command==IDM_CTX_RESET_PROFILE)return;
  if((command==IDM_CTX_RENAME_PROFILE || command==IDM_CTX_ARCHIVE_PROFILE ||
      command==IDM_CTX_VACUUM_PROFILE || command==IDM_CTX_DELETE_PROFILE) &&
      IsClientActiveAnyBrowser(name)) {
    Warn(dlg,L"Close this client's browser windows first.");return;
  }
  if(IsClientTabLayoutCommand(command)) {
    const auto choice=command==IDM_TAB_LAYOUT_CLIENT_VERTICAL?client_tab_layout::Override::Vertical:
        command==IDM_TAB_LAYOUT_CLIENT_HORIZONTAL?client_tab_layout::Override::Horizontal:
        client_tab_layout::Override::FollowGlobal;
    SetClientTabLayoutPreference(name,choice);
    return;
  }
  EndDialog(dlg,command);
}
static bool Handle(HWND dlg,BackupClientSelection &s,UINT msg,WPARAM wp,LPARAM lp) {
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
    const auto &paint=*reinterpret_cast<const NMHDR *>(lp);
    if(paint.code==NM_CUSTOMDRAW && (paint.idFrom==IDC_MGR_PROFILE || paint.idFrom==IDC_MGR_START_NOTES)) {
      auto &draw=*reinterpret_cast<NMCUSTOMDRAW*>(lp);
      if(draw.dwDrawStage==CDDS_PREPAINT) {
        const bool profile=paint.idFrom==IDC_MGR_PROFILE;
        view::ChoiceRow(draw,p.fonts.strong,p.fonts.detail,profile?0xE7F4:0xE70B,
            client_links_ui::IconInk(client_links::Icon::Ticket,!profile),
            profile?p.profileTitle:L"Notes",profile?p.profileDetail:p.notesDetail);
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
        return true;
      }
    }
    if(paint.idFrom==IDC_BACKUP_CLIENTS && paint.code==NM_CUSTOMDRAW) {
      const auto &draw=reinterpret_cast<const NMLVCUSTOMDRAW *>(lp)->nmcd;
      if(draw.dwDrawStage==CDDS_PREPAINT) {
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,CDRF_NOTIFYITEMDRAW|CDRF_NOTIFYPOSTPAINT);
        return true;
      }
      if(draw.dwDrawStage==CDDS_POSTPAINT) {
        // The native report leaves column rules in unused space below the rows.
        HWND list=draw.hdr.hwndFrom;
        RECT area{},edge{};GetClientRect(list,&area);
        const int count=ListView_GetItemCount(list);
        if(count && ListView_GetItemRect(list,count-1,&edge,LVIR_BOUNDS))
          area.top=edge.bottom;
        else if(GetWindowRect(ListView_GetHeader(list),&edge)) {
          MapWindowPoints(nullptr,list,reinterpret_cast<POINT *>(&edge),2);
          area.top=edge.bottom;
        }
        if(area.top<area.bottom)FillRect(draw.hdc,&area,g_hbrThemeControl);
        if(!count) {
          const int mid=(area.top+area.bottom)/2;
          const int line=ScaleByDpi(22,GetDpiForWindow(list));
          const bool room=area.bottom-area.top>=line*3;
          RECT title=area;
          if(room){title.top=mid-line;title.bottom=mid;}
          view::Label(draw.hdc,title,s.clients.empty()?L"No clients yet":L"No matching clients",
                      p.fonts.heading,g_themeColors.crControlText,DT_CENTER);
          if(room) {
            title.top=mid;title.bottom=mid+line;
            view::Label(draw.hdc,title,s.clients.empty()?L"Create or import a client to start.":L"Try a different name or filter.",
                GetOwnerDrawFont(list),BlendColor(g_themeColors.crControlText,g_themeColors.crControl,23),DT_CENTER);
          }
        }
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,CDRF_DODEFAULT);
        return true;
      }
    }
    if(transfer_ui::PaintList(dlg,lp))return true;
    auto &n=*reinterpret_cast<NMLISTVIEW*>(lp);
    if(n.hdr.idFrom!=IDC_BACKUP_CLIENTS)return false;
    if(n.hdr.code==LVN_ITEMCHANGING && (n.uChanged&LVIF_STATE) &&
       (n.uNewState&LVIS_SELECTED) && !(n.uOldState&LVIS_SELECTED) && n.iItem!=p.row &&
       !BeforeLeaving(dlg,s)) {
      SetWindowLongPtrW(dlg,DWLP_MSGRESULT,TRUE);return true;
    }
    if(n.hdr.code==LVN_ITEMCHANGED && (n.uChanged&LVIF_STATE) &&
       ((n.uOldState^n.uNewState)&LVIS_SELECTED) && (n.uNewState&LVIS_SELECTED))Select(dlg,s,n.iItem);
    if(n.hdr.code==NM_DBLCLK && s.managing && n.iItem==p.row && n.iItem>=0 && p.ready) {
      if((!p.dirty && !p.review) || Save(dlg,s))EndDialog(dlg,IDC_MGR_OPEN);
      return true;
    }
    return false;
  }
  if(msg==WM_CLOSE && !BeforeLeaving(dlg,s))return true;
  if(msg!=WM_COMMAND)return false;
  const int id=LOWORD(wp);
  if(p.prompt)return true;
  if(id==IDC_BACKUP_QUERY && HIWORD(wp)==EN_CHANGE) {
    wchar_t text[241]{};GetDlgItemTextW(dlg,id,text,static_cast<int>(std::size(text)));
    if(p.dirty && *text && FindStringOrdinal(FIND_FROMSTART,s.focus.c_str(),-1,text,-1,TRUE)<0 &&
       !BeforeLeaving(dlg,s)) {
      s.filling=true;Label(dlg,id,p.query);s.filling=false;
      SendDlgItemMessageW(dlg,id,EM_SETSEL,p.query.size(),p.query.size());return true;
    }
    p.query=text;return false;
  }
  if(id>=IDC_MGR_TAB_ALL && id<=IDC_MGR_TAB_ARCHIVE) {
    if(BeforeLeaving(dlg,s)){s.filter=id-IDC_MGR_TAB_ALL;FillBackupSelection(dlg,s);}
    return true;
  }
  if(!s.managing)return false;
  if(id==IDCANCEL) {
    if(BeforeLeaving(dlg,s))EndDialog(dlg,IDCANCEL);
    return true;
  }
  if(id==IDC_MGR_SWITCH) {
    if(!p.details && s.focus.empty())return true;
    if(!BeforeLeaving(dlg,s))return true;
    p.details=!p.details;
    Select(dlg,s,p.row,true);
    Layout(dlg);
    SetFocus(GetDlgItem(dlg,p.details?IDC_MGR_SWITCH:IDC_BACKUP_CLIENTS));
    return true;
  }
  if(id==IDC_MGR_PROFILE || id==IDC_MGR_START_NOTES || (id==IDC_MGR_LINKS && HIWORD(wp)==LBN_SELCHANGE)) {
    Changed(dlg,s);return true;
  }
  if(id==IDC_MGR_SHARE || id==IDC_MGR_BACKUP) {
    if(s.failed || BackupSelectedNames(s).empty() || !BeforeLeaving(dlg,s))return true;
    s.accepted=id==IDC_MGR_BACKUP;EndDialog(dlg,id);return true;
  }
  if(id==IDC_MGR_NEW || id==IDC_MGR_RESTORE || id==IDC_MGR_IMPORT) {
    if(BeforeLeaving(dlg,s))EndDialog(dlg,id);
    return true;
  }
  if(id==IDC_MGR_MORE || id==IDC_MGR_MAINTENANCE) {
    const bool dirty=p.dirty;
    if(BeforeLeaving(dlg,s)) {
      if(dirty)Select(dlg,s,p.row,true);
      Actions(dlg,s,id==IDC_MGR_MAINTENANCE);
    }
    return true;
  }
  if(s.focus.empty() || IsClientArchived(s.focus))return id==IDOK;
  if(id==IDC_MGR_PIN) {
    if(!BeforeLeaving(dlg,s))return true;
    if(SameFolder(s) && SelectPinnedClient(s.focus))ToggleSelectedClientPin();
    FillBackupSelection(dlg,s);return true;
  }
  if(id==IDC_MGR_PICK){ChooseBrowser(dlg,s);return true;}
  if(id==IDC_MGR_OPEN) {
    if(p.ready && SameFolder(s) && ((!p.dirty && !p.review) || Save(dlg,s)))EndDialog(dlg,id);
    return true;
  }
  if(id==IDC_MGR_NOTES || id==IDC_MGR_FOLDER) {
    if(BeforeLeaving(dlg,s) && SameFolder(s))EndDialog(dlg,id);
    return true;
  }
  if(id==IDC_MGR_CONFIG) {
    if(BeforeLeaving(dlg,s) && SameFolder(s)) {
      client_links_ui::Configure(dlg,s.focus);Select(dlg,s,p.row,true);
    }
    return true;
  }
  if((id==IDC_MGR_LINKS && HIWORD(wp)==LBN_DBLCLK) ||
      (id==IDOK && GetFocus()==GetDlgItem(dlg,IDC_MGR_LINKS) && !p.dirty && !p.review)) {
    auto row=SendDlgItemMessageW(dlg,IDC_MGR_LINKS,LB_GETCARETINDEX,0,0);
    if(row<0 || static_cast<size_t>(row)>=p.links.size())return true;
    if(id==IDC_MGR_LINKS) {
      // A double click opens just this link. Undo the first click's toggle.
      const auto checked=SendDlgItemMessageW(dlg,id,LB_GETSEL,row,0);
      SendDlgItemMessageW(dlg,id,LB_SETSEL,checked==0,row);Changed(dlg,s);
    }
    client_links_ui::Books fresh;std::wstring why;
    if(!fresh.LoadBoth(s.focus,why) || !p.books.Unchanged(fresh)) {
      Warn(dlg,L"These links changed. Review them in Manage clients before opening.");return true;
    }
    client_links_ui::Open(dlg,p.links[row].link.url);return true;
  }
  if(id==IDOK) {
    if(IsWindowEnabled(GetDlgItem(dlg,IDOK)) && (p.dirty || p.review) && Save(dlg,s)) {
      Label(dlg,IDC_MGR_INFO,L"Saved. Checked links open with this client.");
      SetFocus(GetDlgItem(dlg,IDC_MGR_OPEN));
    }
    return true;
  }
  return false;
}
} // namespace manager_ui

static void ManageClients() {
  if(!transfer_ui::CanTransfer())return;
  // The guide can open this dialog without passing through the gear button.
  // Hide results before moving focus so an implicit CBN_SELENDOK cannot
  // overwrite a typed name or reject the selection during this modal dialog.
  if(g_hComboClient && SendMessageW(g_hComboClient,CB_GETDROPPEDSTATE,0,0)) {
    g_bClientListNavigated=false;
    CloseClientList();
  }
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
    // Keep the prechecked client and highlighted row from the same validated
    // snapshot. Returning from Share also keeps the last row the user chose.
    s.focus=client_links_ui::Current();
    for(auto &c:s.clients)c.checked=client_links::Equal(c.name,s.focus);
    INT_PTR action=0;
    for(;;) {
      action=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_BACKUP_CLIENTS),g_hGui,
          BackupClientsDlgProc,reinterpret_cast<LPARAM>(&s));
      if(action!=IDC_MGR_SHARE && action!=IDC_MGR_IMPORT)break;
      if(!transfer_ui::CanTransfer() || s.failed)return;
      s.panel.reset();
      bool back=false;
      if(action==IDC_MGR_SHARE)ShareSetup(BackupSelectedNames(s),&back);
      else ImportSetup(&back);
      if(!back || !transfer_ui::CanTransfer())return;
    }
    if(!transfer_ui::CanTransfer() || s.failed)return;
    if(action>0 && (action==IDC_MGR_OPEN || action==IDC_MGR_FOLDER || action==IDC_MGR_NOTES ||
        ConfigCommandUsesSelectedClient(static_cast<UINT>(action))) && (!s.panel || !manager_ui::SameFolder(s))) {
      transfer_ui::Warn(g_hGui,L"This client changed. Reopen Manage clients.");return;
    }
    s.panel.reset();
    RefreshClientLinks();UpdateRestoreTabsToggleState();
    switch(action) {
      case -1:transfer_ui::Warn(g_hGui,L"Manage clients could not be opened.");break;
      case IDC_MGR_NEW:
        SelectSessionTab(0,false);SetClientInputText(L"");FilterClientList(L"",false);
        UpdateIconPreviewForSelection(false);UpdatePinButtonState();FocusClientEdit();break;
      case IDC_MGR_RESTORE:GuiProfRestoreAll();break;
      case IDC_MGR_BACKUP: {
        const auto selected=BackupSelectedNames(s);
        if(s.accepted && !selected.empty())ExportChosenClients(&selected);
        break;
      }
      case IDC_MGR_OPEN:
        if(SelectPinnedClient(s.focus)) {
          g_browserOverridden=false;
          RefreshClientLinks();
          if(!OpenConfiguredClient(s.focus,s.browser))OpenPinnedClient(s.focus,s.browser);
        }
        break;
      case IDM_CTX_CREATE_SHORTCUT:
        CreateClientDesktopShortcut(s.focus,s.browser);
        break;
      case IDC_MGR_FOLDER:
        if(SelectPinnedClient(s.focus))OpenSelectedClientFolder();
        break;
      case IDC_MGR_NOTES:
        if(SelectPinnedClient(s.focus))ShowClientNotes(s.focus);
        break;
      case IDM_CTX_CLEANUP_INACTIVE:case IDM_CTX_DELETE_MULTIPLE:case IDM_CTX_ARCHIVED_CLIENTS:
        SendMessageW(g_hGui,WM_COMMAND,action,0);break;
      default:
        if(action>0 && ConfigCommandUsesSelectedClient(static_cast<UINT>(action)) &&
           SelectPinnedClient(s.focus) && client_links::Equal(client_links_ui::Current(),s.focus))
          SendMessageW(g_hGui,WM_COMMAND,action,0);
        break;
    }
  } catch(...) {transfer_ui::Warn(g_hGui,L"ctSpaces could not complete the selected client action.");}
}
