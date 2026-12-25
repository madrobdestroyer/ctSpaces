// Included at the end of ctSpaces.cpp so launcher links and Notes use the
// same work-browser selector, path checks and external-only dispatch.
static std::wstring LinkDescription(const client_links::Item &item);
namespace client_links_ui {
using namespace client_links;
inline constexpr const wchar_t *iconNames[]={L"Link",L"Windows",L"Ticket",L"Book",L"Server",L"Globe"};
// Segoe MDL2 Assets is supplied with Windows 10 and 11.
inline constexpr wchar_t glyphs[]={0xE71B,0xE782,0xE8F2,0xE82D,0xE950,0xE774};
static void Glyph(HDC dc,RECT box,wchar_t glyph,COLORREF ink,int size) {
  if(glyph==glyphs[static_cast<size_t>(Icon::Ticket)]) {
    // The stock MDL2 icon is a message bubble. Draw the ticket with the
    // same notches and line weight at every scale and in both themes.
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform((box.left+box.right-size)*0.5f,(box.top+box.bottom-size)*0.5f);
    g.ScaleTransform(size/20.0f,size/20.0f);
    Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(ink),GetGValue(ink),GetBValue(ink)),1.7f);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::GraphicsPath path;
    path.AddLine(1,4,19,4);
    path.AddLine(19,4,19,8);
    path.AddBezier(19,8,16,8,16,12,19,12);
    path.AddLine(19,12,19,16);
    path.AddLine(19,16,1,16);
    path.AddLine(1,16,1,12);
    path.AddBezier(1,12,4,12,4,8,1,8);
    path.CloseFigure();
    g.DrawPath(&pen,&path);
    return;
  }
  const int saved=SaveDC(dc);
  const HFONT font=CreateFontW(-size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe MDL2 Assets");
  if(font)SelectObject(dc,font);
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
  DrawTextW(dc,&glyph,1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
  RestoreDC(dc,saved);
  if(font)DeleteObject(font);
}
static COLORREF IconInk(Icon icon,bool primary) {
  if(primary)return g_bThemeIsDark?RGB(255,193,48):RGB(155,96,0);
  if(icon==Icon::Globe)return g_bThemeIsDark?RGB(87,218,213):RGB(0,112,110);
  if(icon==Icon::Ticket)return g_bThemeIsDark?RGB(112,201,255):RGB(0,94,158);
  return g_themeColors.crControlText;
}
static bool LinkListMessage(HWND dlg,UINT msg,LPARAM lp,int id,const std::vector<Item> *rows,bool manager) {
  if(msg==WM_MEASUREITEM && lp) {
    auto *measure=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
    if(measure->CtlType==ODT_LISTBOX && measure->CtlID==static_cast<UINT>(id)) {
      measure->itemHeight=ScaleByDpi(32,GetDpiForWindow(dlg));return true;
    }
  }
  if(msg!=WM_DRAWITEM || !lp)return false;
  auto &ds=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
  if(ds.CtlType!=ODT_LISTBOX || ds.CtlID!=static_cast<UINT>(id))return false;
  const auto saved=SaveDC(ds.hDC);
  const bool selected=ds.itemState&ODS_SELECTED;
  const auto bg=selected?BlendColor(g_themeColors.crControl,g_themeColors.crAccent,g_bThemeIsDark?53:16):
                              g_themeColors.crControl;
  auto brush=CreateSolidBrush(bg);FillRect(ds.hDC,&ds.rcItem,brush);DeleteObject(brush);
  const auto dpi=GetDpiForWindow(dlg);
  const auto px=[dpi](int x){return ScaleByDpi(x,dpi);};
  SetBkMode(ds.hDC,TRANSPARENT);
  SelectObject(ds.hDC,GetOwnerDrawFont(ds.hwndItem));
  RECT label=ds.rcItem;label.left+=px(9);label.right-=px(8);
  const auto ink=g_themeColors.crControlText;
  SetTextColor(ds.hDC,ink);
  if(rows && ds.itemID<rows->size()) {
    const auto &item=rows->at(ds.itemID);
    const bool star=manager?ds.itemID==0:item.link.primary;
    RECT icon=label;icon.right=icon.left+px(19);
    Glyph(ds.hDC,icon,star?0xE734:glyphs[static_cast<unsigned>(item.link.icon)],
          selected && !g_bThemeIsDark?ink:IconInk(item.link.icon,star),px(16));
    label.left=icon.right+px(9);
    const auto hint=manager?LinkDescription(item):(item.shared?L"All":L"");
    if(!hint.empty()) {
      RECT detail=label;
      SIZE size{};GetTextExtentPoint32W(ds.hDC,hint.c_str(),static_cast<int>(hint.size()),&size);
      detail.left=(std::max)(label.left+px(48),label.right-size.cx-px(2));
      label.right=detail.left-px(8);
      SetTextColor(ds.hDC,BlendColor(ink,bg,21));
      DrawTextW(ds.hDC,hint.c_str(),-1,&detail,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_RIGHT|DT_NOPREFIX);
    }
    SetTextColor(ds.hDC,ink);
    DrawTextW(ds.hDC,item.link.label.c_str(),-1,&label,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
  } else if(ds.itemID!=static_cast<UINT>(-1)) {
    DrawTextW(ds.hDC,L"No saved links",-1,&label,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
  }
  if((ds.itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS)DrawFocusRect(ds.hDC,&ds.rcItem);
  RestoreDC(ds.hDC,saved);return true;
}
static std::wstring Text(HWND dlg,int id) {
  HWND ctrl=GetDlgItem(dlg,id);
  std::wstring text(static_cast<size_t>(GetWindowTextLengthW(ctrl))+1,0);
  text.resize(GetWindowTextW(ctrl,text.data(),static_cast<int>(text.size())));
  return text;
}
static void Alert(HWND dlg,const std::wstring &why) {
  MessageBoxW(dlg,why.empty()?L"The links could not be read or saved safely.":why.c_str(),
              L"Client links",MB_OK|MB_ICONWARNING);
}
// The default single-line edit drops text after a newline and silently
// truncates long pastes. Keep the complete input or leave the field alone.
// A partial selection may be a URL fragment, so validate the full URI on save.
static LRESULT CALLBACK AddressEdit(HWND edit,UINT msg,WPARAM wp,LPARAM lp,
                                    UINT_PTR id,DWORD_PTR) {
  if(msg==WM_NCDESTROY)RemoveWindowSubclass(edit,AddressEdit,id);
  if(msg!=WM_PASTE)return DefSubclassProc(edit,msg,wp,lp);
  try {
    DWORD start=0,end=0;
    SendMessageW(edit,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
    const auto length=static_cast<size_t>(GetWindowTextLengthW(edit));
    const bool whole=start==0 && end==length;
    const auto text=whole?GetClipboardWebUrl():ReadClipboardAddressText();
    if(!text || (whole && !ValidUrl(*text)) || !Clean(*text,maxUrl) ||
       end<start || end>length || length-(end-start)+text->size()>maxUrl) {
      Alert(GetParent(edit),L"Paste a single web address of up to 2,048 characters. The field was left unchanged.");
      return 0;
    }
    SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(text->c_str()));
  } catch(...) { Alert(GetParent(edit),L"The address could not be pasted."); }
  return 0;
}
static void Open(HWND owner,const std::wstring &url) {
  if(!ValidUrl(url) || !IsValidWebUrl(url)) {
    Alert(owner,L"Enter the full HTTP or HTTPS address. Do not include a username or password.");return;
  }
  const auto browser=NotesLinkBrowser();
  DispatchExternalUrl(owner,url,browser,browser?GetBrowserExecutable(*browser):fs::path{});
}
static std::wstring Current() {
  if(g_bClientSelectionRejected || !g_hClientEdit || !g_bUiEnabled)return {};
  const auto name=GetSelectedClientNameSanitized(false);
  if(name.empty() || !Equal(GetClientInputText(),name) || IsClientArchived(name) ||
     !IsExistingClientProfile(name))return {};
  return name;
}
struct Books {
  std::wstring client;
  Snapshot local,shared;
  bool LoadBoth(const std::wstring &name,std::wstring &why) {
    client=name;
    fs::path folder;
    if(name.empty() || IsClientArchived(name) || !TryGetSafeClientProfilePath(name,folder))
      return Error(why,L"Select an existing, active client first.");
    return Load(folder,local,why) && Load(g_sDataDir,shared,why,true);
  }
  std::vector<Item> Menu() const {return ForClient(local.links,shared.links);}
  bool Unchanged(const Books &b) const {
    return Equal(b.client,client) && b.local.bytes==local.bytes && b.shared.bytes==shared.bytes &&
           Same(b.local.parent,local.parent) && Same(b.shared.parent,shared.parent);
  }
};
static Books displayed;

struct Editor : Books {
  std::vector<Item> rows;
  int selected=-1;
  bool loading=false,dirty=false,primaryClicked=false;
  Book originalLocal,originalShared;
  HFONT title=nullptr;
  void Fill(HWND dlg,int row) {
    loading=true;selected=row;
    const bool adding=row<0;
    Item item=adding?Item{}:rows[row];
    if(adding)item.link.primary=rows.empty();
    SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_SETCURSEL,row,0);
    SetDlgItemTextW(dlg,IDC_LINK_NAME,item.link.label.c_str());
    SetDlgItemTextW(dlg,IDC_LINK_URL,item.link.url.c_str());
    SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_SETCURSEL,static_cast<WPARAM>(item.link.icon),0);
    CheckRadioButton(dlg,IDC_LINK_LOCAL,IDC_LINK_GLOBAL,item.shared?IDC_LINK_GLOBAL:IDC_LINK_LOCAL);
    CheckDlgButton(dlg,IDC_LINK_PRIMARY,item.link.primary?BST_CHECKED:BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg,IDC_LINK_REMOVE),!adding);
    primaryClicked=false;dirty=false;loading=false;
  }
  void FillList(HWND dlg) {
    rows.clear();SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_RESETCONTENT,0,0);
    for(const auto *book:{&local,&shared}) {
      for(size_t i=0;i<book->links.size();++i) {
        const auto &link=book->links[i];
        const auto label=std::wstring(link.primary?L"\u2605 ":L"")+link.label+
                         (book->shared?L"  (all)":L"");
        if(SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()))<0)
          throw std::runtime_error("Cannot list links");
        rows.push_back({link,book->shared,i});
      }
    }
    Fill(dlg,rows.empty()?-1:0);
  }
  bool Changed() const {return originalLocal!=local.links || originalShared!=shared.links;}
  bool Discard(HWND dlg) const {
    return (!dirty && !Changed()) || MessageBoxW(dlg,L"Discard unsaved link changes?",L"Configure links",
                                   MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
  }
  // Use the field contents as a draft. Navigating between links must not
  // publish partial edits, lose typed addresses or require reopening the dialog.
  bool Stage(HWND dlg) {
    if(!dirty)return true;
    const bool all=IsDlgButtonChecked(dlg,IDC_LINK_GLOBAL)==BST_CHECKED;
    const auto original=selected<0?std::optional<Item>{}:std::optional<Item>{rows.at(selected)};
    Link link{Text(dlg,IDC_LINK_NAME),Text(dlg,IDC_LINK_URL),
              static_cast<Icon>(SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_GETCURSEL,0,0)),
              IsDlgButtonChecked(dlg,IDC_LINK_PRIMARY)==BST_CHECKED};
    if(!original && link.label.empty() && link.url.empty()) {dirty=false;return true;}
    std::wstring why;
    if(!Valid({link},why) || !IsValidWebUrl(link.url)){
      Alert(dlg,why.empty()?L"Check the website address.":why);return false;
    }
    auto &dest=all?shared:local;
    auto updated=dest.links;
    const bool moves=original && original->shared!=all;
    const bool newPrimary=link.primary && (!original || !original->link.primary || moves || primaryClicked);
    if(all && newPrimary) {
      for(size_t i=0;i<local.links.size();++i) {
        if(original && !original->shared && i==original->index)continue;
        if(Equal(local.links[i].label,link.label)){
          Alert(dlg,L"A client link already uses this name. Choose another name to show the shared link first.");return false;
        }
      }
    }
    if(link.primary)for(auto &item:updated)item.primary=false;
    if(original && !moves)updated[original->index]=link;
    else updated.push_back(link);
    std::string encoded;
    if(!Encode(updated,encoded,why,all)){Alert(dlg,why);return false;}
    auto &other=all?local:shared;
    if(moves)other.links.erase(other.links.begin()+original->index);
    if(all && newPrimary)for(auto &item:other.links)item.primary=false;
    dest.links=std::move(updated);
    dirty=false;
    return true;
  }
  void Remove(HWND dlg) {
    if(selected<0)return;
    const auto &item=rows.at(selected);
    if(MessageBoxW(dlg,item.shared?L"Remove this link for all clients when you save?":
                                    L"Remove this link when you save?",L"Configure links",
                    MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    auto &book=item.shared?shared.links:local.links;
    book.erase(book.begin()+item.index);FillList(dlg);
  }
  void Navigate(HWND dlg,int next) {
    if(next>=static_cast<int>(rows.size()))return;
    if(next==selected && !dirty)return;
    const auto target=next>=0?std::optional<Item>{rows.at(next)}:std::optional<Item>{};
    if(!Stage(dlg)){
      SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_SETCURSEL,selected,0);return;
    }
    FillList(dlg);
    if(!target){Fill(dlg,-1);return;}
    for(size_t i=0;i<rows.size();++i)
      if(target->shared==rows[i].shared && Equal(target->link.label,rows[i].link.label)){
        Fill(dlg,static_cast<int>(i));break;
      }
  }
  bool Apply(HWND dlg) {
    if(!Stage(dlg))return false;
    if(!Changed()){
      if(rows.empty() && originalLocal.empty() && originalShared.empty()){
        Alert(dlg,L"Enter a name and a web address to add your first link.");return false;
      }
      return true;
    }
    // The two books are published under the same independent leases used
    // by single edits. A failed second write restores the first snapshot only
    // if nobody changed that snapshot in the meantime.
    if(originalShared!=shared.links && MessageBoxW(dlg,
        L"Apply your all-client link changes to every client on this PC?\n\n"
        L"Moving a shared link to this client removes it from the other clients. "
        L"Client-specific links with the same name take priority.",
        L"Configure links",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES){
      FillList(dlg);return false;
    }
    Books check;std::wstring why;
    if(!check.LoadBoth(client,why) || !Unchanged(check)){
      Alert(dlg,L"The client or its links changed. Close and reopen Configure links.");FillList(dlg);return false;
    }
    const bool writeLocal=originalLocal!=local.links,writeShared=originalShared!=shared.links;
    const bool sharedFirst=writeShared && shared.links.size()>originalShared.size();
    auto &a=sharedFirst?check.shared:check.local;
    auto &b=sharedFirst?check.local:check.shared;
    const auto &before=sharedFirst?originalShared:originalLocal;
    const auto &first=sharedFirst?shared.links:local.links;
    const auto &second=sharedFirst?local.links:shared.links;
    const bool changedA=sharedFirst?writeShared:writeLocal;
    if(changedA && !Save(a,first,why)){Alert(dlg,why);FillList(dlg);return false;}
    if((sharedFirst?writeLocal:writeShared) && !Save(b,second,why)){
      std::wstring detail;
      if(changedA && !Save(a,before,detail))
        why+=L"\n\nThe first list was changed. Review both saved lists.\n"+detail;
      Alert(dlg,why);FillList(dlg);return false;
    }
    return true;
  }
};
static void BrowserLabel(HWND dlg) {
  SetDlgItemTextW(dlg,IDC_LINK_BROWSER,(L"Work browser    "+NotesLinkBrowserLabel()).c_str());
}
static INT_PTR CALLBACK Dialog(HWND dlg,UINT message,WPARAM wp,LPARAM lp) {
  auto *s=reinterpret_cast<Editor *>(GetWindowLongPtrW(dlg,DWLP_USER));
  try {
    if(LinkListMessage(dlg,message,lp,IDC_LINK_LIST,s?&s->rows:nullptr,false))return TRUE;
    if(auto themed=HandleCleanupDialogTheme(dlg,message,wp,lp))return *themed;
    if(message==WM_INITDIALOG) {
      s=reinterpret_cast<Editor *>(lp);
      SetWindowLongPtrW(dlg,DWLP_USER,lp);
      ApplyCleanupDialogTheme(dlg);
      SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))));
      for(const int id:{IDC_LINK_LOCAL,IDC_LINK_GLOBAL,IDC_LINK_PRIMARY})
        SetWindowTheme(GetDlgItem(dlg,id),g_bThemeIsDark?L"DarkMode_Explorer":L"Explorer",nullptr);
      const auto dpi=GetDpiForWindow(dlg);
      SetDlgItemTextW(dlg,IDC_LINK_CLIENT,s->client.c_str());
      s->title=CreateClientFont(dpi);
      SendDlgItemMessageW(dlg,IDC_LINK_CLIENT,WM_SETFONT,reinterpret_cast<WPARAM>(s->title),TRUE);
      auto logo=GetClientIconForUi(s->client,ScaleByDpi(32,dpi));
      SendDlgItemMessageW(dlg,IDC_LINK_LOGO,STM_SETICON,reinterpret_cast<WPARAM>(
        logo?logo:LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))),0);
      SendDlgItemMessageW(dlg,IDC_LINK_NAME,EM_SETLIMITTEXT,maxLabel,0);
      SendDlgItemMessageW(dlg,IDC_LINK_URL,EM_SETLIMITTEXT,maxUrl+1,0);
      if(!SetWindowSubclass(GetDlgItem(dlg,IDC_LINK_URL),AddressEdit,1,0))
        throw std::runtime_error("Cannot initialize link editor");
      for(auto name:iconNames)SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
      SetWindowTheme(GetDlgItem(dlg,IDC_LINK_ICON),g_bThemeIsDark?L"DarkMode_CFD":L"Explorer",nullptr);
      s->originalLocal=s->local.links;s->originalShared=s->shared.links;
      BrowserLabel(dlg);s->FillList(dlg);
      SetFocus(GetDlgItem(dlg,IDC_LINK_NAME));return FALSE;
    }
    if(!s)return FALSE;
    if(message==WM_CLOSE || (message==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
      if(s->Discard(dlg))EndDialog(dlg,IDCANCEL);
      return TRUE;
    }
    if(message!=WM_COMMAND || s->loading)return FALSE;
    const auto id=LOWORD(wp);
    switch(id) {
    case IDC_LINK_TEST:Open(dlg,Text(dlg,IDC_LINK_URL));return TRUE;
    case IDC_LINK_CHANGE:NotesChooseLinkBrowser(dlg,IDC_LINK_CHANGE);BrowserLabel(dlg);return TRUE;
    case IDC_LINK_LIST:
      if(HIWORD(wp)!=LBN_SELCHANGE)return FALSE;
      [[fallthrough]];
    case IDC_LINK_ADD: {
      const int row=id==IDC_LINK_ADD?-1:static_cast<int>(SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_GETCURSEL,0,0));
      s->Navigate(dlg,row);
      if(id==IDC_LINK_ADD)SetFocus(GetDlgItem(dlg,IDC_LINK_NAME));
      return TRUE;
    }
    case IDC_LINK_PASTE: {
      HWND field=GetDlgItem(dlg,IDC_LINK_URL);
      const auto url=GetClipboardWebUrl();
      if(!url || !ValidUrl(*url)){Alert(dlg,L"Copy one complete HTTP or HTTPS address, up to 2,048 characters.");return TRUE;}
      SendMessageW(field,EM_SETSEL,0,-1);
      SendMessageW(field,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(url->c_str()));
      SetFocus(field);return TRUE;
    }
    case IDC_LINK_NAME:case IDC_LINK_URL:if(HIWORD(wp)==EN_CHANGE)s->dirty=true;break;
    case IDC_LINK_ICON:if(HIWORD(wp)==CBN_SELCHANGE)s->dirty=true;break;
    case IDC_LINK_PRIMARY:case IDC_LINK_GLOBAL:case IDC_LINK_LOCAL:
      if(HIWORD(wp)==BN_CLICKED){s->dirty=true;if(id==IDC_LINK_PRIMARY)s->primaryClicked=true;}break;
    case IDC_LINK_REMOVE:s->Remove(dlg);return TRUE;
    case IDOK:
      if(s->Apply(dlg))EndDialog(dlg,IDOK);
      return TRUE;
    }
  } catch(...) {
    Alert(dlg,L"The link editor could not complete the action. Review your saved links.");
    EndDialog(dlg,IDCANCEL);
  }
  return FALSE;
}
static void Configure(HWND owner,const std::wstring &client) {
  Editor state;std::wstring why;
  if(!state.LoadBoth(client,why)){Alert(owner,why);return;}
  const auto result=DialogBoxParamW(g_hInst,MAKEINTRESOURCEW(IDD_CLIENT_LINKS),owner,Dialog,
                                   reinterpret_cast<LPARAM>(&state));
  if(state.title)DeleteObject(state.title);
  if(result==-1)Alert(owner,L"Could not open the link editor.");
  RefreshClientLinks();
}
} // namespace client_links_ui

static void DrawClientLinkButton(HDC dc,RECT r,HWND window,COLORREF color) {
  using namespace client_links_ui;
  const UINT dpi=GetDpiForWindow(window);
  const int mid=(r.top+r.bottom)/2, x=r.right-ScaleByDpi(14,dpi);
  HPEN pen=CreatePen(PS_SOLID,(std::max)(1,ScaleByDpi(1,dpi)),color);
  const auto saved=SelectObject(dc,pen);
  MoveToEx(dc,x-ScaleByDpi(4,dpi),mid-ScaleByDpi(2,dpi),nullptr);
  LineTo(dc,x,mid+ScaleByDpi(2,dpi));LineTo(dc,x+ScaleByDpi(4,dpi),mid-ScaleByDpi(2,dpi));
  SelectObject(dc,saved);DeleteObject(pen);
  RECT icon=r;icon.left+=ScaleByDpi(9,dpi);icon.right=icon.left+ScaleByDpi(19,dpi);
  Glyph(dc,icon,glyphs[0],color,ScaleByDpi(17,dpi));
  r.left=icon.right+ScaleByDpi(8,dpi);r.right-=ScaleByDpi(26,dpi);
  wchar_t caption[64]{};GetWindowTextW(window,caption,static_cast<int>(std::size(caption)));
  const auto previous=SelectObject(dc,g_hFont?g_hFont:GetStockObject(DEFAULT_GUI_FONT));
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
  DrawTextW(dc,caption,-1,&r,DT_LEFT|DT_END_ELLIPSIS|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
  SelectObject(dc,previous);
}
static void RefreshClientLinks() {
  using namespace client_links_ui;
  if(!g_hLinkMain)return;
  try {
    const auto name=Current();
    std::wstring why;Books books;
    const bool ready=!name.empty() && books.LoadBoth(name,why);
    const auto items=ready?books.Menu():std::vector<Item>{};
    const std::wstring label=!items.empty()?items.front().link.label:
                              ready?L"Add link":L"Links";
    g_linkTip=!items.empty()?L"Choose a link for "+name+L" (opens in the work browser)":ready?L"Add a link for this client":why.empty()?L"Select a client to use links":why;
    displayed=std::move(books);
    SetWindowTextW(g_hLinkMain,label.c_str());
    if(g_hLinkTip) {
      TOOLINFOW tip{sizeof(tip)};tip.hwnd=g_hGui;tip.uId=reinterpret_cast<UINT_PTR>(g_hLinkMain);
      tip.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tip.lpszText=g_linkTip.data();
      SendMessageW(g_hLinkTip,TTM_UPDATETIPTEXTW,0,reinterpret_cast<LPARAM>(&tip));
    }
    EnableWindow(g_hLinkMain,!name.empty());
    InvalidateRect(g_hLinkMain,nullptr,TRUE);
  } catch(...) {
    EnableWindow(g_hLinkMain,FALSE);
  }
}
static std::wstring LinkDescription(const client_links::Item &item) {
  using client_links::Equal;
  std::wstring detail;
  if(Equal(item.link.label,L"ITG"))detail=L"IT Glue";
  if(Equal(item.link.label,L"Kaseya"))detail=L"KaseyaOne";
  if(Equal(item.link.label,L"AT"))detail=L"Autotask";
  if(item.shared)detail+=detail.empty()?L"All clients":L"  \u00B7  All clients";
  return detail;
}
static UINT ShowSavedLinkMenu(HWND owner,RECT anchor,const std::vector<client_links::Item> &items) {
  HMENU popup=CreatePopupMenu();
  if(!popup)return 0;
  struct CloseMenu {HMENU menu;~CloseMenu(){DestroyMenu(menu);}} close{popup};
  MENUINFO mi{sizeof(mi)};mi.fMask=MIM_BACKGROUND;mi.hbrBack=g_hbrThemeMenu;
  SetMenuInfo(popup,&mi);
  std::vector<MenuItemData> rows(items.size()+2);
  for(size_t i=0;i<items.size();++i) {
    auto &row=rows[i];
    row.text=items[i].link.label;
    row.detail=LinkDescription(items[i]);
    const auto icon=items[i].link.icon;
    row.symbol=i?client_links_ui::glyphs[static_cast<unsigned>(icon)]:0xE734;
    row.symbolColor=client_links_ui::IconInk(icon,i==0);
    if(!AppendMenuW(popup,MF_OWNERDRAW,i+1,reinterpret_cast<LPCWSTR>(&row)))return 0;
  }
  if(!items.empty()) {
    rows[items.size()].separator=true;
    AppendMenuW(popup,MF_OWNERDRAW|MF_SEPARATOR,0,reinterpret_cast<LPCWSTR>(&rows[items.size()]));
  }
  rows.back().text=L"Configure links...";
  rows.back().symbol=0xE713;
  AppendMenuW(popup,MF_OWNERDRAW,100,reinterpret_cast<LPCWSTR>(&rows.back()));
  return TrackPopupMenuEx(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,
                          anchor.left,anchor.bottom+ScaleByDpi(3,GetDpiForWindow(owner)),owner,nullptr);
}
static void HandleClientLinkCommand() {
  using namespace client_links_ui;
  try {
    if(!g_bUiEnabled || g_isLaunchInFlight.load() || g_bClientNotesBusy.load() || g_bCleanupBusy.load())return;
    // An open search list can hold capture while a popup is being created.
    // Keep the accepted text, including a keyboard-selected row.
    g_bClientListNavigated=false;
    if(g_hComboClient && SendMessageW(g_hComboClient,CB_GETDROPPEDSTATE,0,0))CloseClientList();
    const auto name=Current();
    if(name.empty())return;
    Books books;std::wstring why;
    if(!books.LoadBoth(name,why)){Alert(g_hGui,why);return;}
    if(!displayed.Unchanged(books)){RefreshClientLinks();return;}
    const auto items=books.Menu();
    UINT choice=100;
    if(!items.empty()) {
      RECT anchor{};GetWindowRect(g_hLinkMain,&anchor);
      choice=ShowSavedLinkMenu(g_hGui,anchor,items);
    }
    if(!choice || !g_bUiEnabled || !Equal(Current(),name))return;
    if(choice==100){Configure(g_hGui,name);return;}
    Books fresh;
    if(choice>items.size() || !fresh.LoadBoth(name,why) || !books.Unchanged(fresh)){
      RefreshClientLinks();Alert(g_hGui,L"These links changed. Choose the link again.");return;
    }
    Open(g_hGui,items[choice-1].link.url);
  } catch(...){Alert(g_hGui,L"The link action could not be completed.");}
}
