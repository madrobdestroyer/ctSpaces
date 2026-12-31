// Native dialogs shared by the two distinct file types. Loading a preview
// never opens an address, launches a profile, or changes a client.
namespace transfer_ui {
using client_setup::Package;
using client_setup::Client;
enum class Mode { Backup, Import, Share };
enum class Action { Add, Skip, Replace, Copy, Links };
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
  const bool setup=GetDlgItem(dlg,IDC_MOVE_BADGE)!=nullptr;
  if(n.dwDrawStage==CDDS_PREPAINT)return result(CDRF_NOTIFYITEMDRAW|(setup?CDRF_NOTIFYPOSTPAINT:0));
  if(setup && n.dwDrawStage==CDDS_POSTPAINT) {
    RECT area{},last{};GetClientRect(n.hdr.hwndFrom,&area);
    const int count=ListView_GetItemCount(n.hdr.hwndFrom);
    if(count && ListView_GetItemRect(n.hdr.hwndFrom,count-1,&last,LVIR_BOUNDS)) {
      area.top=last.bottom;
      if(area.bottom>area.top)FillRect(n.hdc,&area,g_hbrThemeControl);
    }
    return result(CDRF_DODEFAULT);
  }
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
  const bool clients=info->idFrom==IDC_BACKUP_CLIENTS || setup;
  const auto bg=clients?client_links_ui::editor_view::RowBackground(dc,rc,selected,dpi):
      selected?BlendColor(g_themeColors.crControl,g_themeColors.crAccent,g_bThemeIsDark?53:16):g_themeColors.crControl;
  if(!clients) {
    PaintSolid(dc,rc,bg);
    if(selected){RECT stripe=rc;stripe.right=stripe.left+px(3);PaintSolid(dc,stripe,g_themeColors.crAccent);}
  }
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
  SelectObject(dc,GetOwnerDrawFont(list));
  for(int col=0;col<Header_GetItemCount(header);++col) {
    RECT cell{};if(!Header_GetItemRect(header,col,&cell))continue;
    MapWindowPoints(header,list,reinterpret_cast<POINT*>(&cell),2);
    if(cell.right<=cell.left+px(10))continue;
    cell.top=rc.top;cell.bottom=rc.bottom;cell.right-=px(5);
    wchar_t text[512]{};ListView_GetItemText(list,row,col,text,static_cast<int>(std::size(text)));
    if(clients)SelectObject(dc,GetOwnerDrawFont(list,col==0));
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
    const bool tag=col==(setup?2:1) && (info->idFrom==IDC_BACKUP_CLIENTS || !GetDlgItem(dlg,IDC_MOVE_URLS));
    if(tag && *text) {
      const bool good=!wcscmp(text,L"Open") || !wcscmp(text,L"Add new") || !wcscmp(text,L"Include") || !wcscmp(text,L"Add links") || !wcscmp(text,L"Update") || !wcscmp(text,L"Auto-open");
      const bool warn=!wcscmp(text,L"Replace client") || !wcscmp(text,L"Unavailable");
      const bool highlight=!wcscmp(text,L"Pinned") || !wcscmp(text,L"Keep both") || !wcscmp(text,L"Review");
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
    InitImages(list,dpi);
    ApplyCleanupDialogTheme(dlg);ThemeList(list);
  }
  void InitImages(HWND list,UINT dpi) {
    const int px=ScaleByDpi(34,dpi);
    SetWindowLongPtrW(list,GWL_STYLE,GetWindowLongPtrW(list,GWL_STYLE)|LVS_SHAREIMAGELISTS);
    const auto next=ImageList_Create(px,px,ILC_COLOR32|ILC_MASK,1,16);
    if(!next)return;
    // Keep the existing image indexes when a per-monitor DPI change rebuilds the list.
    ImageList_AddIcon(next,LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES)));
    if(images) {
      const int count=ImageList_GetImageCount(images);
      for(int i=1;i<count;++i) {
        const auto image=ImageList_GetIcon(images,i,ILD_TRANSPARENT);
        const int index=image?ImageList_AddIcon(next,image):-1;
        if(image)DestroyIcon(image);
        if(index!=i){ImageList_Destroy(next);return;}
      }
    }
    ListView_SetImageList(list,next,LVSIL_SMALL);
    if(images)ImageList_Destroy(images);
    images=next;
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
#include "ClientSetupUi.inl"

// Each mode owns its selection, exclusions and consent. Switching modes
// never grants permission to open a link in a different review.
struct Choices {
  std::vector<Action> actions;
  Exclusions skipSites,skipLinks,chosenStartup;
  bool setupIncludesLinks=true,setupIncludesSites=true;
  bool enableStartup=false,reviewedStartup=false,reviewed=false;
};

struct MatchingClients {
  Choices add,links,both;
  Package reviewed;
  Choices &Selection(ImportMode mode) {
    return mode==ImportMode::Both?both:mode==ImportMode::Links?links:add;
  }
  client_links::Snapshot shared;
  std::vector<client_link_import::Plan> plans;
  std::vector<std::wstring> status;
  std::vector<std::wstring> problems;
  size_t eligible=0;

  bool Read(const Package &source,const std::vector<std::optional<BY_HANDLE_FILE_INFORMATION>> &existing,
            std::wstring &why) {
    const auto live=g_sDataDir/L"Sites";
    if(!client_links::Load(g_sDataDir,shared,why,true))return false;
    reviewed.resize(source.size());
    links.actions.assign(source.size(),Action::Skip);
    links.skipLinks.resize(source.size());links.chosenStartup.resize(source.size());
    links.setupIncludesSites=false;
    plans.resize(source.size());status.resize(source.size());problems.resize(source.size());
    for(size_t i=0;i<source.size();++i) {
      const auto &item=source[i];
      auto &visible=reviewed[i];
      visible.name=item.name;
      fs::path path;
      if(!existing[i])status[i]=L"No match";
      else if(IsClientArchived(item.name))status[i]=L"Archived";
      else if(item.links.empty())status[i]=L"No links";
      else if(!TryGetSafeClientProfilePath(item.name,path) || path!=live/item.name ||
              !client_link_import::Review(live,*existing[i],shared,item,visible,plans[i],problems[i])) {
        status[i]=L"Unavailable";
        if(problems[i].empty())problems[i]=L"Check this client in Manage clients before importing links.";
      } else if(visible.openLinks.empty() && std::ranges::none_of(plans[i].kinds,[](auto kind) {
                  return kind==client_link_import::Kind::Add || kind==client_link_import::Kind::Separate;
                }))status[i]=L"Up to date";
      else {
        ++eligible;
        links.actions[i]=Action::Links;
      }
    }
    if(std::ranges::any_of(existing,[](const auto &target){return !target;})) {
      both=links;
      both.setupIncludesSites=true;
      both.skipSites.resize(source.size());
      for(size_t i=0;i<source.size();++i)if(!existing[i])both.actions[i]=Action::Add;
    }
    return true;
  }
};

struct Preview : Choices {
  Package clients,additions;
  Mode mode=Mode::Backup;
  std::vector<std::optional<BY_HANDLE_FILE_INFORMATION>> existing;
  MatchingClients matches;
  client_links::Book incomingShared;
  // Setup files flatten the visible links for each client. A profile backup
  // stores the original per-client lists and one separate shared list.
  std::vector<client_links::Book> profileLinks;
  bool fullBackup=false;
  const client_links::Book &ShownLinks(size_t index) const {
    return fullBackup?profileLinks.at(index):clients.at(index).links;
  }
  bool ShowShared() const {return mode==Mode::Backup || fullBackup;}
  RestoreReview *restore=nullptr;
  bool all=false,loading=false,include=false;
  int current=-1;
  Style style;
  SetupPanel panel;
  client_setup::StartupConsent consent=client_setup::StartupConsent::Skip;
  std::vector<size_t> siteCounts;
  std::vector<CaptureStatus> captures;
  bool back=false;
  std::wstring tag;
  Action CheckedAction(size_t i) const {
    if(panel.LinksOnly() || (panel.Combined() && existing.at(i)))
      return matches.status.at(i).empty()?Action::Links:Action::Skip;
    return existing.at(i)?Action::Skip:Action::Add;
  }
  client_link_import::Pick SelectionFor(size_t i) const {
    return {skipLinks.at(i),chosenStartup.at(i),enableStartup && reviewedStartup && setupIncludesLinks};
  }
  client_link_import::Counts ChangeCount(size_t i) const {
    if(actions.at(i)!=Action::Links || !setupIncludesLinks)return {};
    return client_link_import::Count(matches.plans.at(i),clients.at(i),SelectionFor(i));
  }
  client_link_import::Counts Changes() const {
    client_link_import::Counts count;
    for(size_t i=0;i<clients.size();++i) {
      const auto row=ChangeCount(i);
      count.links+=row.links;count.opening+=row.opening;
    }
    return count;
  }
  void CheckImportMode(HWND dlg) const {
    CheckDlgButton(dlg,IDC_MOVE_MODE_MERGE,!panel.Updates()?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg,IDC_MOVE_MODE_REPLACE,panel.LinksOnly()?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg,IDC_MOVE_MODE_BOTH,panel.Combined()?BST_CHECKED:BST_UNCHECKED);
  }
  void ChooseImport(HWND dlg,ImportMode next) {
    if(!panel.hasMatches || next==panel.mode || (next==ImportMode::Both && !panel.mixed)) {
      CheckImportMode(dlg);return;
    }
    if(matches.plans.empty()) {
      std::wstring why;
      MatchingClients loaded;
      if(!loaded.Read(clients,existing,why)) {
        CheckImportMode(dlg);Warn(dlg,why);return;
      }
      matches=std::move(loaded);
    }
    // In the two update modes only the reviewed link data is visible for
    // existing clients. New clients keep their sole copy of the full payload.
    if(panel.Updates()!=(next!=ImportMode::Add)) {
      for(size_t i=0;i<clients.size();++i)if(existing[i])std::swap(clients[i],matches.reviewed[i]);
    }
    std::swap(static_cast<Choices&>(*this),matches.Selection(panel.mode));
    std::swap(static_cast<Choices&>(*this),matches.Selection(next));
    panel.mode=next;
    CheckImportMode(dlg);
    CheckDlgButton(dlg,IDC_MOVE_FAVORITES,setupIncludesSites?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(dlg,IDC_MOVE_SCOPE,setupIncludesLinks?BST_CHECKED:BST_UNCHECKED);
    HWND list=GetDlgItem(dlg,IDC_MOVE_LIST);
    const auto heading=[&](int id,const wchar_t *text) {
      LVCOLUMNW col{};col.mask=LVCF_TEXT;col.pszText=const_cast<wchar_t*>(text);
      if(!ListView_SetColumn(list,id,&col))throw std::runtime_error("Cannot show column");
    };
    heading(3,panel.LinksOnly()?L"New links":L"Bookmarks");
    heading(4,panel.LinksOnly()?L"To open":panel.Combined()?L"New links":L"Links");
    RefreshRows(dlg);
    panel.Layout(dlg,style);
  }
  size_t SelectedSites(size_t i) const {
    if(actions[i]==Action::Links)return 0;
    return fullBackup?siteCounts[i]:setupIncludesSites?siteCounts[i]-skipSites[i].size():0;
  }
  size_t SelectedLinks(size_t i) const {
    return fullBackup?profileLinks[i].size():setupIncludesLinks?clients[i].links.size()-skipLinks[i].size():0;
  }
  void RefreshRows(HWND dlg) {
    loading=true;
    auto list=GetDlgItem(dlg,IDC_MOVE_LIST);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    for(size_t i=0;i<actions.size();++i)UpdateRow(dlg,static_cast<int>(i));
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(list,nullptr,TRUE);
    loading=false;
    Summary(dlg);
  }
  bool ReviewSites(HWND dlg,bool favorites) {
    auto &currentSkip=favorites?skipSites:skipLinks;
    if(panel.LinksOnly() && favorites)return false;
    SiteReview review{clients,actions,favorites,currentSkip,nullptr,mode==Mode::Import};
    if(panel.Updates() && !favorites)review.updates=&matches.plans;
    const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_SETUP_REVIEW),dlg,SiteReview::Dialog,
        reinterpret_cast<LPARAM>(&review));
    if(result==-1)Warn(dlg,L"Could not open the site review.");
    if(result!=IDOK)return false;
    currentSkip=std::move(review.marked);
    if(!favorites)reviewed=true;
    RefreshRows(dlg);
    return true;
  }
  bool StartupOffered(size_t i,size_t j) const {
    return setupIncludesLinks && !fullBackup && actions.at(i)!=Action::Skip &&
           !skipLinks.at(i).contains(j) && (mode==Mode::Share || clients.at(i).openLinks.contains(j));
  }
  std::pair<size_t,size_t> StartupCount() const {
    size_t available=0,selected=0;
    if(!fullBackup && setupIncludesLinks)for(size_t i=0;i<clients.size();++i)
      for(size_t j=0;j<clients[i].links.size();++j)if(StartupOffered(i,j)) {
        ++available;
        if(chosenStartup[i].contains(j))++selected;
      }
    return {available,selected};
  }
  void ReviewStartup(HWND dlg) {
    if(!StartupCount().first)return;
    const bool receiving=mode==Mode::Import;
    SiteReview review{clients,actions,false,chosenStartup,&skipLinks,receiving};
    // An import starts disabled. Only the recipient's explicit approval here
    // can activate suggestions, and only for the links they have reviewed.
    review.firstReview=receiving && !reviewedStartup;
    if(panel.Updates())review.updates=&matches.plans;
    const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_SETUP_REVIEW),dlg,SiteReview::Dialog,
        reinterpret_cast<LPARAM>(&review));
    if(result==-1)Warn(dlg,L"Could not review the links that open with clients.");
    if(result==IDOK) {
      chosenStartup=std::move(review.marked);
      reviewedStartup=true;
      enableStartup=StartupCount().second>0;
    }
    if(panel.Updates())RefreshRows(dlg);else SetupSummary(dlg);
  }
  void SetupSummary(HWND dlg) {
    const bool send=mode==Mode::Share;
    size_t available=0,totalLinks=0,sites=0,links=fullBackup?incomingShared.size():0,missing=0,skipped=0;
    for(size_t i=0;i<clients.size();++i)if(actions[i]!=Action::Skip) {
      if(actions[i]!=Action::Links)available+=siteCounts[i];
      totalLinks+=clients[i].links.size();
      sites+=SelectedSites(i);links+=SelectedLinks(i);
      if(!captures[i].unavailable.empty())++missing;
      skipped+=captures[i].omitted;
    }
    panel.count=Count();panel.full=fullBackup;
    const auto count=panel.count;
    const auto conflicts=panel.conflicts;
    panel.sites=fullBackup?L"Included in browser profiles":
        std::format(L"{} site{}  \u00b7  Bar and folders",sites,sites==1?L"":L"s");
    panel.links=std::format(L"{} link{}  \u00b7  Regular browser",links,links==1?L"":L"s");
    const auto [offered,chosen]=StartupCount();
    const bool active=enableStartup && chosen && (send || reviewedStartup);
    if(fullBackup)panel.startup=L"Saved profile settings";
    else if(!offered)panel.startup=!setupIncludesLinks?L"Include links first":
        send?L"No links selected":L"None suggested";
    else if(active)panel.startup=std::format(L"{} link{}  \u00b7  Regular browser",chosen,chosen==1?L"":L"s");
    else if(send)panel.startup=L"Choose links to suggest";
    else panel.startup=std::format(L"{} suggested  \u00b7  Off",offered);
    CheckDlgButton(dlg,IDC_MOVE_START_LINKS,(fullBackup || active)?BST_CHECKED:BST_UNCHECKED);
    Label(dlg,IDC_MOVE_START_LINKS,L"Open with client, "+panel.startup);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_START_LINKS),offered>0);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_REVIEW_START),offered>0);
    Label(dlg,IDC_MOVE_HEAD,send?L"Choose what to include for the clients you checked in Manage clients.":
         L"Choose the clients, bookmarks and links to add to this PC.");
    Label(dlg,IDC_MOVE_ITEMS,fullBackup?L"Backup contents":send?L"Setup contents":L"What will be added");
    Label(dlg,IDC_MOVE_TAG,send?(fullBackup?L".7z":L".ctsetup"):tag);
    Label(dlg,IDC_MOVE_DETAILS,std::format(L"{} new    {} already here",clients.size()-conflicts,conflicts));
    Label(dlg,IDC_MOVE_TOTAL,std::format(L"{} of {} client{} selected",count,clients.size(),clients.size()==1?L"":L"s"));
    Label(dlg,IDC_MOVE_CONTENTS,std::format(L"{} clients. {}",count,fullBackup?
          L"Browser profiles, Notes, cookies and saved sessions included.":
          L"Names, icons and browser choices. No profiles, Notes or sign-ins."));
    panel.hint=fullBackup?
          L"Close client browsers first. You may need to sign in again on another PC.":
          offered?(send?L"Your teammate chooses which links open with each client in their regular browser.":
                        L"Approved links open in your regular browser with their client. Nothing opens now."):
          send?L"Your teammate can add new clients or import links for existing clients.":
          L"Bookmarks keep their folders. Sign in the first time you open each client.";
    panel.Hint(dlg);
    Label(dlg,IDC_MOVE_SUMMARY,fullBackup?L"Open the saved file with Restore backup in Manage clients.":
          send?L"Send to a trusted teammate. They choose Import setup and sign in on first use.":
          offered?L"Sign in on first use. You can change what opens in Manage clients.":
          L"For a full profile backup (.7z), use Restore backup in Manage clients.");
    Label(dlg,IDC_MOVE_NOTICE,fullBackup?L"Keep this backup private":send?L"Review sites before sharing":L"Existing clients are protected");
    Label(dlg,IDC_MOVE_NOTICE_TEXT,fullBackup?L"This backup is unencrypted.":
          !send?(conflicts?std::format(L"{} existing client{} will be skipped.",conflicts,conflicts==1?L"":L"s"):
             std::wstring(L"Only new clients are added.")):
          L"Check addresses for private details.");
    if(send && !fullBackup && setupIncludesSites && (missing || skipped)) {
      Label(dlg,IDC_MOVE_NOTICE,missing?L"Some bookmarks could not be read":L"Only web addresses are included");
      Label(dlg,IDC_MOVE_NOTICE_TEXT,missing?L"Close client browsers and try again.":
          std::format(L"{} unsupported address{} skipped.",skipped,skipped==1?L"":L"es"));
    }
    Label(dlg,IDC_MOVE_FAVORITES,L"Favorites && bookmarks, "+panel.sites);
    Label(dlg,IDC_MOVE_SCOPE,L"ctSpaces links, "+panel.links);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_FAVORITES),!fullBackup && (available || missing || skipped));
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_REVIEW_FAVORITES),!fullBackup && setupIncludesSites && available);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_SCOPE),!fullBackup && totalLinks);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_REVIEW),fullBackup?links>0:(setupIncludesLinks && totalLinks>0));
    Label(dlg,IDOK,fullBackup?L"Save backup...":send?L"Save setup...":std::format(L"Add {} client{}",count,count==1?L"":L"s"));
    EnableWindow(GetDlgItem(dlg,IDOK),count>0);
    if(panel.hasMatches && !panel.Updates()) {
      Label(dlg,IDC_MOVE_HEAD,panel.mixed?L"Add missing clients. Choose Add + update to include links for existing clients too.":
            L"Add new clients or choose Links only for clients you already have.");
      Label(dlg,IDC_MOVE_SUMMARY,conflicts==clients.size()?
            L"All clients are already here. Choose Links only to review their links.":
            std::format(L"{} new   \u00b7   {} already here. Add + update includes both groups.",clients.size()-conflicts,conflicts));
    }
    if(panel.LinksOnly()) {
      const auto delta=Changes();
      const bool selectable=matches.eligible>0;
      panel.links=std::format(L"{} new  \u00b7  {} saved",delta.links,links-delta.links);
      panel.hint=offered?
          L"Use Open with client to review automatic links. They open in your regular browser. Nothing opens during import.":
          L"Saved links open in your regular browser. Your existing links and startup choices stay in place.";
      const bool blocked=std::ranges::any_of(matches.problems,[](const auto &s){return !s.empty();});
      if(!selectable)panel.hint=blocked?L"Check the unavailable clients in Manage clients and try again.":
          L"Links already on this PC are kept. Archived clients and clients without links are skipped.";
      Label(dlg,IDC_MOVE_HEAD,L"Add links to existing clients. No clients will be added or replaced.");
      Label(dlg,IDC_MOVE_ITEMS,L"Link updates");
      Label(dlg,IDC_MOVE_CONTENTS,std::format(L"{} existing clients. Profiles, Notes and bookmarks stay unchanged.",count));
      Label(dlg,IDC_MOVE_SUMMARY,!selectable?(blocked?L"Select an unavailable client to see why.":L"No link updates needed for these clients."):
          !count?L"Check an existing client to include its links.":
          !setupIncludesLinks?L"Check ctSpaces links to include the links in this setup.":
          !delta.Changed() && offered?L"Links already saved. Review Open with client to enable automatic opening.":
          !delta.Changed()?L"No new links selected. Choose Review to check your selection.":
          !delta.opening?std::format(L"{} link{} to add. Your startup choices stay the same.",delta.links,delta.links==1?L"":L"s"):
          std::format(L"{} new link{}   \u00b7   {} more to open automatically",delta.links,delta.links==1?L"":L"s",delta.opening));
      Label(dlg,IDC_MOVE_NOTICE,L"Your existing links stay");
      Label(dlg,IDC_MOVE_NOTICE_TEXT,L"Matching addresses are reused.");
      Label(dlg,IDC_MOVE_SCOPE,L"ctSpaces links, "+panel.links);
      Label(dlg,IDOK,L"Update links");
      EnableWindow(GetDlgItem(dlg,IDOK),delta.Changed());
      panel.Hint(dlg);
    }
    if(panel.Combined()) {
      panel.adding=0;panel.updating=0;
      size_t freshLinks=0;
      for(size_t i=0;i<actions.size();++i) {
        if(actions[i]==Action::Add) {
          ++panel.adding;freshLinks+=SelectedLinks(i);
        } else if(ChangeCount(i).Changed())++panel.updating;
      }
      const auto newLinks=freshLinks+Changes().links;
      panel.sites=std::format(L"{} site{}  \u00b7  New clients only",sites,sites==1?L"":L"s");
      panel.links=std::format(L"{} to add  \u00b7  {} saved",newLinks,links-newLinks);
      panel.hint=offered?
          L"Review Open with client for both groups. Approved links open in your regular browser. Nothing opens now.":
          L"Saved links use your regular browser. Existing links and startup choices stay in place.";
      Label(dlg,IDC_MOVE_HEAD,L"Add missing clients and update links for existing clients in one import.");
      Label(dlg,IDC_MOVE_ITEMS,L"Import summary");
      Label(dlg,IDC_MOVE_CONTENTS,std::format(L"{} clients to add. {} to update with links only.",panel.adding,panel.updating));
      Label(dlg,IDC_MOVE_FAVORITES,L"Favorites && bookmarks, "+panel.sites);
      Label(dlg,IDC_MOVE_SCOPE,L"ctSpaces links, "+panel.links);
      const auto summary=std::format(L"{} to add   \u00b7   {} to update   \u00b7   {} automatic link{}",
                            panel.adding,panel.updating,active?chosen:0,active && chosen==1?L"":L"s");
      Label(dlg,IDC_MOVE_SUMMARY,!count?L"Check the clients you want to import.":
            !panel.adding && !panel.updating?(offered?L"Review Open with client to enable links already saved.":
                L"No changes selected. Check clients and links to include."):summary);
      Label(dlg,IDC_MOVE_NOTICE,L"Existing profiles stay intact");
      Label(dlg,IDC_MOVE_NOTICE_TEXT,L"Bookmarks go to new clients only.");
      if(!panel.adding && panel.updating)Label(dlg,IDOK,L"Update links");
      else if(panel.adding && !panel.updating)
        Label(dlg,IDOK,std::format(L"Add {} client{}",panel.adding,panel.adding==1?L"":L"s"));
      else Label(dlg,IDOK,L"Add + update");
      EnableWindow(GetDlgItem(dlg,IDOK),panel.adding || panel.updating);
      panel.Hint(dlg);
    }
    if(panel.mixed)InvalidateRect(GetDlgItem(dlg,IDC_MOVE_MODE_BOTH),nullptr,TRUE);
    for(int id:{IDC_MOVE_CONTENTS,IDC_MOVE_FAVORITES,IDC_MOVE_SCOPE,IDC_MOVE_START_LINKS,IDC_MOVE_MODE_MERGE,IDC_MOVE_MODE_REPLACE})
      InvalidateRect(GetDlgItem(dlg,id),nullptr,TRUE);
    InvalidateRect(dlg,&panel.notice,TRUE);
  }
  bool CheckCapture(HWND dlg) const {
    if(mode!=Mode::Share || fullBackup || !setupIncludesSites)return true;
    std::wstring detail;
    size_t missing=0,skipped=0;
    for(size_t i=0;i<clients.size();++i)if(actions[i]!=Action::Skip) {
      if(!captures[i].unavailable.empty() && ++missing<=4)
        detail+=L"\n\n"+clients[i].name+L"\n"+captures[i].unavailable;
      skipped+=captures[i].omitted;
    }
    if(!missing && !skipped)return true;
    if(missing>4)detail+=std::format(L"\n\n{} more clients affected.",missing-4);
    if(skipped)detail+=std::format(L"\n\n{} unsupported address{} skipped. Only HTTP and HTTPS bookmarks can be shared.",
                                   skipped,skipped==1?L"":L"es");
    return MessageBoxW(dlg,(L"Some bookmarks cannot be included."+detail+
         L"\n\nSave the setup without these items?").c_str(),L"Review bookmarks",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES;
  }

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
    if(panel.LinksOnly() || (panel.Combined() && existing[i])) {
      const auto counts=ChangeCount(i);
      const auto &status=matches.status[i];
      const auto text=!status.empty()?status.c_str():a==Action::Skip?L"Skip":
          counts.links?L"Add links":counts.opening?(panel.Combined()?L"Auto-open":L"Update"):
          setupIncludesLinks && !clients[i].openLinks.empty()?L"Review":L"No changes";
      Cell(list,row,1,L"");Cell(list,row,2,text);
      Cell(list,row,3,!panel.Combined() && status.empty()?std::to_wstring(counts.links):L"\u2014");
      Cell(list,row,4,a==Action::Links?std::to_wstring(panel.Combined()?counts.links:counts.opening):L"\u2014");
      if(panel.Combined())Cell(list,row,5,a==Action::Links?std::to_wstring(counts.opening):L"\u2014");
      ListView_SetCheckState(list,row,a==Action::Links);
      return;
    }
    if(panel.Combined()) {
      const bool take=a==Action::Add;
      size_t opening=0;
      if(take && enableStartup && reviewedStartup)
        for(auto j:chosenStartup[i])if(StartupOffered(i,j))++opening;
      Cell(list,row,1,client_bookmarks::browsers[clients.at(i).browser]);
      Cell(list,row,2,take?L"Add new":L"Skip");
      Cell(list,row,3,take?std::to_wstring(SelectedSites(i)):L"\u2014");
      Cell(list,row,4,take?std::to_wstring(SelectedLinks(i)):L"\u2014");
      Cell(list,row,5,take?std::to_wstring(opening):L"\u2014");
      ListView_SetCheckState(list,row,take);
      return;
    }
    const auto label=all?(existing[i]?L"Replace client":L"Add new"):
        mode==Mode::Import && existing[i]?L"Skip existing":
        mode==Mode::Share && a==Action::Add?L"Include":
        a==Action::Skip && existing[i]?L"Keep current":Description(a);
    if(mode==Mode::Backup) {
      Cell(list,row,1,label);
      Cell(list,row,2,ShownLinks(i).empty()?L"\u2014":std::to_wstring(ShownLinks(i).size()));
    } else {
      Cell(list,row,1,client_bookmarks::browsers[clients.at(i).browser]);
      Cell(list,row,2,label);
      Cell(list,row,3,fullBackup?L"All":std::to_wstring(SelectedSites(i)));
      Cell(list,row,4,std::to_wstring(SelectedLinks(i)));
      ListView_SetCheckState(list,row,a!=Action::Skip);
    }
  }
  void Select(HWND dlg,int row) {
    if(row<0 || static_cast<size_t>(row)>=clients.size())return;
    current=row;
    if(panel.Updates()) {
      if(!matches.problems[row].empty())Label(dlg,IDC_MOVE_SUMMARY,matches.problems[row]);
      else SetupSummary(dlg);
      return;
    }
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
    if(mode!=Mode::Backup){SetupSummary(dlg);return;}
    const size_t count=Count(),availableLinks=LinkCount();
    const size_t conflicts=std::count_if(existing.begin(),existing.end(),[](const auto &e){return e.has_value();});
    const size_t links=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED?availableLinks:availableLinks-incomingShared.size();
    const size_t replacements=std::count(actions.begin(),actions.end(),Action::Replace);
    const size_t copies=std::count(actions.begin(),actions.end(),Action::Copy);
    Label(dlg,IDC_MOVE_HEAD,std::format(L"{} in this backup    \u00B7    {} already on this PC",clients.size(),conflicts));
    Label(dlg,IDC_MOVE_ITEMS,L"Backup contents");
    Label(dlg,IDC_MOVE_CONTENTS,std::format(L"{} selected\r\nProfiles, Notes and icons\r\n{} saved link{}",count,links,links==1?L"":L"s"));
    Label(dlg,IDC_MOVE_SUMMARY,all?L"Replaces the entire collection, including clients absent from this backup.":
            std::format(L"{} to add    \u00B7    {} to replace    \u00B7    {} to keep both\r\n{} will be skipped. Other clients stay in place.",
                        count-replacements-copies,replacements,copies,clients.size()-count));
    Label(dlg,IDC_MOVE_HINT,all?L"Your current collection moves to a recovery folder first. Existing all-client links take priority.":
               L"Change individual matches on the left. Replaced clients move to recovery. Existing all-client links take priority.");
    Label(dlg,IDOK,all?L"Replace all":std::format(L"Restore {}",count));
    EnableWindow(GetDlgItem(dlg,IDOK),count>0);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_REVIEW),links>0);
    EnableWindow(GetDlgItem(dlg,IDC_MOVE_SCOPE),!incomingShared.empty());
    Show(dlg,IDC_MOVE_SCOPE,!incomingShared.empty());
    Show(dlg,IDC_MOVE_ACTION,!all);Show(dlg,IDC_MOVE_ACTION_LABEL,!all);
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
    if(backup)SetWindowTheme(GetDlgItem(dlg,IDC_MOVE_ACTION),g_bThemeIsDark?L"DarkMode_CFD":L"Explorer",nullptr);
    ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_INFOTIP|(backup?0:LVS_EX_CHECKBOXES));
    RECT area{};GetClientRect(list,&area);const UINT dpi=GetDpiForWindow(dlg);
    if(backup) {
      Column(list,0,L"Client",(std::max)(100,MulDiv(area.right,96,dpi)-205));
      Column(list,1,L"Action",126);Column(list,2,L"Links",54);
    } else {
      Column(list,0,L"Client",240);Column(list,1,L"Browser",90);Column(list,2,L"Action",110);
      Column(list,3,L"Bookmarks",90);Column(list,4,L"Links",57);
      captures.resize(clients.size());skipSites.resize(clients.size());skipLinks.resize(clients.size());
      chosenStartup.resize(clients.size());
      for(size_t i=0;i<clients.size();++i) {
        siteCounts.push_back(client_bookmarks::Count(clients[i].bookmarks));
        if(send && !clients[i].openLinks.empty()) {
          chosenStartup[i]=clients[i].openLinks;
          enableStartup=true;
        }
      }
    }
    ThemeList(list);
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
    if(!backup) {
      CheckDlgButton(dlg,IDC_MOVE_FAVORITES,BST_CHECKED);
      panel.conflicts=std::count_if(existing.begin(),existing.end(),[](const auto &e){return e.has_value();});
      if(mode==Mode::Import) {
        for(size_t i=0;i<clients.size();++i)
          if(existing[i] && !clients[i].links.empty()){panel.hasMatches=true;break;}
        if(panel.hasMatches) {
          panel.mixed=panel.conflicts<clients.size();
          if(panel.mixed)Column(list,5,L"To open",0);
          Label(dlg,IDC_MOVE_MODE_MERGE,L"Add new clients");
          Label(dlg,IDC_MOVE_MODE_REPLACE,L"Links only");
        }
      }
      panel.Init(dlg,style,send);
    }
    loading=false;
    ListView_SetItemState(list,0,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
    Select(dlg,0);Summary(dlg);
    // When there is nothing to add, start on the link preview.
    // Only the Update links button can commit these changes.
    if(panel.hasMatches && panel.conflicts==clients.size())ChooseImport(dlg,ImportMode::Links);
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
    if(mode==Mode::Import && panel.hasMatches) {
      if((IsDlgButtonChecked(dlg,IDC_MOVE_MODE_MERGE)==BST_CHECKED)!=(!panel.Updates()) ||
         (IsDlgButtonChecked(dlg,IDC_MOVE_MODE_REPLACE)==BST_CHECKED)!=panel.LinksOnly() ||
         (IsDlgButtonChecked(dlg,IDC_MOVE_MODE_BOTH)==BST_CHECKED)!=panel.Combined())return false;
      if(panel.LinksOnly() && setupIncludesSites)return false;
      if(panel.Combined() && !panel.mixed)return false;
    }
    if(mode==Mode::Share) {
      const bool selectedFull=IsDlgButtonChecked(dlg,IDC_MOVE_MODE_REPLACE)==BST_CHECKED;
      if(fullBackup!=selectedFull || (IsDlgButtonChecked(dlg,IDC_MOVE_MODE_MERGE)==BST_CHECKED)==selectedFull)
        return false;
    }
    include=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED;
    if(mode!=Mode::Backup) {
      if(include!=(fullBackup || setupIncludesLinks) ||
         (IsDlgButtonChecked(dlg,IDC_MOVE_FAVORITES)==BST_CHECKED)!=(fullBackup || setupIncludesSites))return false;
      if(!CheckCapture(dlg))return false;
      if(mode==Mode::Share && !fullBackup && include && !reviewed && LinkCount() && !ReviewSites(dlg,false))return false;
      const bool apply=enableStartup && StartupCount().second && (mode==Mode::Share || reviewedStartup);
      if((IsDlgButtonChecked(dlg,IDC_MOVE_START_LINKS)==BST_CHECKED)!=(fullBackup || apply))return false;
      if(apply && mode==Mode::Import)consent=client_setup::StartupConsent::Reviewed;
      Package selected;
      for(size_t i=0;i<clients.size();++i)if(actions[i]!=Action::Skip){
        auto &c=clients[i];
        if(mode==Mode::Import && existing[i]) {
          if(!panel.Updates() || actions[i]!=Action::Links || !matches.status.at(i).empty())return false;
          continue;
        }
        if(mode==Mode::Import && (panel.LinksOnly() || actions[i]!=Action::Add))return false;
        if(!fullBackup && SelectedLinks(i)>client_links::maxLinks) {
          Warn(dlg,L"Select up to 40 ctSpaces links for "+c.name+L" in Review links.");return false;
        }
      }
      for(size_t i=0;i<clients.size();++i)if(actions[i]==Action::Add) {
        auto &c=clients[i];
        if(!fullBackup) {
          const std::set<size_t> none;
          client_setup::FilterLinks(c,include,skipLinks[i],apply?chosenStartup[i]:none);
          if(!setupIncludesSites)c.bookmarks.clear();
          else if(!skipSites[i].empty())c.bookmarks=client_bookmarks::Filter(c.bookmarks,
              [&](const auto &,size_t j){return !skipSites[i].contains(j);});
        }
        selected.push_back(std::move(c));
      }
      if(mode==Mode::Import) {
        // Only missing names may reach the setup staging and promotion path.
        if(selected.empty() && !Changes().Changed())return false;
        additions=std::move(selected);
      } else clients=std::move(selected);
      return true;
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
      auto *s=reinterpret_cast<Preview*>(GetWindowLongPtrW(dlg,DWLP_USER));
      if(s && s->mode!=Mode::Backup) {
        if(auto drawn=s->panel.Paint(dlg,msg,wp,lp))return *drawn;
        if(!s->loading && msg==WM_SIZE && wp!=SIZE_MINIMIZED){s->panel.Layout(dlg,s->style);return TRUE;}
        if(msg==WM_GETMINMAXINFO && lp) {
          const auto dpi=GetDpiForWindow(dlg);
          reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={ScaleByDpi(709,dpi),ScaleByDpi(457,dpi)};return TRUE;
        }
        if(msg==WM_DPICHANGED && lp) {
          const auto &r=*reinterpret_cast<const RECT*>(lp);
          SetWindowPos(dlg,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
          s->panel.Layout(dlg,s->style);return TRUE;
        }
      }
      if(msg==WM_NOTIFY)if(auto drawn=PaintList(dlg,lp))return *drawn;
      if(auto themed=HandleCleanupDialogTheme(dlg,msg,wp,lp))return *themed;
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
            s->actions[row]=checked?s->CheckedAction(row):Action::Skip;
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
      if(s->mode!=Mode::Backup && id==IDC_MOVE_BACK){s->back=true;EndDialog(dlg,IDCANCEL);return TRUE;}
      if(s->mode==Mode::Import && (id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE || id==IDC_MOVE_MODE_BOTH)) {
        if(HIWORD(wp)==BN_CLICKED)
          s->ChooseImport(dlg,id==IDC_MOVE_MODE_BOTH?ImportMode::Both:
              id==IDC_MOVE_MODE_REPLACE?ImportMode::Links:ImportMode::Add);
        return TRUE;
      }
      if(s->panel.LinksOnly() && (id==IDC_MOVE_FAVORITES || id==IDC_MOVE_REVIEW_FAVORITES))return TRUE;
      if(s->mode!=Mode::Backup && !s->fullBackup) {
        if(id==IDC_MOVE_START_LINKS || id==IDC_MOVE_REVIEW_START) {
          if(id==IDC_MOVE_START_LINKS && IsDlgButtonChecked(dlg,id)!=BST_CHECKED) {
            s->enableStartup=false;
            if(s->panel.Updates())s->RefreshRows(dlg);else s->SetupSummary(dlg);
          } else s->ReviewStartup(dlg);
          return TRUE;
        }
        if(id==IDC_MOVE_SCOPE || id==IDC_MOVE_FAVORITES) {
          if(id==IDC_MOVE_SCOPE) {
            s->setupIncludesLinks=IsDlgButtonChecked(dlg,id)==BST_CHECKED;s->reviewed=false;
            if(!s->setupIncludesLinks && s->mode==Mode::Import)s->enableStartup=false;
          } else s->setupIncludesSites=IsDlgButtonChecked(dlg,id)==BST_CHECKED;
          s->RefreshRows(dlg);return TRUE;
        }
        if(id==IDC_MOVE_REVIEW || id==IDC_MOVE_REVIEW_FAVORITES) {
          s->ReviewSites(dlg,id==IDC_MOVE_REVIEW_FAVORITES);return TRUE;
        }
      }
      if(id==IDC_MOVE_SCOPE){s->reviewed=false;s->Summary(dlg);return TRUE;}
      if(id==IDC_MOVE_REVIEW){s->Review(dlg,false);return TRUE;}
      if(s->mode==Mode::Share && (id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE)) {
        // Changing format must keep the exact checked clients. A backup
        // always includes all links, while setup remembers the user's choice.
        if(!s->fullBackup)s->setupIncludesLinks=IsDlgButtonChecked(dlg,IDC_MOVE_SCOPE)==BST_CHECKED;
        s->fullBackup=id==IDC_MOVE_MODE_REPLACE;
        CheckRadioButton(dlg,IDC_MOVE_MODE_MERGE,IDC_MOVE_MODE_REPLACE,id);
        CheckDlgButton(dlg,IDC_MOVE_SCOPE,(s->fullBackup || s->setupIncludesLinks)?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(dlg,IDC_MOVE_FAVORITES,(s->fullBackup || s->setupIncludesSites)?BST_CHECKED:BST_UNCHECKED);
        s->loading=true;
        for(int i=0;i<static_cast<int>(s->actions.size());++i)s->UpdateRow(dlg,i);
        s->loading=false;
        s->reviewed=false;s->Summary(dlg);return TRUE;
      }
      if(id==IDC_MOVE_MODE_MERGE || id==IDC_MOVE_MODE_REPLACE || id==IDC_MOVE_ALL || id==IDC_MOVE_NONE) {
        s->all=s->mode==Mode::Backup && id==IDC_MOVE_MODE_REPLACE;
        s->loading=true;
        for(int i=0;i<static_cast<int>(s->actions.size());++i){
          if(s->mode!=Mode::Backup)s->actions[i]=id==IDC_MOVE_ALL?s->CheckedAction(i):Action::Skip;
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
    const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(mode==Mode::Backup?IDD_TRANSFER:IDD_SETUP_TRANSFER),owner,Dialog,reinterpret_cast<LPARAM>(this));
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
// Validate every checked link destination before any new client is promoted.
// Existing client folders never enter the restore plan, even in a mixed setup.
struct LinkUpdates {
  size_t changed=0;
  client_link_import::Counts total,written;
  std::wstring name;

  bool Run(const Preview &s,client_link_import::Phase phase,std::wstring &why) {
    using namespace client_link_import;
    const auto live=g_sDataDir/L"Sites";
    name.clear();written={};
    if(!s.Changes().Changed())return true;
    if(s.mode!=Mode::Import || !s.panel.Updates() || !s.setupIncludesLinks)return Changed(why);
    if(!CheckShared(s.matches.shared,why))return false;
    for(size_t i=0;i<s.clients.size();++i) {
      if(!s.ChangeCount(i).Changed())continue;
      const auto &client=s.clients[i];
      name=client.name;
      fs::path folder;
      if(!CanTransfer() || s.actions[i]!=Action::Links || !s.existing[i] || IsClientArchived(name) ||
         !TryGetSafeClientProfilePath(name,folder) || folder!=live/name ||
         !client_links::Same(*s.existing[i],s.matches.plans[i].folder))return Changed(why);
      if(!Apply(live,s.matches.shared,client,s.matches.plans[i],s.SelectionFor(i),phase,written,why))return false;
      if(written.Changed()) {
        ++changed;total.links+=written.links;total.opening+=written.opening;
        written={};
      }
    }
    name.clear();
    return true;
  }

  void WarnStopped(size_t added,const std::wstring &why) const {
    std::wstring detail;
    if(added)detail=std::format(L"Added {} new client{} before link updates stopped.\n",added,added==1?L"":L"s");
    if(!changed && !written.Changed())
      detail+=added?L"No existing clients were changed.":L"No links or startup choices were changed.";
    else {
      detail+=std::format(L"{} client{} updated before the import stopped.",changed,changed==1?L"":L"s");
      if(written.links && !written.opening)
        detail+=L"\nThe last client's new links were saved for manual use only.";
      RefreshClientLinks();
    }
    if(added || changed || written.Changed())detail+=L"\nReopen this setup to review remaining links.";
    Warn(g_hGui,detail+L"\n\n"+(name.empty()?L"":name+L"\n")+why);
  }
  std::wstring Summary() const {
    auto notice=std::format(L"Updated links for {} client{}.\n\n{} new link{} saved.",changed,changed==1?L"":L"s",
                            total.links,total.links==1?L"":L"s");
    if(total.opening)
      notice+=std::format(L"\n{} additional link{} will open in your regular browser with the selected clients.",
                          total.opening,total.opening==1?L"":L"s");
    notice+=L"\n\nProfiles, bookmarks, Notes and existing startup choices were left in place.";
    return notice;
  }
};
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
static void ShareSetup(const std::vector<std::wstring> &selected,bool *back) {
  using namespace transfer_ui;
  if(!CanTransfer() || selected.empty())return;
  try {
    Preview s;s.mode=Mode::Share;
    std::wstring why;client_links::Snapshot shared;
    if(!client_links::Load(g_sDataDir,shared,why,true)){Warn(g_hGui,why);return;}
    s.incomingShared=shared.links;
    size_t remaining=client_links::maxSetup;
    for(const auto &name:selected) {
      client_links::Snapshot local;
      fs::path root;
      if(!TryGetSafeClientProfilePath(name,root) || !client_links::Load(root,local,why)){
        Warn(g_hGui,name+L"\n"+why);return;
      }
      Client c{name,client_setup::Browser(root,static_cast<unsigned>(g_selectedBrowser)),CapturePixels(name,root)};
      auto menu=client_links::ForClient(local.links,shared.links);
      client_workspace::Record saved;
      if(client_workspace::Load(local,saved,why) && !saved.original.empty()) {
        const auto resolved=client_workspace::Resolve(saved,menu);
        if(!resolved.needsReview)c.openLinks.insert(resolved.rows.begin(),resolved.rows.end());
      }
      // Stale or unreadable launch settings must never suggest a replacement.
      // All valid saved links still remain available for explicit selection.
      why.clear();
      for(auto &item:menu) {
        item.link.primary=c.links.empty();
        c.links.push_back(std::move(item.link));
      }
      s.captures.emplace_back();
      CaptureBookmarks(root,c,s.captures.back(),remaining);
      BY_HANDLE_FILE_INFORMATION after{};
      if(!client_links::DirectoryIdentity(root,after) || !client_links::Same(local.parent,after)) {
        Warn(g_hGui,L"The selected client changed. Reopen Manage clients.");return;
      }
      s.profileLinks.push_back(std::move(local.links));
      s.clients.push_back(std::move(c));
    }
    if(!s.ShowDialog(g_hGui) || !CanTransfer()){if(back)*back=s.back;return;}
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
static void ImportSetup(bool *back) {
  using namespace transfer_ui;
  using client_link_import::Phase;
  if(!CanTransfer())return;
  fs::path temp,recovery;
  LinkUpdates updates;
  size_t added=0;
  try {
    const auto path=PickSetup(g_hGui,false);if(!path)return;
    Preview s;s.mode=Mode::Import;s.tag=path->filename().wstring();
    std::wstring why;
    if(!client_setup::Read(*path,s.clients,why)){Warn(g_hGui,why);return;}
    if(!s.ShowDialog(g_hGui) || !CanTransfer()){if(back)*back=s.back;return;}
    const auto live=g_sDataDir/L"Sites";
    std::vector<CtBackup::RestoreChoice> add;
    ActivityInitNames newNames;
    size_t newOpening=0;
    for(const auto &c:s.additions) {
      if(!CtBackup::Detail::IsNewClientTargetPathWithinLegacyBudget(live,c.name)){
        Warn(g_hGui,L"The name is too long for a new client on this PC.\n\n"+c.name);return;
      }
      add.push_back({c.name,c.name}); // Setup imports never supply replacement identities.
      newNames.insert(c.name);
      newOpening+=c.openLinks.size();
    }
    if(!updates.Run(s,Phase::Check,why)){updates.WarnStopped(0,why);return;}
    std::wstring details;
    if(!add.empty()) {
      std::optional<ScopedKernelHandle> reserved;
      auto check=PrepareRestoreFolders(temp,recovery,reserved);
      if(!check.ok()){Warn(g_hGui,check.details);return;}
      if(!reserved || !*reserved){Warn(g_hGui,L"Could not reserve the setup directory.");return;}
      CtBackup::StagedRestore stage;
      if(!client_setup::Stage(temp,s.additions,stage,why,s.consent)){
        RemoveEmptyRestoreReservation(temp,reserved->get());
        Warn(g_hGui,why+L"\n\nSetup staging location\n"+temp.wstring());return;
      }
      reserved.reset();
      // Staging can take time. Refuse a stale selection before installing
      // any new folders. The merge also checks that new targets are absent.
      if(!updates.Run(s,Phase::Check,why)) {
        auto discard=CtBackup::DiscardStagedRestore(stage);
        if(!discard.ok())why+=L"\n\n"+discard.details;
        updates.WarnStopped(0,why);return;
      }
      auto result=CtBackup::MergeStagedRestore(stage,live,recovery,add);
      if(!result.ok()) {
        auto discard=CtBackup::DiscardStagedRestore(stage);
        Warn(g_hGui,result.details+(discard.ok()?std::wstring():L"\n\n"+discard.details));return;
      }
      added=add.size();details=std::move(result.details);
      UpdateClientsComboBox(&newNames);UpdatePinButtonState();
      SelectPinnedClient(s.additions.front().name);
    }
    // A failed promotion never publishes link updates. After promotion a
    // late save failure reports exactly what was completed for safe retry.
    if(!updates.Run(s,Phase::Save,why)){updates.WarnStopped(added,why);return;}
    if(updates.changed)RefreshClientLinks();
    std::wstring notice;
    if(added) {
      notice=std::format(L"Added {} client{}.",added,added==1?L"":L"s");
      if(!updates.changed)notice+=L" Existing clients were left in place.";
      else notice+=std::format(L"\nUpdated links for {} existing client{}.",updates.changed,updates.changed==1?L"":L"s");
      notice+=L"\n\nSign in when you first open each new client.";
      if(newOpening || updates.total.opening)
        notice+=L"\n\nApproved links will open in your regular browser when you open their client.";
      if(updates.changed)notice+=L"\nExisting profiles, Notes and bookmarks were left in place.";
    } else notice=updates.Summary();
    if(!details.empty())notice+=L"\n\n"+details;
    MessageBoxW(g_hGui,notice.c_str(),L"Import setup",MB_OK|MB_ICONINFORMATION);
  } catch(...) {
    if(added || updates.changed || updates.written.Changed())
      updates.WarnStopped(added,L"Review the saved links in Manage clients.");
    else Warn(g_hGui,L"Import stopped. Review the client list and any retained staging files.\n"+temp.wstring());
  }
}
