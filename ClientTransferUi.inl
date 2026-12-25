// Native dialogs shared by the two distinct file types. Loading a preview
// never opens an address, launches a profile, or changes a client.
namespace transfer_ui {
using client_setup::Package;
using client_setup::Client;
enum class Mode { Backup, Import, Share };
enum class Action { Add, Skip, Replace, Copy };
static void Warn(HWND dlg,const std::wstring &why) {
  MessageBoxW(dlg,why.empty()?L"ctSpaces could not complete the operation safely.":why.c_str(),
              L"ctSpaces",MB_OK|MB_ICONWARNING);
}
static void Label(HWND dlg,int id,const std::wstring &text) {
  SetDlgItemTextW(dlg,id,text.c_str());
}
static void Show(HWND dlg,int id,bool visible) {
  ShowWindow(GetDlgItem(dlg,id),visible?SW_SHOWNA:SW_HIDE);
}
static void Column(HWND list,int index,const wchar_t *name,int width) {
  LVCOLUMNW column{};column.mask=LVCF_TEXT|LVCF_WIDTH;
  column.cx=ScaleByDpi(width,GetDpiForWindow(list));
  column.pszText=const_cast<wchar_t*>(name);
  if(ListView_InsertColumn(list,index,&column)<0)throw std::runtime_error("Cannot show column");
}
static void Cell(HWND list,int row,int column,const std::wstring &s) {
  LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=row;item.iSubItem=column;
  item.pszText=const_cast<wchar_t*>(s.c_str());
  if(!ListView_SetItem(list,&item))throw std::runtime_error("Cannot show item");
}
static int Row(HWND list,int index,const std::wstring &text,int image=-1) {
  LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=index;item.pszText=const_cast<wchar_t*>(text.c_str());
  if(image>=0){item.mask|=LVIF_IMAGE;item.iImage=image;}
  const int row=ListView_InsertItem(list,&item);
  if(row<0)throw std::runtime_error("Cannot insert item");
  return row;
}
static void PaintSolid(HDC dc,RECT rect,COLORREF color) {
  HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&rect,brush);DeleteObject(brush);
}
static LRESULT CALLBACK HeaderProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
  if(msg==WM_NCDESTROY)RemoveWindowSubclass(hwnd,HeaderProc,id);
  if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT)return DefSubclassProc(hwnd,msg,wp,lp);
  PAINTSTRUCT paint{};
  HDC dc=msg==WM_PAINT?BeginPaint(hwnd,&paint):reinterpret_cast<HDC>(wp);
  if(dc) {
    const int saved=SaveDC(dc);
    RECT rc{};GetClientRect(hwnd,&rc);
    PaintSolid(dc,rc,BlendColor(g_themeColors.crControl,g_themeColors.crControlText,8));
    rc.top=rc.bottom-1;PaintSolid(dc,rc,g_themeColors.crControlBorder);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,g_themeColors.crControlText);
    SelectObject(dc,GetOwnerDrawFont(hwnd,true));
    const int pad=ScaleByDpi(9,GetDpiForWindow(hwnd));
    for(int i=0;i<Header_GetItemCount(hwnd);++i) {
      RECT cell{};wchar_t name[96]{};HDITEMW item{};
      item.mask=HDI_TEXT;item.pszText=name;item.cchTextMax=static_cast<int>(std::size(name));
      if(Header_GetItemRect(hwnd,i,&cell) && Header_GetItem(hwnd,i,&item) && cell.right>cell.left+pad) {
        cell.left+=pad;
        DrawTextW(dc,name,-1,&cell,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
      }
    }
    RestoreDC(dc,saved);
  }
  if(msg==WM_PAINT)EndPaint(hwnd,&paint);
  return 0;
}
static std::optional<INT_PTR> PaintList(HWND dlg,LPARAM lp) {
  const auto *info=reinterpret_cast<NMHDR*>(lp);
  if(!info || (info->idFrom!=IDC_BACKUP_CLIENTS && info->idFrom!=IDC_MOVE_LIST) || info->code!=NM_CUSTOMDRAW)
    return std::nullopt;
  const auto &n=reinterpret_cast<NMLVCUSTOMDRAW*>(lp)->nmcd;
  const auto result=[dlg](LRESULT code){SetWindowLongPtrW(dlg,DWLP_MSGRESULT,code);return TRUE;};
  if(n.dwDrawStage==CDDS_PREPAINT)return result(CDRF_NOTIFYITEMDRAW);
  if(n.dwDrawStage!=CDDS_ITEMPREPAINT)return std::nullopt;
  const HWND list=n.hdr.hwndFrom;
  const int row=static_cast<int>(n.dwItemSpec);
  RECT rc{};
  if(!ListView_GetItemRect(list,row,&rc,LVIR_BOUNDS))return std::nullopt;
  const HWND header=ListView_GetHeader(list);
  const auto dc=n.hdc;
  const int saved=SaveDC(dc);
  const unsigned dpi=GetDpiForWindow(list);
  const auto px=[dpi](int x) {return ScaleByDpi(x,dpi);};
  const int y=(rc.bottom+rc.top)/2;
  const UINT state=ListView_GetItemState(list,row,LVIS_SELECTED|LVIS_FOCUSED|LVIS_STATEIMAGEMASK);
  const bool selected=(state&LVIS_SELECTED)!=0;
  const bool checks=(ListView_GetExtendedListViewStyle(list)&LVS_EX_CHECKBOXES)!=0;
  const auto ink=g_themeColors.crControlText;
  const auto bg=selected?BlendColor(g_themeColors.crControl,g_themeColors.crAccent,g_bThemeIsDark?53:16):g_themeColors.crControl;
  PaintSolid(dc,rc,bg);
  if(selected){RECT stripe=rc;stripe.right=stripe.left+px(3);PaintSolid(dc,stripe,g_themeColors.crAccent);}
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
  SelectObject(dc,GetOwnerDrawFont(list));
  for(int col=0;col<Header_GetItemCount(header);++col) {
    RECT cell{};if(!Header_GetItemRect(header,col,&cell))continue;
    MapWindowPoints(header,list,reinterpret_cast<POINT*>(&cell),2);
    if(cell.right<=cell.left+px(10))continue;
    cell.top=rc.top;cell.bottom=rc.bottom;cell.right-=px(5);
    wchar_t text[512]{};ListView_GetItemText(list,row,col,text,static_cast<int>(std::size(text)));
    if(!col) {
      if(checks) {
        const bool on=(state&LVIS_STATEIMAGEMASK)==INDEXTOSTATEIMAGEMASK(2);
        RECT box{cell.left+px(4),y-px(7),cell.left+px(18),y+px(7)};
        DrawRoundedRect(dc,box,on?g_themeColors.crAccent:g_themeColors.crControl,
            BlendColor(g_themeColors.crControl,ink,48),px(3));
        if(on)client_links_ui::Glyph(dc,box,0xE73E,g_themeColors.crAccentText,px(11));
        cell.left+=px(20);
      }
      cell.left+=px(7);
      LVITEMW item{};item.iItem=row;item.mask=LVIF_IMAGE;
      auto images=ListView_GetImageList(list,LVSIL_SMALL);
      if(images && ListView_GetItem(list,&item) && item.iImage>=0) {
        if(auto logo=ImageList_GetIcon(images,item.iImage,ILD_TRANSPARENT)) {
          DrawIconEx(dc,cell.left,y-px(10),logo,px(20),px(20),0,nullptr,DI_NORMAL);
          DestroyIcon(logo);
        }
        cell.left+=px(28);
      }
    } else cell.left+=px(9);
    const bool tag=col==1 && (info->idFrom==IDC_BACKUP_CLIENTS || !GetDlgItem(dlg,IDC_MOVE_URLS));
    if(tag && *text) {
      const bool good=!wcscmp(text,L"Open") || !wcscmp(text,L"Add new") || !wcscmp(text,L"Include");
      const bool warn=!wcscmp(text,L"Replace client");
      const bool highlight=!wcscmp(text,L"Pinned") || !wcscmp(text,L"Keep both");
      const auto accent=good?(g_bThemeIsDark?RGB(110,222,183):RGB(7,105,72)):
          warn?(g_bThemeIsDark?RGB(255,189,115):RGB(146,64,7)):
          highlight?(g_bThemeIsDark?RGB(140,201,255):RGB(25,79,155)):ink;
      SIZE size{};GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);
      RECT pill{cell.left-px(5),y-px(10),(std::min)(cell.right,cell.left+size.cx+px(10)),y+px(10)};
      const auto fill=BlendColor(bg,accent,g_bThemeIsDark?13:10);
      DrawRoundedRect(dc,pill,fill,fill,px(6));
      SetTextColor(dc,accent);
      DrawTextW(dc,text,-1,&pill,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
      SetTextColor(dc,ink);
    } else DrawTextW(dc,text,-1,&cell,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
  }
  if((state&LVIS_FOCUSED) && GetFocus()==list && !(SendMessageW(list,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS))
    DrawFocusRect(dc,&rc);
  RestoreDC(dc,saved);return result(CDRF_SKIPDEFAULT);
}
static void ThemeList(HWND list) {
  SetWindowTheme(list,g_bThemeIsDark?L"DarkMode_Explorer":L"Explorer",nullptr);
  ListView_SetBkColor(list,g_themeColors.crControl);
  ListView_SetTextBkColor(list,g_themeColors.crControl);
  ListView_SetTextColor(list,g_themeColors.crControlText);
  if(HWND header=ListView_GetHeader(list))SetWindowSubclass(header,HeaderProc,1,0);
}
struct Style {
  HFONT heading=nullptr,subhead=nullptr;
  HIMAGELIST images=nullptr;
  Style()=default;
  Style(const Style &)=delete;
  ~Style(){
    if(heading)DeleteObject(heading);
    if(subhead)DeleteObject(subhead);
    if(images)ImageList_Destroy(images);
  }
  void Init(HWND dlg,HWND list,int title,int smallTitle=0) {
    const UINT dpi=GetDpiForWindow(dlg);
    auto font=[dpi](int px){return CreateFontW(-ScaleByDpi(px,dpi),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,
         DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");};
    SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))));
    heading=font(23);subhead=font(16);
    SetFont(dlg,title,heading);if(smallTitle)SetFont(dlg,smallTitle,subhead);
    const int px=ScaleByDpi(34,dpi);
    SetWindowLongPtrW(list,GWL_STYLE,GetWindowLongPtrW(list,GWL_STYLE)|LVS_SHAREIMAGELISTS);
    images=ImageList_Create(px,px,ILC_COLOR32|ILC_MASK,1,16);
    if(images) {
      ListView_SetImageList(list,images,LVSIL_SMALL);
      ImageList_AddIcon(images,LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES)));
    }
    ApplyCleanupDialogTheme(dlg);ThemeList(list);
  }
  static void SetFont(HWND dlg,int id,HFONT font) {
    if(font)SendDlgItemMessageW(dlg,id,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
  }
};
struct ReviewItem {std::wstring owner;client_links::Link link;};
struct Links {
  std::vector<ReviewItem> rows;
  Style style;
  bool confirm=false;
  void Select(HWND dlg,int row) {
    if(row<0 || static_cast<size_t>(row)>=rows.size())return;
    auto &r=rows[row];
    Label(dlg,IDC_MOVE_NAME,r.owner+L"   /   "+r.link.label);
    Label(dlg,IDC_MOVE_URLS,r.link.url);
  }
  static INT_PTR CALLBACK Dialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    try {
      if(msg==WM_NOTIFY)if(auto drawn=PaintList(dlg,lp))return *drawn;
      if(auto themed=HandleCleanupDialogTheme(dlg,msg,wp,lp))return *themed;
      auto *self=reinterpret_cast<Links*>(GetWindowLongPtrW(dlg,DWLP_USER));
      if(msg==WM_INITDIALOG) {
        self=reinterpret_cast<Links*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);
        HWND list=GetDlgItem(dlg,IDC_MOVE_LIST);
        self->style.Init(dlg,list,IDC_MOVE_TITLE);
        ThemeList(list);
        if(self->confirm)Label(dlg,IDOK,L"Include links");
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_INFOTIP);
        Column(list,0,L"Client",228);Column(list,1,L"Link",148);Column(list,2,L"Website",270);
        RECT area{};GetClientRect(list,&area);ListView_SetColumnWidth(list,2,(std::max)(80,static_cast<int>(area.right)-ScaleByDpi(398,GetDpiForWindow(dlg))));
        ThemeList(list);
        for(const auto &r:self->rows) {
          int row=Row(list,ListView_GetItemCount(list),r.owner);
          Cell(list,row,1,r.link.label);
          Cell(list,row,2,std::wstring(client_links::Authority(r.link.url)));
        }
        ListView_SetItemState(list,0,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
        self->Select(dlg,0);return TRUE;
      }
      if(!self)return FALSE;
      if(msg==WM_NOTIFY && lp) {
        auto &change=*reinterpret_cast<NMLISTVIEW*>(lp);
        if(change.hdr.idFrom==IDC_MOVE_LIST && change.hdr.code==LVN_ITEMCHANGED &&
           change.uNewState&LVIS_SELECTED)self->Select(dlg,change.iItem);
      }
      if(msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)) {
        EndDialog(dlg,LOWORD(wp));return TRUE;
      }
      if(msg==WM_CLOSE){EndDialog(dlg,IDCANCEL);return TRUE;}
    }catch(...) {Warn(dlg,L"Could not display all the addresses.");EndDialog(dlg,IDCANCEL);}
    return FALSE;
  }
};
struct Preview {
  Mode mode=Mode::Backup;
  Package clients;
  std::vector<std::optional<BY_HANDLE_FILE_INFORMATION>> existing;
  std::vector<Action> actions;
  client_links::Book incomingShared;
  // Setup files flatten the visible links for each client. A profile backup
  // stores the original per-client lists and one separate shared list.
  std::vector<client_links::Book> profileLinks;
  bool fullBackup=false,setupIncludesLinks=true;
  const client_links::Book &ShownLinks(size_t index) const {
    return fullBackup?profileLinks.at(index):clients.at(index).links;
  }
  bool ShowShared() const {return mode==Mode::Backup || fullBackup;}
  RestoreReview *restore=nullptr;
  bool all=false,loading=false,include=false,reviewed=false;
  int current=-1;
  Style style;
  size_t Count() const {
    return all?actions.size():static_cast<size_t>(std::count_if(actions.begin(),actions.end(),[](Action a){return a!=Action::Skip;}));
  }
  size_t LinkCount() const {
    size_t count=ShowShared()?incomingShared.size():0;
    for(size_t i=0;i<clients.size();++i)if(all || actions[i]!=Action::Skip)count+=ShownLinks(i).size();
    return count;
  }
  static const wchar_t *Description(Action a) {
    switch(a) {
      case Action::Add:return L"Add new";
      case Action::Replace:return L"Replace client";
      case Action::Copy:return L"Keep both";
      default:return L"Skip";
    }
  }
  void UpdateRow(HWND dlg,int row) {
    const auto i=static_cast<size_t>(row);
    const auto a=actions.at(i);
    HWND list=GetDlgItem(dlg,IDC_MOVE_LIST);
    const auto label=all?(existing[i]?L"Replace client":L"Add new"):
        mode==Mode::Import && existing[i]?L"Skip existing":
        mode==Mode::Share && a==Action::Add?L"Include":
        a==Action::Skip && existing[i]?L"Keep current":Description(a);
    Cell(list,row,1,label);
    Cell(list,row,2,ShownLinks(i).empty()?L"\u2014":std::to_wstring(ShownLinks(i).size()));
    if(mode!=Mode::Backup)ListView_SetCheckState(list,row,a!=Action::Skip);
  }
  void Select(HWND dlg,int row) {
    if(row<0 || static_cast<size_t>(row)>=clients.size())return;
    current=row;
    if(mode!=Mode::Backup)return;
    HWND control=GetDlgItem(dlg,IDC_MOVE_ACTION);
    SendMessageW(control,CB_RESETCONTENT,0,0);
    const bool conflict=existing[row].has_value();
    auto option=[&](const wchar_t *s){SendMessageW(control,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));};
    if(conflict) {option(L"Keep current");option(L"Replace this client");option(L"Keep both with a new name");}
    else {option(L"Add new client");option(L"Skip this client");}
    const auto a=actions[row];
    SendMessageW(control,CB_SETCURSEL,conflict?(a==Action::Copy?2:a==Action::Replace?1:0):(a==Action::Skip),0);
    EnableWindow(control,!all);
  }
  void Summary(HWND dlg) {
    const size_t count=Count(),availableLinks=LinkCount();
    const size_t conflicts=std::count_if(existing.begin(),existing.end(),[](const auto &e){return e.has_value();});
    const bool backup=mode==Mode::Backup,send=mode==Mode::Share;
    const size_t links=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED?availableLinks:
        (backup?availableLinks-incomingShared.size():0);
    const size_t replacements=std::count(actions.begin(),actions.end(),Action::Replace);
    const size_t copies=std::count(actions.begin(),actions.end(),Action::Copy);
    Label(dlg,IDC_MOVE_HEAD,backup?std::format(L"{} in this backup    \u00B7    {} already on this PC",clients.size(),conflicts):
      fullBackup?L"Close the selected client browsers first. Use Restore backup to open the saved file.":
      send?L"Choose a setup for a teammate or a full backup of your selected profiles.":
      std::format(L"{} new    \u00B7    {} already on this PC and will be skipped",clients.size()-conflicts,conflicts));
    Label(dlg,IDC_MOVE_ITEMS,(backup || fullBackup)?L"Backup contents":L"Setup contents");
    Label(dlg,IDC_MOVE_CONTENTS,std::format(L"{} selected\r\n{}\r\n{} saved link{}",count,
          fullBackup?L"Browser profiles, Notes and icons":backup?L"Profiles, Notes and icons":L"Names, icons and browser choices",links,links==1?L"":L"s"));
    Label(dlg,IDC_MOVE_SUMMARY,backup?
          (all?L"Replaces the entire collection, including clients absent from this backup.":
            std::format(L"{} to add    \u00B7    {} to replace    \u00B7    {} to keep both\r\n{} will be skipped. Other clients stay in place.",
                        count-replacements-copies,replacements,copies,clients.size()-count)):
          fullBackup?L"Includes stored session files, cookies and browser history.\r\nWindows or the site may require you to sign in again.":
          send?L"Only checked clients are included. Review addresses for private data before sharing.":
               L"Existing clients stay as they are. Imported clients need a fresh sign-in.");
    Label(dlg,IDC_MOVE_HINT,backup?
          (all?L"Your current collection moves to a recovery folder first. Existing all-client links take priority.":
               L"Change individual matches on the left. Replaced clients move to recovery. Existing all-client links take priority."):
          fullBackup?L"This backup contains sensitive data and is not encrypted. Store it in a private location.":
          L"Excludes Notes, passwords, cookies, browser history and active sessions.");
    Label(dlg,IDOK,backup?(all?L"Replace all":std::format(L"Restore {}",count)):
          fullBackup?L"Save backup...":send?L"Save setup...":std::format(L"Add {} client{}",count,count==1?L"":L"s"));
    EnableWindow(GetDlgItem(dlg,IDOK),count>0);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_REVIEW),links>0);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_SCOPE),!fullBackup && (backup?!incomingShared.empty():availableLinks>0));
    Show(dlg,IDC_MOVE_SCOPE,!backup || !incomingShared.empty());
    Show(dlg,IDC_MOVE_ACTION,!all && backup);
    Show(dlg,IDC_MOVE_ACTION_LABEL,!all && backup);
  }
  void Init(HWND dlg) {
    loading=true;
    const bool backup=mode==Mode::Backup,send=mode==Mode::Share;
    const wchar_t *title=backup?L"Restore backup":send?L"Share clients":L"Import setup";
    SetWindowTextW(dlg,(std::wstring(L"ctSpaces  -  ")+title).c_str());
    Label(dlg,IDC_MOVE_TITLE,title);
    const HWND list=GetDlgItem(dlg,IDC_MOVE_LIST);
    style.Init(dlg,list,IDC_MOVE_TITLE,IDC_MOVE_ITEMS);
    for(int id:{IDC_MOVE_MODE_MERGE,IDC_MOVE_MODE_REPLACE})Show(dlg,id,backup || send);
    for(int id:{IDC_MOVE_ALL,IDC_MOVE_NONE})Show(dlg,id,!backup);
    Show(dlg,IDC_MOVE_DESC,mode==Mode::Import);
    if(send) {
      Label(dlg,IDC_MOVE_MODE_MERGE,L"Setup only (.ctsetup)");
      Label(dlg,IDC_MOVE_MODE_REPLACE,L"Full profile backup (.7z)");
    } else if(!backup)Label(dlg,IDC_MOVE_DESC,L"Clients in this setup");
    CheckRadioButton(dlg,IDC_MOVE_MODE_MERGE,IDC_MOVE_MODE_REPLACE,IDC_MOVE_MODE_MERGE);
    if(backup)Label(dlg,IDC_MOVE_SCOPE,L"Add missing all-client links");
    SetWindowTheme(GetDlgItem(dlg,IDC_MOVE_ACTION),g_bThemeIsDark?L"DarkMode_CFD":L"Explorer",nullptr);
    ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_INFOTIP|(backup?0:LVS_EX_CHECKBOXES));
    RECT area{};GetClientRect(list,&area);const UINT dpi=GetDpiForWindow(dlg);
    Column(list,0,L"Client",(std::max)(100,MulDiv(area.right,96,dpi)-205));
    Column(list,1,L"Action",126);Column(list,2,L"Links",54);ThemeList(list);
    const fs::path live=g_sDataDir/L"Sites";
    existing.resize(clients.size());
    for(size_t i=0;i<clients.size();++i) {
      const auto &c=clients[i];
      if(!send) {
        const auto result=CtBackup::InspectRestoreTarget(live,c.name,existing[i]);
        if(!result.ok()){Warn(dlg,result.details);EndDialog(dlg,IDCANCEL);return;}
      }
      actions.push_back(existing[i]?Action::Skip:Action::Add);
      int image=0;
      if(!c.pixels.empty() && style.images && i<1024) {
        const auto ico=client_setup::IconFile(c.pixels);
        if(HICON icon=CreateIconFromResourceEx(reinterpret_cast<PBYTE>(const_cast<char*>(ico.data()+22)),
            static_cast<DWORD>(ico.size()-22),TRUE,0x00030000,22,22,LR_DEFAULTCOLOR)) {
          image=ImageList_AddIcon(style.images,icon);DestroyIcon(icon);
        }
      }
      const int row=Row(list,static_cast<int>(i),c.name,image);
      UpdateRow(dlg,row);
    }
    CheckDlgButton(dlg,IDC_MOVE_SCOPE,BST_CHECKED);
    loading=false;
    ListView_SetItemState(list,0,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
    Select(dlg,0);Summary(dlg);
  }
  bool Review(HWND dlg,bool confirm) {
    Links links;links.confirm=confirm;
    if(ShowShared() && IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED)
      for(const auto &link:incomingShared)links.rows.push_back({L"All clients",link});
    for(size_t i=0;i<clients.size();++i)if(all || actions[i]!=Action::Skip)
      for(const auto &link:ShownLinks(i))links.rows.push_back({clients[i].name,link});
    if(links.rows.empty())return true;
    const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_REVIEW_LINKS),dlg,Links::Dialog,
                                      reinterpret_cast<LPARAM>(&links));
    if(result==-1)Warn(dlg,L"The link preview could not be opened.");
    reviewed=result==IDOK;
    return reviewed;
  }
  bool PrepareShared(HWND dlg) {
    restore->updateShared=false;
    if(incomingShared.empty() || !include)return true;
    std::wstring why;
    if(!client_links::Load(g_sDataDir,restore->before,why,true)){Warn(dlg,why);return false;}
    auto &next=restore->after;
    next=restore->before.links;
    for(auto link:incomingShared) {
      if(std::ranges::any_of(next,[&](const auto &a){return client_links::Equal(a.label,link.label);}))continue;
      if(!restore->before.links.empty())link.primary=false;
      next.push_back(std::move(link));
    }
    std::string validation;
    if(!client_links::Encode(next,validation,why,true)){
      Warn(dlg,why+L"\n\nClear Add missing all-client links to continue without changing them.");return false;
    }
    restore->updateShared=next!=restore->before.links;
    return true;
  }
  bool CommitChoice(HWND dlg) {
    if(!Count())return false;
    if(mode==Mode::Share) {
      const bool selectedFull=IsDlgButtonChecked(dlg,IDC_MOVE_MODE_REPLACE)==BST_CHECKED;
      if(fullBackup!=selectedFull || (IsDlgButtonChecked(dlg,IDC_MOVE_MODE_MERGE)==BST_CHECKED)==selectedFull)
        return false;
    }
    include=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED;
    if(mode!=Mode::Backup) {
      if(mode==Mode::Share && !fullBackup && include && !reviewed && !Review(dlg,true))return false;
      Package selected;
      for(size_t i=0;i<clients.size();++i)if(actions[i]!=Action::Skip){
        if(!include)clients[i].links.clear();
        selected.push_back(std::move(clients[i]));
      }
      clients=std::move(selected);return true;
    }
    restore->replaceAll=all;
    restore->actions.clear();
    if(!PrepareShared(dlg))return false;
    if(all) {
      return MessageBoxW(dlg,L"Replace your entire client collection?\n\nClients missing from this backup will leave the launcher. "
            L"Your previous collection will be kept in a recovery folder. This includes saved browser data and Notes.\n\nContinue?",
            L"Replace all clients",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES;
    }
    std::set<std::wstring,client_setup::Order> used;
    for(const auto &c:clients)used.insert(c.name);
    std::wstring notice;
    const auto live=g_sDataDir/L"Sites";
    for(size_t i=0;i<clients.size();++i) {
      if(actions[i]==Action::Skip)continue;
      const auto &name=clients[i].name;
      CtBackup::RestoreChoice choice{name,name};
      if(actions[i]==Action::Replace) {
        if(!existing[i])return false;
        choice.replace=existing[i];
        notice+=L"\nReplace   "+name;
      } else if(actions[i]==Action::Copy) {
        for(unsigned suffix=2;;++suffix){
          if(suffix>100000) {Warn(dlg,L"No available name for "+name);return false;}
          choice.target=std::format(L"{} ({})",name,suffix);
          if(!CtBackup::Detail::IsNewClientTargetPathWithinLegacyBudget(live,choice.target)) {
            Warn(dlg,L"The new name for "+name+L" would exceed the Windows path limit. Choose another action.");return false;
          }
          if(used.contains(choice.target))continue;
          std::optional<BY_HANDLE_FILE_INFORMATION> conflict;
          const auto check=CtBackup::InspectRestoreTarget(live,choice.target,conflict);
          if(!check.ok()){Warn(dlg,check.details);return false;}
          if(!conflict)break;
        }
        used.insert(choice.target);notice+=L"\nAdd as   "+choice.target;
      }
      restore->actions.push_back(std::move(choice));
    }
    return notice.empty() || MessageBoxW(dlg,(L"Apply these choices?\n"+notice+
          L"\n\nReplaced clients move to a recovery folder first.").c_str(),
          L"Confirm restore",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
  }
  static INT_PTR CALLBACK Dialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    try {
      if(msg==WM_NOTIFY)if(auto drawn=PaintList(dlg,lp))return *drawn;
      if(auto themed=HandleCleanupDialogTheme(dlg,msg,wp,lp))return *themed;
      auto *s=reinterpret_cast<Preview*>(GetWindowLongPtrW(dlg,DWLP_USER));
      if(msg==WM_INITDIALOG) {
        s=reinterpret_cast<Preview*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,lp);s->Init(dlg);return TRUE;
      }
      if(!s || s->loading)return FALSE;
      if(msg==WM_NOTIFY && lp) {
        const auto &n=*reinterpret_cast<NMLISTVIEW*>(lp);
        if(n.hdr.idFrom!=IDC_MOVE_LIST || (n.hdr.code!=LVN_ITEMCHANGED && n.hdr.code!=NM_DBLCLK) || n.iItem<0 || static_cast<size_t>(n.iItem)>=s->actions.size())return FALSE;
        int row=n.iItem;
        if(n.hdr.code==LVN_ITEMCHANGED && (n.uChanged&LVIF_STATE)) {
          if(n.uNewState&LVIS_SELECTED)s->Select(dlg,row);
          if(s->mode!=Mode::Backup && (n.uOldState^n.uNewState)&LVIS_STATEIMAGEMASK) {
            const bool checked=((n.uNewState&LVIS_STATEIMAGEMASK)>>12)==2;
            s->actions[row]=checked && !s->existing[row]?Action::Add:Action::Skip;
            s->loading=true;s->UpdateRow(dlg,row);s->loading=false;
            s->reviewed=false;s->Summary(dlg);
          }
        }
        if(n.hdr.code==NM_DBLCLK && s->mode==Mode::Backup && !s->all){
          s->Select(dlg,row);SendDlgItemMessageW(dlg,IDC_MOVE_ACTION,CB_SHOWDROPDOWN,TRUE,0);
        }
      }
      if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {EndDialog(dlg,IDCANCEL);return TRUE;}
      if(msg!=WM_COMMAND)return FALSE;
      int id=LOWORD(wp);
      if(id==IDOK) {if(s->CommitChoice(dlg))EndDialog(dlg,IDOK);return TRUE;}
      if(id==IDC_MOVE_SCOPE){s->reviewed=false;s->Summary(dlg);return TRUE;}
      if(id==IDC_MOVE_REVIEW){s->Review(dlg,false);return TRUE;}
      if(s->mode==Mode::Share && (id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE)) {
        // Changing format must keep the exact checked clients. A backup
        // always includes all links, while setup remembers the user's choice.
        if(!s->fullBackup)s->setupIncludesLinks=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED;
        s->fullBackup=id==IDC_MOVE_MODE_REPLACE;
        CheckRadioButton(dlg,IDC_MOVE_MODE_MERGE,IDC_MOVE_MODE_REPLACE,id);
        CheckDlgButton(dlg,IDC_MOVE_SCOPE,(s->fullBackup || s->setupIncludesLinks)?BST_CHECKED:BST_UNCHECKED);
        Label(dlg,IDC_MOVE_SCOPE,s->fullBackup?L"All saved links included":L"Include saved links");
        s->loading=true;
        for(int i=0;i<static_cast<int>(s->actions.size());++i)s->UpdateRow(dlg,i);
        s->loading=false;
        s->reviewed=false;s->Summary(dlg);return TRUE;
      }
      if(id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE || id==IDC_MOVE_ALL || id==IDC_MOVE_NONE) {
        s->all=s->mode==Mode::Backup && id==IDC_MOVE_MODE_REPLACE;
        s->loading=true;
        for(int i=0;i<static_cast<int>(s->actions.size());++i){
          if(s->mode!=Mode::Backup)s->actions[i]=id==IDC_MOVE_ALL && !s->existing[i]?Action::Add:Action::Skip;
          s->UpdateRow(dlg,i);
        }
        s->loading=false;s->Select(dlg,s->current);s->reviewed=false;s->Summary(dlg);return TRUE;
      }
      if(id==IDC_MOVE_ACTION && HIWORD(wp)==CBN_SELCHANGE && s->mode==Mode::Backup && !s->all && s->current>=0) {
        const auto index=SendDlgItemMessageW(dlg,id,CB_GETCURSEL,0,0);
        const int row=s->current;
        s->actions[row]=s->existing[row]?(index==2?Action::Copy:index==1?Action::Replace:Action::Skip):
                                         (index==0?Action::Add:Action::Skip);
        s->UpdateRow(dlg,row);s->Summary(dlg);return TRUE;
      }
    } catch(...) {Warn(dlg,L"Could not finish the review. No clients have been changed.");EndDialog(dlg,IDCANCEL);}
    return FALSE;
  }
  bool ShowDialog(HWND owner) {
    if(clients.empty()){Warn(owner,L"There are no clients to review.");return false;}
    const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_TRANSFER),owner,Dialog,reinterpret_cast<LPARAM>(this));
    if(result==-1)Warn(owner,L"Could not show the review.");
    return result==IDOK;
  }
};
static std::string CapturePixels(const std::wstring &name,const fs::path &root) {
  // Render a visible icon to a fresh bitmap. Never transmit the original
  // multi-image container, metadata or any trailing data.
  const DWORD attr=GetFileAttributesW((root/L"client.ico").c_str());
  if(attr==INVALID_FILE_ATTRIBUTES || attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))return {};
  constexpr int side=client_setup::iconSide;
  HICON icon=GetClientIconForUi(name,side);
  if(!icon)return {};
  std::string bytes(client_setup::iconBytes,0);
  BITMAPINFO info{};
  info.bmiHeader={sizeof(BITMAPINFOHEADER),side,side,1,32,BI_RGB};
  HDC dc=CreateCompatibleDC(nullptr);
  if(!dc)return {};
  void *bits=nullptr;
  HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
  if(!bmp){DeleteDC(dc);return {};}
  HGDIOBJ old=SelectObject(dc,bmp);
  memset(bits,0,bytes.size());
  const bool painted=DrawIconEx(dc,0,0,icon,side,side,0,nullptr,DI_NORMAL)!=FALSE;
  GdiFlush();memcpy(bytes.data(),bits,bytes.size());
  bool alpha=false;
  for(size_t i=3;i<bytes.size();i+=4)alpha|=bytes[i]!=0;
  if(!alpha && painted) {
    DrawIconEx(dc,0,0,icon,side,side,0,nullptr,DI_MASK);
    GdiFlush();
    for(size_t i=0;i<bytes.size();i+=4)
      bytes[i+3]=static_cast<unsigned char*>(bits)[i]?0:static_cast<char>(255);
  }
  SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
  if(!painted)return {};
  for(size_t i=0;i<bytes.size();i+=4)if(!bytes[i+3])bytes[i]=bytes[i+1]=bytes[i+2]=0;
  return bytes;
}
static std::optional<fs::path> PickSetup(HWND owner,bool writing) {
  std::vector<wchar_t> path(32768,0);
  if(writing)wcscpy_s(path.data(),path.size(),L"Client setup.ctsetup");
  OPENFILENAMEW ofn{sizeof(ofn)};
  ofn.hwndOwner=owner;ofn.lpstrFile=path.data();ofn.nMaxFile=static_cast<DWORD>(path.size());
  ofn.lpstrFilter=L"ctSpaces setup (*.ctsetup)\0*.ctsetup\0\0";
  ofn.lpstrDefExt=L"ctsetup";
  ofn.lpstrTitle=writing?L"Save setup to share":L"Import setup";
  ofn.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|
      (writing?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
  if(!(writing?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn)))return std::nullopt;
  return fs::path(path.data());
}
static bool CanTransfer() {
  return g_bUiEnabled && !g_isLaunchInFlight.load() && !g_bDefaultProfileUiBusy &&
         !g_bCleanupBusy.load() && !g_bCloseAllClientsPending && !g_bClientNotesBusy.load();
}
} // namespace transfer_ui

static bool ReviewBackup(const CtBackup::StagedRestore &stage,RestoreReview &review) {
  using namespace transfer_ui;
  try {
    Preview s;s.restore=&review;
    std::vector<std::wstring> names;
    const auto check=CtBackup::StagedClientNames(stage,names);
    if(!check.ok()){Warn(g_hGui,check.details);return false;}
    std::wstring why;
    if(!stage.sharedLinks.empty() && !client_links::Decode(stage.sharedLinks,s.incomingShared,why,true)){
      Warn(g_hGui,why);return false;
    }
    for(const auto &name:names) {
      client_links::Snapshot links;
      if(!client_links::Load(stage.payloadDir/name,links,why)){
        Warn(g_hGui,name+L"\n"+why);return false;
      }
      s.clients.push_back({name,0,{},std::move(links.links)});
    }
    return s.ShowDialog(g_hGui);
  } catch(...) { Warn(g_hGui,L"The backup preview could not be prepared.");return false; }
}
static void ShareSetup(const std::vector<std::wstring> &selected) {
  using namespace transfer_ui;
  if(!CanTransfer() || selected.empty())return;
  try {
    Preview s;s.mode=Mode::Share;
    std::wstring why;client_links::Snapshot shared;
    if(!client_links::Load(g_sDataDir,shared,why,true)){Warn(g_hGui,why);return;}
    s.incomingShared=shared.links;
    for(const auto &name:selected) {
      client_links::Snapshot local;
      fs::path root;
      if(!TryGetSafeClientProfilePath(name,root) || !client_links::Load(root,local,why)){
        Warn(g_hGui,name+L"\n"+why);return;
      }
      Client c{name,client_setup::Browser(root,static_cast<unsigned>(g_selectedBrowser)),CapturePixels(name,root)};
      for(auto &item:client_links::ForClient(local.links,shared.links)) {
        item.link.primary=c.links.empty();
        c.links.push_back(std::move(item.link));
      }
      s.profileLinks.push_back(std::move(local.links));
      s.clients.push_back(std::move(c));
    }
    if(!s.ShowDialog(g_hGui) || !CanTransfer())return;
    if(s.fullBackup) {
      // Reuse the ordinary local backup transaction, including its profile
      // use checks, Notes flush, file picker and archive verification.
      std::vector<std::wstring> names;
      for(const auto &c:s.clients)names.push_back(c.name);
      if(!names.empty())ExportChosenClients(&names);
      return;
    }
    const auto path=PickSetup(g_hGui,true);if(!path)return;
    if(!client_setup::Write(*path,s.clients,g_sDataDir/L"Sites",why)){Warn(g_hGui,why);return;}
    MessageBoxW(g_hGui,(L"Setup saved.\n\n"+path->wstring()+
       L"\n\nShare this file only with trusted teammates. It does not contain your browser profiles or Notes.").c_str(),
       L"Share setup",MB_OK|MB_ICONINFORMATION);
  } catch(...) {Warn(g_hGui,L"The setup file could not be created.");}
}
static void ImportSetup() {
  using namespace transfer_ui;
  if(!CanTransfer())return;
  fs::path temp,recovery;
  try {
    const auto path=PickSetup(g_hGui,false);if(!path)return;
    Preview s;s.mode=Mode::Import;
    std::wstring why;
    if(!client_setup::Read(*path,s.clients,why)){Warn(g_hGui,why);return;}
    if(!s.ShowDialog(g_hGui) || !CanTransfer())return;
    const auto live=g_sDataDir/L"Sites";
    std::vector<CtBackup::RestoreChoice> add;
    for(const auto &c:s.clients) {
      if(!CtBackup::Detail::IsNewClientTargetPathWithinLegacyBudget(live,c.name)){
        Warn(g_hGui,L"The name is too long for a new client on this PC.\n\n"+c.name);return;
      }
      add.push_back({c.name,c.name}); // No replacement identities in setup imports.
    }
    std::optional<ScopedKernelHandle> reserved;
    auto check=PrepareRestoreFolders(temp,recovery,reserved);
    if(!check.ok()){Warn(g_hGui,check.details);return;}
    if(!reserved || !*reserved){Warn(g_hGui,L"Could not reserve the setup directory.");return;}
    CtBackup::StagedRestore stage;
    if(!client_setup::Stage(temp,s.clients,stage,why)){
      RemoveEmptyRestoreReservation(temp,reserved->get());
      Warn(g_hGui,why+L"\n\nSetup staging location\n"+temp.wstring());return;
    }
    reserved.reset();
    auto result=CtBackup::MergeStagedRestore(stage,live,recovery,add);
    if(!result.ok()) {
      auto discard=CtBackup::DiscardStagedRestore(stage);
      Warn(g_hGui,result.details+(discard.ok()?std::wstring():L"\n\nStaging location\n"+temp.wstring()));return;
    }
    UpdateClientsComboBox();UpdatePinButtonState();
    if(!s.clients.empty())SelectPinnedClient(s.clients.front().name);
    auto notice=std::format(L"Added {} client{}. Existing clients were left in place.\n\nSign in when you first open each new client.",
        add.size(),add.size()==1?L"":L"s");
    if(!result.details.empty())notice+=L"\n\n"+result.details;
    MessageBoxW(g_hGui,notice.c_str(),L"Import setup",MB_OK|MB_ICONINFORMATION);
  } catch(...) {Warn(g_hGui,L"Import stopped. Review the client list and any retained staging files.\n"+temp.wstring());}
}
