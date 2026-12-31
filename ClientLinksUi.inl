// Included at the end of ctSpaces.cpp so launcher links and Notes use the
// same work-browser selector, path checks and external-only dispatch.
static std::wstring LinkDescription(const client_links::Item &item);
namespace client_links_ui {
using namespace client_links;
inline constexpr const wchar_t *iconNames[]={L"Link",L"Windows",L"Ticket",L"Book",L"Server",L"Globe"};
// Segoe MDL2 Assets is supplied with Windows 10 and 11.
inline constexpr wchar_t glyphs[]={0xE71B,0xE782,0xE8F2,0xE82D,0xE950,0xE774};
static void Glyph(HDC dc,RECT box,wchar_t glyph,COLORREF ink,int size) {
  if(glyph==glyphs[static_cast<size_t>(Icon::Windows)]) {
    // This symbol is absent in some versions of Segoe MDL2 Assets.
    const int gap=max(1,size/12),pane=max(1,(size-gap)/2);
    const int left=(box.left+box.right-2*pane-gap)/2,top=(box.top+box.bottom-2*pane-gap)/2;
    const auto old=SetDCBrushColor(dc,ink);
    for(int x:{left,left+pane+gap})for(int y:{top,top+pane+gap}) {
      const RECT part{x,y,x+pane,y+pane};
      FillRect(dc,&part,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    SetDCBrushColor(dc,old);
    return;
  }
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
// Keep the native edit, list, radio and combo controls for keyboard input,
// screen readers and paste validation. Only their appearance changes here.
namespace editor_view {
static RECT Area(HWND dlg,int left,int top,int right,int bottom) {
  RECT area{left,top,right,bottom};
  MapDialogRect(dlg,&area);
  return area;
}
static COLORREF NoticeColor() {
  return BlendColor(g_themeColors.crWindow,IconInk(Icon::Globe,false),g_bThemeIsDark?8:6);
}
static void Label(HDC dc,RECT area,const wchar_t *text,HFONT font,COLORREF color,UINT align=DT_LEFT) {
  if(area.right<=area.left)return;
  const auto old=font?SelectObject(dc,font):nullptr;
  SetBkMode(dc,TRANSPARENT);
  SetTextColor(dc,color);
  DrawTextW(dc,text,-1,&area,align|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
  if(old)SelectObject(dc,old);
}
static void Fill(HDC dc,const RECT &area,COLORREF color) {
  const auto old=SetDCBrushColor(dc,color);
  FillRect(dc,&area,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
  SetDCBrushColor(dc,old);
}
static COLORREF Border(bool active) {
  return active?BlendColor(g_themeColors.crAccent,g_themeColors.crWindowText,34):
                BlendColor(g_themeColors.crControlBorder,g_themeColors.crWindowText,10);
}
// The editors and manager share the same grouped fields and browser notice.
// Keep native controls for keyboard navigation, accessibility and hit testing.
static void DrawPage(HWND dlg,HDC dc,const RECT &notice) {
  RECT page{};GetClientRect(dlg,&page);
  FillRect(dc,&page,g_hbrThemeWindow);
  if(IsRectEmpty(&notice))return;
  const COLORREF bg=NoticeColor();
  DrawRoundedRect(dc,notice,bg,BlendColor(bg,IconInk(Icon::Globe,false),23),
                  ScaleByDpi(9,GetDpiForWindow(dlg)));
}
static void Frame(HWND dlg,HDC dc,int id,const RECT &area) {
  DrawRoundedRect(dc,area,g_themeColors.crControl,Border(GetFocus()==GetDlgItem(dlg,id)),
                  ScaleByDpi(7,GetDpiForWindow(dlg)));
}
static void Backdrop(HWND dlg,HDC dc) {
  DrawPage(dlg,dc,Area(dlg,14,183,448,217));
  Frame(dlg,dc,IDC_LINK_LIST,Area(dlg,14,60,149,153));
  Frame(dlg,dc,IDC_LINK_NAME,Area(dlg,168,60,342,79));
  Frame(dlg,dc,IDC_LINK_URL,Area(dlg,168,102,387,121));
}
static std::optional<INT_PTR> CommonMessage(HWND dlg,UINT message,WPARAM wp,LPARAM lp) {
  if(message==WM_DRAWITEM && lp) {
    const auto &ds=*reinterpret_cast<const DRAWITEMSTRUCT *>(lp);
    if(wp==IDC_LINK_RULE) {
      RECT line=ds.rcItem;line.bottom=line.top+ScaleByDpi(1,GetDpiForWindow(dlg));
      FillRect(ds.hDC,&ds.rcItem,g_hbrThemeWindow);
      FillRect(ds.hDC,&line,g_hbrThemeBorder);
      return TRUE;
    }
    if(wp==IDC_LINK_OUTSIDE) {
      Fill(ds.hDC,ds.rcItem,NoticeColor());
      Glyph(ds.hDC,ds.rcItem,0xE8A7,IconInk(Icon::Globe,false),ScaleByDpi(20,GetDpiForWindow(dlg)));
      return TRUE;
    }
  }
  if(message==WM_CTLCOLORSTATIC && lp) {
    const auto id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    const bool headline=id==IDC_LINK_HINT || id==IDC_MGR_INFO_TITLE || id==IDC_MOVE_NOTICE || id==IDC_REVIEW_INFO;
    if(headline || id==IDC_LINK_BROWSER || id==IDC_MGR_INFO || id==IDC_MOVE_NOTICE_TEXT || id==IDC_REVIEW_DETAIL) {
      HDC dc=reinterpret_cast<HDC>(wp);
      const auto bg=NoticeColor();
      SetTextColor(dc,headline?g_themeColors.crWindowText:BlendColor(g_themeColors.crWindowText,bg,18));
      SetBkColor(dc,bg);SetBkMode(dc,TRANSPARENT);SetDCBrushColor(dc,bg);
      return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
  }
  return std::nullopt;
}
static void BrowserLabel(HWND dlg,int id) {
  SetDlgItemTextW(dlg,id,(NotesLinkBrowserLabel()+
      L"  \u00b7  Same as Notes  \u00b7  Outside client profiles").c_str());
}
static COLORREF RowBackground(HDC dc,const RECT &row,bool selected,UINT dpi) {
  const auto &theme=g_themeColors;
  FillRect(dc,&row,g_hbrThemeControl);
  if(!selected)return theme.crControl;
  const COLORREF bg=BlendColor(theme.crControl,theme.crAccent,g_bThemeIsDark?42:12);
  RECT tile=row;
  InflateRect(&tile,-ScaleByDpi(1,dpi),-ScaleByDpi(1,dpi));
  DrawRoundedRect(dc,tile,bg,bg,ScaleByDpi(6,dpi));
  return bg;
}
static void Check(HDC dc,const RECT &row,bool selected,UINT dpi) {
  const auto px=[dpi](int x){return ScaleByDpi(x,dpi);};
  const int left=row.left+px(11),top=(row.top+row.bottom-px(16))/2;
  const RECT box{left,top,left+px(16),top+px(16)};
  const auto &theme=g_themeColors;
  DrawRoundedRect(dc,box,selected?theme.crAccent:theme.crControl,
      selected?Border(true):BlendColor(theme.crControlText,theme.crControl,45),px(4));
  if(selected)Glyph(dc,box,0xE73E,theme.crAccentText,px(11));
}
static void RowFocus(HDC dc,const DRAWITEMSTRUCT &ds,UINT dpi) {
  if((ds.itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS) {
    RECT area=ds.rcItem;
    InflateRect(&area,-ScaleByDpi(1,dpi),-ScaleByDpi(1,dpi));
    DrawFocusRect(dc,&area);
  }
}
static void PaintRow(const DRAWITEMSTRUCT &ds,const Item &item,HFONT nameFont,HFONT detailFont,
                     const wchar_t *description=nullptr) {
  const auto dpi=GetDpiForWindow(ds.hwndItem);
  const auto px=[dpi](int x){return ScaleByDpi(x,dpi);};
  const auto &theme=g_themeColors;
  const RECT row=ds.rcItem;
  const bool selected=(ds.itemState&ODS_SELECTED)!=0;
  const bool checkable=ds.CtlID==IDC_MGR_LINKS && IsWindowEnabled(ds.hwndItem);
  const COLORREF ink=theme.crControlText;
  const auto &link=item.link;
  const int mid=(row.top+row.bottom)/2;
  NotesPaintBuffer buffer(ds.hDC,row);
  HDC dc=buffer.dc();
  const auto bg=RowBackground(dc,row,selected,dpi);
  if(checkable)Check(dc,row,selected,dpi);
  const int left=row.left+px(checkable?35:9);
  RECT icon{left,mid-px(15),left+px(30),mid+px(15)};
  const auto color=IconInk(link.icon,false);
  const auto tint=BlendColor(bg,color,g_bThemeIsDark?13:9);
  DrawRoundedRect(dc,icon,tint,tint,px(7));
  Glyph(dc,icon,glyphs[static_cast<size_t>(link.icon)],color,px(17));
  const int right=row.right-px(10);
  const int start=icon.right+px(10);
  const bool primary=link.primary && (ds.CtlID==IDC_LINK_LIST || ds.itemID==0);
  if(primary)
    Glyph(dc,{right-px(18),row.top,right,row.bottom},0xE734,IconInk(link.icon,true),px(16));
  int end=right-(primary?px(22):0);
  const auto muted=BlendColor(ink,bg,23);
  if(description && *description) {
    const auto font=GetOwnerDrawFont(ds.hwndItem);
    const auto old=SelectObject(dc,font);
    SIZE extent{};GetTextExtentPoint32W(dc,description,lstrlenW(description),&extent);
    SelectObject(dc,old);
    const int split=max(start+px(117),end-extent.cx-px(2));
    Label(dc,{split,row.top,end,row.bottom},description,font,muted,DT_RIGHT);
    end=split-px(12);
  }
  Label(dc,{start,mid-px(19),end,mid+px(1)},link.label.c_str(),nameFont,ink);
  Label(dc,{start,mid+px(1),end,mid+px(18)},item.shared?L"All clients":L"This client only",detailFont,muted);
  RowFocus(dc,ds,dpi);
}
static void EmptyList(HWND list,HDC target) {
  RECT area{};GetClientRect(list,&area);
  NotesPaintBuffer buffer(target,area);HDC dc=buffer.dc();
  FillRect(dc,&area,g_hbrThemeControl);
  const auto dpi=GetDpiForWindow(list);
  const auto px=[dpi](int n){return ScaleByDpi(n,dpi);};
  const int x=area.right/2,y=area.bottom/2;
  const auto ink=g_themeColors.crControlText;
  const auto tint=BlendColor(g_themeColors.crControl,ink,9);
  if(GetDlgCtrlID(list)==IDC_MGR_LINKS) {
    wchar_t message[80]{};
    GetWindowTextW(list,message,static_cast<int>(std::size(message)));
    const bool compact=area.bottom<px(100);
    if(!compact) {
      RECT tile{x-px(20),y-px(35),x+px(20),y+px(5)};
      DrawRoundedRect(dc,tile,tint,tint,px(10));
      Glyph(dc,tile,glyphs[0],ink,px(20));
    }
    Label(dc,{0,y+(compact?-px(12):px(12)),area.right,y+(compact?px(12):px(36))},
          *message?message:L"No saved links",GetOwnerDrawFont(list),BlendColor(ink,g_themeColors.crControl,18),DT_CENTER);
    return;
  }
  const RECT badge{x-px(22),y-px(46),x+px(22),y-px(2)};
  DrawRoundedRect(dc,badge,tint,tint,px(12));
  Glyph(dc,badge,glyphs[0],ink,px(21));
  const int title=IDC_LINK_SAVED_TITLE;
  Label(dc,{0,y+px(6),area.right,y+px(26)},L"No saved links",GetOwnerDrawFont(GetDlgItem(GetParent(list),title)),ink,DT_CENTER);
  Label(dc,{0,y+px(28),area.right,y+px(48)},L"Add a name and web address.",GetOwnerDrawFont(list),
        BlendColor(ink,g_themeColors.crControl,23),DT_CENTER);
}
static void DrawIconChoice(HWND combo,HDC dc,RECT r,int index,bool selected,bool collapsed) {
  const auto dpi=GetDpiForWindow(combo);
  const auto px=[dpi](int n){return ScaleByDpi(n,dpi);};
  const auto &theme=g_themeColors;
  const auto ink=selected?theme.crAccentText:theme.crControlText;
  if(collapsed) {
    FillRect(dc,&r,g_hbrThemeWindow);
    DrawRoundedRect(dc,r,theme.crControl,Border(GetFocus()==combo),px(7));
    RECT arrow{r.right-px(33),r.top,r.right-px(7),r.bottom};
    DrawModernComboChevron(dc,arrow,ink,dpi);
    r.right=arrow.left;
  } else Fill(dc,r,selected?theme.crAccent:theme.crControl);
  if(index<0 || index>=static_cast<int>(std::size(glyphs)))return;
  RECT glyph{r.left+px(10),r.top,r.left+px(30),r.bottom};
  Glyph(dc,glyph,glyphs[index],selected?ink:IconInk(static_cast<Icon>(index),false),px(16));
  r.left=glyph.right+px(7);
  Label(dc,r,iconNames[index],GetOwnerDrawFont(combo),ink);
}
static LRESULT CALLBACK Field(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
  if(msg==WM_NCDESTROY)RemoveWindowSubclass(window,Field,id);
  const int item=GetDlgCtrlID(window);
  const bool combo=item==IDC_LINK_ICON;
  // A disabled Save button normally swallows Enter in a dialog. Let the
  // focused saved-links list keep its explicit keyboard action.
  if(item==IDC_MGR_LINKS && wp==VK_RETURN) {
    if(msg==WM_GETDLGCODE)return DefSubclassProc(window,msg,wp,lp)|DLGC_WANTMESSAGE;
    if(msg==WM_KEYDOWN) {
      if(!(lp & (1LL<<30)))SendMessageW(GetParent(window),WM_COMMAND,IDOK,0);
      return 0;
    }
    if(msg==WM_CHAR)return 0;
  }
  if((msg==WM_PAINT || msg==WM_PRINTCLIENT) &&
     (combo || ((item==IDC_LINK_LIST || item==IDC_MGR_LINKS) && SendMessageW(window,LB_GETCOUNT,0,0)==0))) {
    PAINTSTRUCT paint{};
    HDC target=msg==WM_PAINT?BeginPaint(window,&paint):reinterpret_cast<HDC>(wp);
    if(target && combo) {
      RECT area{};GetClientRect(window,&area);
      NotesPaintBuffer buffer(target,area);
      DrawIconChoice(window,buffer.dc(),area,static_cast<int>(SendMessageW(window,CB_GETCURSEL,0,0)),false,true);
    } else if(target)EmptyList(window,target);
    if(msg==WM_PAINT)EndPaint(window,&paint);
    return 0;
  }
  const auto result=DefSubclassProc(window,msg,wp,lp);
  if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
    if(HWND dlg=GetParent(window))InvalidateRect(dlg,nullptr,TRUE);
  }
  if(combo && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==CB_SETCURSEL ||
               msg==WM_SETFONT || msg==CB_SHOWDROPDOWN || msg==WM_KEYDOWN))
    InvalidateRect(window,nullptr,FALSE);
  return result;
}
static void DrawAction(const DRAWITEMSTRUCT &ds,wchar_t symbol=0) {
  const auto &theme=g_themeColors;
  const auto dpi=GetDpiForWindow(ds.hwndItem);
  const auto px=[dpi](int v){return ScaleByDpi(v,dpi);};
  const bool change=ds.CtlID==IDC_LINK_CHANGE;
  const bool remove=ds.CtlID==IDC_LINK_REMOVE;
  const bool disabled=ds.itemState&ODS_DISABLED;
  const bool hot=!disabled && (g_hHotButton==ds.hwndItem || (ds.itemState&ODS_HOTLIGHT));
  const bool pressed=ds.itemState&ODS_SELECTED;
  const bool focus=(ds.itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS;
  const auto base=change?NoticeColor():theme.crWindow;
  const auto ink=disabled?BlendColor(theme.crWindowText,base,52):theme.crWindowText;
  NotesPaintBuffer buffer(ds.hDC,ds.rcItem);HDC dc=buffer.dc();
  Fill(dc,ds.rcItem,base);
  if(!remove || hot || pressed || focus) {
    const auto bg=pressed?BlendColor(base,theme.crAccent,30):hot?theme.crControlHot:base;
    DrawRoundedRect(dc,ds.rcItem,bg,Border(hot || focus),px(7));
  }
  wchar_t text[48]{};
  GetWindowTextW(ds.hwndItem,text,static_cast<int>(std::size(text)));
  const auto font=GetOwnerDrawFont(ds.hwndItem);
  if(change || (!symbol && !remove && ds.CtlID!=IDC_LINK_TEST))Label(dc,ds.rcItem,text,font,ink,DT_CENTER);
  else {
    SIZE size{};
    auto old=SelectObject(dc,font);
    GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);
    SelectObject(dc,old);
    if(size.cx+px(32)>ds.rcItem.right-ds.rcItem.left)
      Label(dc,ds.rcItem,text,font,ink,DT_CENTER);
    else {
      const int x=ds.rcItem.left+(ds.rcItem.right-ds.rcItem.left-size.cx-px(24))/2;
      Glyph(dc,{x,ds.rcItem.top,x+px(16),ds.rcItem.bottom},symbol?symbol:remove?0xE74D:0xE8A7,ink,px(14));
      RECT label=ds.rcItem;label.left=x+px(24);
      Label(dc,label,text,font,ink);
    }
  }
  if(focus) {
    RECT line=ds.rcItem;InflateRect(&line,-px(3),-px(3));DrawFocusRect(dc,&line);
  }
}
static void DrawScope(HWND dlg,const NMCUSTOMDRAW &draw,bool importLinks=false) {
  HWND radio=draw.hdr.hwndFrom;
  const auto dpi=GetDpiForWindow(dlg);
  const auto px=[dpi](int v){return ScaleByDpi(v,dpi);};
  const auto &theme=g_themeColors;
  const bool checked=SendMessageW(radio,BM_GETCHECK,0,0)==BST_CHECKED;
  const bool hot=(draw.uItemState&(CDIS_HOT|CDIS_SELECTED))!=0;
  const bool focus=(draw.uItemState&CDIS_FOCUS) && !(SendMessageW(radio,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS);
  const COLORREF bg=checked?BlendColor(theme.crControl,theme.crAccent,g_bThemeIsDark?45:12):
                          hot?theme.crControlHot:theme.crControl;
  NotesPaintBuffer buffer(draw.hdc,draw.rc);HDC dc=buffer.dc();
  FillRect(dc,&draw.rc,g_hbrThemeWindow);
  DrawRoundedRect(dc,draw.rc,bg,Border(checked || hot || focus),px(7));
  wchar_t label[64]{};
  const int n=GetWindowTextW(radio,label,static_cast<int>(std::size(label)));
  auto font=GetOwnerDrawFont(radio);
  SIZE size{};
  auto old=SelectObject(dc,font);
  GetTextExtentPoint32W(dc,label,n,&size);
  SelectObject(dc,old);
  RECT area=draw.rc;
  // Three import modes share this row at the minimum window width.
  const bool withIcon=!importLinks || area.right-size.cx>=px(33);
  const int x=(area.right-size.cx-(withIcon?px(25):0))/2;
  RECT icon{x,area.top,x+px(18),area.bottom};
  const bool all=draw.hdr.idFrom==IDC_LINK_GLOBAL;
  const bool backup=draw.hdr.idFrom==IDC_MOVE_MODE_REPLACE;
  if(withIcon) {
    const wchar_t symbol=checked?0xE73E:draw.hdr.idFrom==IDC_MOVE_MODE_BOTH?0xE710:
        backup?(importLinks?0xE71B:0xE74E):all || draw.hdr.idFrom==IDC_MOVE_MODE_MERGE?0xE716:0xE77B;
    Glyph(dc,icon,symbol,theme.crControlText,px(15));
  }
  area.left=withIcon?icon.right+px(7):(std::max)(px(2),x);
  Label(dc,area,label,font,theme.crControlText);
  if(focus) {
    RECT edge=draw.rc;InflateRect(&edge,-px(3),-px(3));DrawFocusRect(dc,&edge);
  }
}
// Keep real checkbox semantics (Space, tab order and accessibility), while
// drawing both the action and its explanation in the same themed row.
static void ChoiceRow(const NMCUSTOMDRAW &draw,HFONT strong,HFONT detail,wchar_t glyph,
                      COLORREF color,const std::wstring &title,const std::wstring &caption,
                      bool checkbox=true) {
  const HWND control=draw.hdr.hwndFrom;
  const auto dpi=GetDpiForWindow(control);
  const auto px=[dpi](int n){return ScaleByDpi(n,dpi);};
  const auto &theme=g_themeColors;
  const bool enabled=IsWindowEnabled(control)!=FALSE;
  const bool focus=(draw.uItemState&CDIS_FOCUS) && !(SendMessageW(control,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS);
  const bool hot=enabled && (draw.uItemState&(CDIS_HOT|CDIS_SELECTED))!=0;
  const auto &r=draw.rc;
  NotesPaintBuffer buffer(draw.hdc,r);
  HDC dc=buffer.dc();
  const auto bg=theme.crControl;
  FillRect(dc,&r,g_hbrThemeControl);
  if(hot)DrawRoundedRect(dc,r,theme.crControlHot,theme.crControlHot,px(6));
  if(checkbox)Check(dc,r,SendMessageW(control,BM_GETCHECK,0,0)==BST_CHECKED,dpi);
  const int mid=(r.top+r.bottom)/2,x=r.left+px(checkbox?35:10);
  const auto ink=enabled?theme.crControlText:BlendColor(theme.crControlText,bg,48);
  const auto tint=BlendColor(bg,color,g_bThemeIsDark?14:10);
  const RECT icon{x,mid-px(15),x+px(30),mid+px(15)};
  // Preserve the full label on narrow displays. The native check and its
  // focus rectangle stay accessible even when the decorative icon is hidden.
  const bool showIcon=!checkbox || draw.hdr.idFrom==IDC_MGR_PROFILE ||
      draw.hdr.idFrom==IDC_MGR_START_NOTES || r.right-r.left>=px(248);
  if(showIcon) {
    DrawRoundedRect(dc,icon,tint,tint,px(7));
    Glyph(dc,icon,glyph,enabled?color:ink,px(16));
  }
  const int start=showIcon?icon.right+px(10):x;
  Label(dc,{start,mid-px(20),r.right-px(2),mid+px(1)},title.c_str(),strong,ink);
  Label(dc,{start,mid+px(1),r.right-px(2),mid+px(19)},caption.c_str(),detail,BlendColor(ink,bg,19));
  if(focus) {
    RECT edge=r;InflateRect(&edge,-px(2),-px(2));DrawFocusRect(dc,&edge);
  }
}
struct Fonts {
  HFONT title=nullptr,heading=nullptr,strong=nullptr,detail=nullptr;
  ~Fonts(){for(auto f:{title,heading,strong,detail})if(f)DeleteObject(f);}
  Fonts()=default;
  Fonts(const Fonts &)=delete;
  Fonts &operator=(const Fonts &)=delete;
  void Apply(HWND dlg,const std::wstring &client,int logoId,int titleId,
             std::initializer_list<int> headings,std::initializer_list<int> emphasized) {
    const auto dpi=GetDpiForWindow(dlg);
    const auto font=[dpi](int height,int weight=FW_SEMIBOLD) {
      return CreateFontW(-ScaleByDpi(height,dpi),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
          OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    };
    const auto previous={title,heading,strong,detail};
    title=font(20);heading=font(15);strong=font(14);detail=font(12,FW_NORMAL);
    const auto set=[dlg](int id,HFONT f) {
      SendDlgItemMessageW(dlg,id,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE);
    };
    set(titleId,title);
    for(int id:headings)set(id,heading);
    for(int id:emphasized)set(id,strong);
    for(auto f:previous)if(f)DeleteObject(f);
    const auto logo=client.empty()?nullptr:GetClientIconForUi(client,ScaleByDpi(38,dpi));
    SendDlgItemMessageW(dlg,logoId,STM_SETICON,reinterpret_cast<WPARAM>(
        logo?logo:LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))),0);
  }
  void Layout(HWND dlg,const std::wstring &client) {
    const auto dpi=GetDpiForWindow(dlg);
    Apply(dlg,client,IDC_LINK_LOGO,IDC_LINK_CLIENT,{IDC_LINK_SAVED_TITLE},
          {IDC_LINK_NAME_TITLE,IDC_LINK_ICON_TITLE,IDC_LINK_URL_TITLE,IDC_LINK_SCOPE_TITLE,
           IDC_LINK_HINT,IDC_LINK_ADD,IDOK});
    RECT list{};GetClientRect(GetDlgItem(dlg,IDC_LINK_LIST),&list);
    SendDlgItemMessageW(dlg,IDC_LINK_LIST,LB_SETITEMHEIGHT,0,max(1,list.bottom/4));
    const auto target=Area(dlg,355,60,448,79);
    SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_SETITEMHEIGHT,0,ScaleByDpi(32,dpi));
    SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),
                        max(1,target.bottom-target.top-2*GetSystemMetricsForDpi(SM_CYEDGE,dpi)));
    RedrawWindow(dlg,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
  }
};
} // namespace editor_view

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
  editor_view::Fonts fonts;
  // Render unsaved edits in the highlighted row without changing either
  // book. Stage still performs validation before navigation or saving.
  void DrawRow(HWND dlg,const DRAWITEMSTRUCT &ds) const {
    const auto &row=rows[ds.itemID];
    if(loading || !dirty || static_cast<size_t>(selected)>=rows.size()) {
      editor_view::PaintRow(ds,row,fonts.strong,fonts.detail);
      return;
    }
    Item preview{{row.link.label,{},row.link.icon,row.link.primary},row.shared,row.index};
    const bool all=IsDlgButtonChecked(dlg,IDC_LINK_GLOBAL)==BST_CHECKED;
    const bool first=IsDlgButtonChecked(dlg,IDC_LINK_PRIMARY)==BST_CHECKED;
    if(static_cast<int>(ds.itemID)==selected) {
      preview.shared=all;
      preview.link.primary=first;
      auto label=Text(dlg,IDC_LINK_NAME);
      if(!label.empty())preview.link.label=std::move(label);
      const auto icon=SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_GETCURSEL,0,0);
      if(icon>=0 && static_cast<size_t>(icon)<std::size(glyphs))
        preview.link.icon=static_cast<Icon>(icon);
    } else if(first && (row.shared==all ||
              (all && (primaryClicked || !rows[selected].shared || !rows[selected].link.primary)))) {
      preview.link.primary=false;
    }
    editor_view::PaintRow(ds,preview,fonts.strong,fonts.detail);
  }
  void MarkDirty(HWND dlg) {
    dirty=true;
    InvalidateRect(GetDlgItem(dlg,IDC_LINK_LIST),nullptr,FALSE);
  }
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
    SetDlgItemTextW(dlg,IDC_LINK_COUNT,std::to_wstring(rows.size()).c_str());
    InvalidateRect(GetDlgItem(dlg,IDC_LINK_LIST),nullptr,TRUE);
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
static INT_PTR CALLBACK Dialog(HWND dlg,UINT message,WPARAM wp,LPARAM lp) {
  auto *s=reinterpret_cast<Editor *>(GetWindowLongPtrW(dlg,DWLP_USER));
  try {
    if(auto common=editor_view::CommonMessage(dlg,message,wp,lp))return *common;
    if(message==WM_ERASEBKGND && wp) {
      editor_view::Backdrop(dlg,reinterpret_cast<HDC>(wp));
      return TRUE;
    }
    if(message==WM_MEASUREITEM && lp && (wp==IDC_LINK_ICON || wp==IDC_LINK_LIST)) {
      reinterpret_cast<MEASUREITEMSTRUCT *>(lp)->itemHeight=ScaleByDpi(wp==IDC_LINK_LIST?47:32,GetDpiForWindow(dlg));
      return TRUE;
    }
    if(message==WM_DRAWITEM && lp) {
      const auto &ds=*reinterpret_cast<const DRAWITEMSTRUCT *>(lp);
      if(wp==IDC_LINK_ICON && ds.CtlType==ODT_COMBOBOX) {
        editor_view::DrawIconChoice(ds.hwndItem,ds.hDC,ds.rcItem,static_cast<int>(ds.itemID),
                                    (ds.itemState&ODS_SELECTED)!=0,false);
        return TRUE;
      }
      if(wp==IDC_LINK_LIST && ds.CtlType==ODT_LISTBOX) {
        if(s && ds.itemID<s->rows.size())
          s->DrawRow(dlg,ds);
        return TRUE;
      }
      if(wp==IDC_LINK_CHANGE || wp==IDC_LINK_TEST || wp==IDC_LINK_REMOVE) {
        editor_view::DrawAction(ds);
        return TRUE;
      }
    }
    if(message==WM_NOTIFY && lp) {
      auto *draw=reinterpret_cast<const NMCUSTOMDRAW *>(lp);
      if((draw->hdr.idFrom==IDC_LINK_LOCAL || draw->hdr.idFrom==IDC_LINK_GLOBAL) &&
         draw->hdr.code==NM_CUSTOMDRAW && draw->dwDrawStage==CDDS_PREPAINT) {
        editor_view::DrawScope(dlg,*draw);
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
        return TRUE;
      }
    }
    if(auto themed=HandleCleanupDialogTheme(dlg,message,wp,lp))return *themed;
    if(message==WM_INITDIALOG) {
      s=reinterpret_cast<Editor *>(lp);
      SetWindowLongPtrW(dlg,DWLP_USER,lp);
      ApplyCleanupDialogTheme(dlg);
      SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(g_hInst,MAKEINTRESOURCEW(IDI_CTSPACES))));
      for(const int id:{IDC_LINK_LOCAL,IDC_LINK_GLOBAL,IDC_LINK_PRIMARY})
        SetWindowTheme(GetDlgItem(dlg,id),g_bThemeIsDark?L"DarkMode_Explorer":L"Explorer",nullptr);
      SetDlgItemTextW(dlg,IDC_LINK_CLIENT,s->client.c_str());
      for(int id:{IDC_LINK_LIST,IDC_LINK_NAME,IDC_LINK_URL,IDC_LINK_ICON})
        if(!SetWindowSubclass(GetDlgItem(dlg,id),editor_view::Field,2,0))
          throw std::runtime_error("Cannot initialize link fields");
      SendDlgItemMessageW(dlg,IDC_LINK_NAME,EM_SETCUEBANNER,FALSE,reinterpret_cast<LPARAM>(L"e.g. Docs"));
      SendDlgItemMessageW(dlg,IDC_LINK_URL,EM_SETCUEBANNER,FALSE,reinterpret_cast<LPARAM>(L"https://"));
      SendDlgItemMessageW(dlg,IDC_LINK_NAME,EM_SETLIMITTEXT,maxLabel,0);
      SendDlgItemMessageW(dlg,IDC_LINK_URL,EM_SETLIMITTEXT,maxUrl+1,0);
      if(!SetWindowSubclass(GetDlgItem(dlg,IDC_LINK_URL),AddressEdit,1,0))
        throw std::runtime_error("Cannot initialize link editor");
      for(auto name:iconNames)SendDlgItemMessageW(dlg,IDC_LINK_ICON,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
      SetWindowTheme(GetDlgItem(dlg,IDC_LINK_ICON),g_bThemeIsDark?L"DarkMode_CFD":L"Explorer",nullptr);
      s->originalLocal=s->local.links;s->originalShared=s->shared.links;
      s->fonts.Layout(dlg,s->client);
      editor_view::BrowserLabel(dlg,IDC_LINK_BROWSER);s->FillList(dlg);
      SetFocus(GetDlgItem(dlg,IDC_LINK_NAME));return FALSE;
    }
    if(!s)return FALSE;
    if(message==WM_DPICHANGED) {
      PostMessageW(dlg,WM_APP+1,0,0);return FALSE;
    }
    if(message==WM_APP+1) {s->fonts.Layout(dlg,s->client);return TRUE;}
    if(message==WM_LBUTTONDOWN) {
      const POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
      const auto label=editor_view::Area(dlg,168,60,342,79);
      const auto address=editor_view::Area(dlg,168,102,387,121);
      if(PtInRect(&label,point) || PtInRect(&address,point)) {
        SetFocus(GetDlgItem(dlg,PtInRect(&label,point)?IDC_LINK_NAME:IDC_LINK_URL));
        return TRUE;
      }
    }
    if(message==WM_CLOSE || (message==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
      if(s->Discard(dlg))EndDialog(dlg,IDCANCEL);
      return TRUE;
    }
    if(message!=WM_COMMAND || s->loading)return FALSE;
    const auto id=LOWORD(wp);
    switch(id) {
    case IDC_LINK_TEST:Open(dlg,Text(dlg,IDC_LINK_URL));return TRUE;
    case IDC_LINK_CHANGE:NotesChooseLinkBrowser(dlg,IDC_LINK_CHANGE);editor_view::BrowserLabel(dlg,IDC_LINK_BROWSER);return TRUE;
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
    case IDC_LINK_NAME:case IDC_LINK_URL:if(HIWORD(wp)==EN_CHANGE)s->MarkDirty(dlg);break;
    case IDC_LINK_ICON:
      if(HIWORD(wp)==CBN_SELCHANGE)s->MarkDirty(dlg);
      InvalidateRect(GetDlgItem(dlg,IDC_LINK_ICON),nullptr,FALSE);
      break;
    case IDC_LINK_PRIMARY:case IDC_LINK_GLOBAL:case IDC_LINK_LOCAL:
      if(HIWORD(wp)==BN_CLICKED){if(id==IDC_LINK_PRIMARY)s->primaryClicked=true;s->MarkDirty(dlg);}break;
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
    g_linkTip=!items.empty()?L"Saved links always open in your regular browser.":
              ready?L"Add a link for this client. Links open in your regular browser.":why.empty()?L"Select a client to use links":why;
    if(g_bUiEnabled) {
      if(!Equal(g_browserChoiceClient,name))g_browserOverridden=false;
      g_browserChoiceClient=name;
      const auto previous=g_clientBrowser;
      g_clientBrowser=name.empty() || g_browserOverridden?std::nullopt:
          std::optional<BrowserKind>{BrowserForClient(name)};
      if(previous!=g_clientBrowser && g_hGui)
        InvalidateRect(g_hGui,&g_rcUtilityBar,TRUE);
    }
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
    g_clientBrowser.reset();
  }
}
static std::wstring LinkServiceName(const client_links::Item &item) {
  using client_links::Equal;
  std::wstring detail;
  if(Equal(item.link.label,L"Docs"))detail=L"Documentation";
  if(Equal(item.link.label,L"Portal"))detail=L"Sign-in page";
  if(Equal(item.link.label,L"Tickets"))detail=L"Ticket queue";
  return detail;
}
static std::wstring LinkDescription(const client_links::Item &item) {
  auto detail=LinkServiceName(item);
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
