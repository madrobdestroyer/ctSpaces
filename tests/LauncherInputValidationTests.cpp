// Real hidden EDIT/COMBO controls exercise launcher input rollback. No device
// input, foreground windows, real clipboard, tray or browser launch is allowed.
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
static unsigned openRequests=0;
static HWND simulatedList=nullptr;
static bool simulatedDrop=false;
static bool commitDuringHide=false;
static std::wstring lastOpen;
static unsigned presentationRequests=0,launchRequests=0,forbiddenTargets=0;
static unsigned suppressedPopups=0,clipboardRequests=0,nativeShows=0,nativeFocus=0,nativeForeground=0;
static bool captureTextResult=false;
static int capturedTextResult=-1;
static void RequireOwned(HWND window){DWORD pid=0;if(!window||!IsWindow(window)||!GetWindowThreadProcessId(window,&pid)||pid!=GetCurrentProcessId()){++forbiddenTargets;throw std::runtime_error("Refused missing or foreign window");}}
static BOOL WINAPI NoShow(HWND,int){++presentationRequests;return FALSE;}
static HWND WINAPI NoFocus(HWND){++presentationRequests;return nullptr;}
static BOOL WINAPI NoForeground(HWND){++presentationRequests;return FALSE;}
static HWND WINAPI NoActive(HWND){++presentationRequests;return nullptr;}
[[maybe_unused]] static BOOL WINAPI NoRaise(HWND){++presentationRequests;return FALSE;}
static HWND WINAPI HiddenCreate(DWORD extended,LPCWSTR kind,LPCWSTR text,DWORD style,int x,int y,int width,int height,HWND parent,HMENU menu,HINSTANCE instance,LPVOID data){return ::CreateWindowExW(extended|WS_EX_NOACTIVATE,kind,text,style&~WS_VISIBLE,x,y,width,height,parent,menu,instance,data);}
static BOOL WINAPI SafePosition(HWND window,HWND after,int x,int y,int width,int height,UINT flags){RequireOwned(window);if((flags&SWP_SHOWWINDOW)||!(flags&SWP_NOACTIVATE)){++presentationRequests;return FALSE;}return ::SetWindowPos(window,after,x,y,width,height,flags);}
static BOOL WINAPI SafeInvalidate(HWND window,const RECT *area,BOOL erase){RequireOwned(window);return ::InvalidateRect(window,area,erase);}
static BOOL WINAPI SafeRedraw(HWND window,const RECT *area,HRGN region,UINT flags){RequireOwned(window);return ::RedrawWindow(window,area,region,flags);}
static BOOL WINAPI SafePost(HWND window,UINT message,WPARAM w,LPARAM l){
  RequireOwned(window);
  if(simulatedList && message==WM_COMMAND && LOWORD(w)==IDOK)
    ::SendMessageW(window,message,w,l);
  return TRUE;
}
static BOOL WINAPI TrackSetText(HWND window,LPCWSTR text){RequireOwned(window);const BOOL result=::SetWindowTextW(window,text);if(captureTextResult)capturedTextResult=result;return result;}
static LRESULT WINAPI SafeSend(HWND window,UINT message,WPARAM w,LPARAM l){
  if(simulatedList && window==simulatedList){
    // With its list dropped, Windows moves the row on arrows and only
    // announces SELCHANGE. A closed combo would also send SELENDOK.
    if(simulatedDrop && message==WM_KEYDOWN && (w==VK_DOWN||w==VK_UP)){
      const LRESULT count=::SendMessageW(window,CB_GETCOUNT,0,0);
      const LRESULT prior=::SendMessageW(window,CB_GETCURSEL,0,0);
      if(count>0){
        const LRESULT next=w==VK_DOWN ? (prior+1<count ? prior+1 : count-1)
                                     : (prior<0 ? count-1 : prior>0 ? prior-1 : 0);
        ::SendMessageW(window,CB_SETCURSEL,next,0);
        ::SendMessageW(GetParent(window),WM_COMMAND,MAKEWPARAM(102,CBN_SELCHANGE),reinterpret_cast<LPARAM>(window));
      }
      return 0;
    }
    if(message==CB_GETDROPPEDSTATE)return simulatedDrop;
    if(message==CB_SHOWDROPDOWN){
      const bool closing=simulatedDrop && !w;
      simulatedDrop=w!=0;
      if(w)++suppressedPopups;
      if(closing && commitDuringHide)
        ::SendMessageW(GetParent(window),WM_COMMAND,MAKEWPARAM(102,CBN_SELENDOK),reinterpret_cast<LPARAM>(window));
      return TRUE;
    }
  }
  if((message==CB_SHOWDROPDOWN&&w)||(message==TTM_TRACKACTIVATE&&w)){++suppressedPopups;return 0;}
  if(message==WM_COPY||message==WM_CUT||message==WM_PASTE){++clipboardRequests;throw std::runtime_error("Clipboard message forbidden");}
  return ::SendMessageW(window,message,w,l);
}
static HANDLE WINAPI NoProcess(DWORD,BOOL,DWORD){++launchRequests;SetLastError(ERROR_ACCESS_DENIED);return nullptr;}
static HINSTANCE WINAPI NoShell(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,INT){++launchRequests;return reinterpret_cast<HINSTANCE>(ERROR_ACCESS_DENIED);}
static BOOL WINAPI NoShellEx(SHELLEXECUTEINFOW *){++launchRequests;SetLastError(ERROR_ACCESS_DENIED);return FALSE;}
static BOOL WINAPI NoCreateProcess(LPCWSTR,LPWSTR,LPSECURITY_ATTRIBUTES,LPSECURITY_ATTRIBUTES,BOOL,DWORD,LPVOID,LPCWSTR,LPSTARTUPINFOW,LPPROCESS_INFORMATION){++launchRequests;SetLastError(ERROR_ACCESS_DENIED);return FALSE;}
static BOOL WINAPI NoTray(DWORD,PNOTIFYICONDATAW){++launchRequests;return FALSE;}
static SHORT WINAPI NoModifier(int){return 0;}
static BOOL WINAPI NoCursorInfo(PCURSORINFO){return FALSE;}
static BOOL WINAPI NoCursor(LPPOINT point){if(point)*point={};return FALSE;}
static BOOL WINAPI NoRelease(){++presentationRequests;return FALSE;}
static HWND WINAPI NoCapture(HWND){++presentationRequests;return nullptr;}
static BOOL WINAPI NoClipboard(HWND){++clipboardRequests;return FALSE;}
#define ShowWindow NoShow
#define SetFocus NoFocus
#define SetForegroundWindow NoForeground
#define SetActiveWindow NoActive
#define BringWindowToTop NoRaise
#define CreateWindowExW HiddenCreate
#define SetWindowPos SafePosition
#define InvalidateRect SafeInvalidate
#define RedrawWindow SafeRedraw
#define PostMessageW SafePost
#define SendMessageW SafeSend
#define SetWindowTextW TrackSetText
#define OpenProcess NoProcess
#define ShellExecuteW NoShell
#define ShellExecuteExW NoShellEx
#define CreateProcessW NoCreateProcess
#define Shell_NotifyIconW NoTray
#define GetCursorPos NoCursor
#define GetKeyState NoModifier
#define GetCursorInfo NoCursorInfo
#define SetCapture NoCapture
#define ReleaseCapture NoRelease
#define OpenClipboard NoClipboard
#define CTSPACES_INSTALLER_TEST_HOOKS
#define wWinMain ProductionEntryNotRun
#include "../ctSpaces.cpp"
#undef wWinMain
#undef PostMessageW

static unsigned notices=0,checks=0,failures=0,nativeChanges=0,scenarios=0;
static std::wstring lastNotice;
int CtSpacesInstallerTestMessageBox(HWND,LPCWSTR message,LPCWSTR,UINT){++notices;lastNotice=message?message:L"";return IDOK;}
bool CtSpacesInstallerTestTryGetExeVersion(const fs::path &,std::wstring &){return false;}
void CtSpacesInstallerTestAfterClientDeletePreflight(const fs::path &){}
static void Check(bool condition,const char *message){++checks;if(!condition)++failures;std::cout<<(condition?"PASS ":"FAIL ")<<message<<'\n';}
static void CALLBACK Observe(HWINEVENTHOOK,DWORD event,HWND window,LONG object,LONG,DWORD,DWORD){DWORD pid=0;if(!window||!GetWindowThreadProcessId(window,&pid)||pid!=GetCurrentProcessId())return;if(event==EVENT_OBJECT_SHOW&&object==OBJID_WINDOW&&IsWindowVisible(GetAncestor(window,GA_ROOT)))++nativeShows;if(event==EVENT_OBJECT_FOCUS)++nativeFocus;if(event==EVENT_SYSTEM_FOREGROUND)++nativeForeground;}
static LRESULT CALLBACK HiddenParent(HWND window,UINT message,WPARAM w,LPARAM l){
  if(simulatedList && message==DM_GETDEFID)return MAKELRESULT(IDOK,DC_HASDEFID);
  if(simulatedList && message==WM_COMMAND && LOWORD(w)==102)
    return WndProc(window,message,w,l);
  if(simulatedList && message==WM_COMMAND && LOWORD(w)==IDOK){
    ++openRequests;
    lastOpen=GetSelectedClientNameSanitized(false);
    std::cout<<"CLIENT_TARGET requests="<<openRequests<<" length="<<lastOpen.size()<<'\n';
    return 0;
  }
  if(message==WM_COMMAND&&HIWORD(w)==EN_CHANGE&&reinterpret_cast<HWND>(l)==g_hClientEdit){++nativeChanges;HandleClientInputChanged();return 0;}
  return DefWindowProcW(window,message,w,l);
}
static bool rejectNativeText=false;
static unsigned rejectedNativeTextMessages=0;
static LRESULT CALLBACK RejectTextSubclass(HWND window,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
  if(message==WM_SETTEXT&&rejectNativeText){++rejectedNativeTextMessages;return FALSE;}
  return DefSubclassProc(window,message,w,l);
}
static void NativeReplace(const std::wstring &value){
  RequireOwned(g_hClientEdit);const auto before=nativeChanges;
  SendMessageW(g_hClientEdit,EM_SETSEL,0,-1);SendMessageW(g_hClientEdit,EM_REPLACESEL,FALSE,reinterpret_cast<LPARAM>(value.c_str()));
  Check(nativeChanges>before,"A real hidden EDIT dispatches EN_CHANGE to the production input handler");
}
static void Seed(const std::wstring &value){
  g_bSyncingClientInput=true;SetWindowTextW(g_hClientEdit,L"");g_bSyncingClientInput=false;
  g_sLastValidComboText.clear();g_bFilteringClientList=false;g_iSelectedSessionTab=0;
  if(!value.empty())NativeReplace(value);
}
static void RejectAfterProgrammaticSelection(const std::wstring &typed,const std::wstring &selected,const wchar_t *invalid,const char *message){
  ++scenarios;Seed(typed);SetClientInputText(selected);
  Check(GetClientInputText()==selected,"Programmatic client selection reaches the native EDIT");
  NativeReplace(selected+invalid);Check(GetClientInputText()==selected&&g_sLastValidComboText==selected,message);
  DWORD start=0,end=0;SendMessageW(g_hClientEdit,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
  Check(start==selected.size()&&end==selected.size(),"Rejected invalid input leaves the caret at the retained client's end");
}
static void InputRollbackCases(){
  RejectAfterProgrammaticSelection(L"Alpha",L"Bravo",L"/","Invalid slash after selecting Bravo must retain Bravo instead of stale Alpha");
  RejectAfterProgrammaticSelection(L"",L"Bravo",L":","Invalid colon after the first programmatic selection must retain Bravo");
  RejectAfterProgrammaticSelection(L"Alpha",L"\u65e5\u672c \U0001f680 Office",L"/","Invalid paste after Unicode programmatic selection must preserve its exact name");
  RejectAfterProgrammaticSelection(L"Alpha",L"",L":","Clearing client input programmatically must not resurrect the previous client");
  ++scenarios;Seed(L"Alpha");g_bSyncingClientInput=true;SetWindowTextW(g_hClientEdit,L"Bravo");g_bSyncingClientInput=false;
  SetClientInputText(L"Bravo");NativeReplace(L"Bravo/");
  Check(GetClientInputText()==L"Bravo"&&g_sLastValidComboText==L"Bravo","Same-text programmatic synchronization refreshes the valid rollback baseline");
  ++scenarios;Seed(L"Alpha");SendMessageW(g_hComboClient,CB_RESETCONTENT,0,0);SendMessageW(g_hComboClient,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Bravo"));SendMessageW(g_hComboClient,CB_SETCURSEL,0,0);
  Check(SyncClientInputFromComboSelection(true),"The real combo selection synchronizes into the overlaid EDIT");
  NativeReplace(L"Bravo:");Check(GetClientInputText()==L"Bravo","Invalid input after dropdown selection retains the dropdown client");
  ++scenarios;Seed(L"Alpha");NativeReplace(L"Bravo");NativeReplace(L"Bravo/");
  Check(GetClientInputText()==L"Bravo","Normal valid typing followed by invalid input retains the latest typed client");
  ++scenarios;Seed(L"Alpha");NativeReplace(L"");NativeReplace(L"/");
  Check(GetClientInputText().empty()&&g_sLastValidComboText.empty(),"Native user clearing followed by invalid input stays empty");
  ++scenarios;Seed(L"Alpha");
  if(!SetWindowSubclass(g_hClientEdit,RejectTextSubclass,0x633031,0))throw std::runtime_error("Cannot install native text-write failure fixture");
  rejectNativeText=true;captureTextResult=true;SetClientInputText(L"Bravo");captureTextResult=false;rejectNativeText=false;RemoveWindowSubclass(g_hClientEdit,RejectTextSubclass,0x633031);
  std::wcout<<L"Native text-rejection diagnostic: requested=Bravo; SetWindowTextW="<<capturedTextResult<<L"; rejected WM_SETTEXT="<<rejectedNativeTextMessages<<L"; actual="<<GetClientInputText()<<L"; baseline="<<g_sLastValidComboText<<L'\n';
  Check(GetClientInputText()==L"Alpha"&&g_sLastValidComboText==L"Alpha","A rejected native programmatic text write preserves the displayed client and rollback baseline");
  NativeReplace(L"Alpha/");Check(GetClientInputText()==L"Alpha","Invalid input after rejected native selection cannot restore the unwritten client");
  ++scenarios;Seed(L"Alpha");SetClientInputText(L"A/B");
  Check(g_sLastValidComboText==L"Alpha","A malformed programmatic value cannot replace the valid rollback baseline");
  NativeReplace(L"A/B:");Check(GetClientInputText()==L"Alpha","Malformed programmatic input rolls back to the last actual valid client");
}
// Route the same Enter command that a dialog manager can issue directly.
static LRESULT CALLBACK BlockNativeButtonFocus(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR) {
  if(message==WM_SETFOCUS)return 0;
  return DefSubclassProc(window,message,wp,lp);
}
static void NavigateClientCases() {
  if (!SetWindowSubclass(g_hClientEdit, ClientEditSubclassProc, 1, 0))
    throw std::runtime_error("Cannot connect the client edit");
  simulatedList = g_hComboClient;
  SetWindowLongPtrW(g_hComboClient, GWLP_ID, 102);
  g_allClientNames = {L"Acme", L"Acme West", L"North Acme", L"Zulu"};
  for (const auto &name : g_allClientNames)
    fs::create_directories(g_sDataDir / L"Sites" / name);
  const auto key = [](WPARAM v) {
    SendMessageW(g_hClientEdit, WM_KEYDOWN, v, 1);
  };
  const auto primary = [] {
    wchar_t caption[32]{};
    GetWindowTextW(g_hBtnGo,caption,32);
    return std::wstring(caption);
  };
  const auto open = [] {
    SendMessageW(g_hGui, WM_COMMAND, MAKEWPARAM(IDOK,BN_CLICKED), (LPARAM)g_hBtnGo);
  };
  const auto select = [](int row) {
    SendMessageW(g_hComboClient, CB_SETCURSEL, row, 0);
    for (const auto n : {CBN_SELCHANGE, CBN_SELENDOK, CBN_CLOSEUP})
      SendMessageW(g_hGui, WM_COMMAND, MAKEWPARAM(102,n), (LPARAM)g_hComboClient);
    simulatedDrop=false;
  };
  ++scenarios;
  Seed(L"cme");
  Check(GetClientInputText()==L"cme" && simulatedDrop && SendMessageW(g_hComboClient,CB_GETCOUNT,0,0)==3,"Typing a substring narrows the list without selecting a client");
  key(VK_DOWN);
  Check(GetClientInputText()==L"Acme","Down fills in the first filtered client before Enter");
  open();
  Check(lastOpen==L"Acme" && primary()==L"Open","A default Open after Down targets the selected client, never the search fragment");

  ++scenarios;
  Seed(L"cme"); key(VK_DOWN); key(VK_DOWN);
  Check(GetClientInputText()==L"Acme West","Another Down advances across the original filtered list");
  key(VK_UP);
  Check(GetClientInputText()==L"Acme","Up returns to the first result");
  key(VK_ESCAPE);
  Check(GetClientInputText()==L"cme" && !simulatedDrop,"Escape cancels arrow selection and restores the original query");

  ++scenarios;
  Seed(L"cme"); select(2); open();
  Check(lastOpen==L"North Acme","Clicking a matching client then Enter opens the clicked row");
  Seed(L"cm"); key(VK_DOWN); select(1); open();
  Check(lastOpen==L"Acme West","An explicit mouse click can override an arrow selection");

  ++scenarios;
  Seed(L"cm"); key(VK_DOWN); NativeReplace(L"Acme New"); open();
  Check(lastOpen==L"Acme New","Changing the typed text invalidates a previous selection");
  Seed(L"cme"); open();
  Check(lastOpen==L"cme","Without an explicit selection a typed new name remains available");
  Check(!fs::exists(g_sDataDir/L"Sites"/L"cm") && !fs::exists(g_sDataDir/L"Sites"/L"cme"),"No profile is created while navigating the list");
  ++scenarios;
  Seed(L"Ac");
  SendMessageW(g_hClientEdit,EM_SETSEL,1,1);
  key(VK_DOWN);
  Check(GetClientInputText()==L"Acme" && primary()==L"Open","A prefix selection switches Create to Open");
  key(VK_DOWN);
  Check(GetClientInputText()==L"Acme West" && primary()==L"Open","The second matching client is visible before Enter");
  const auto requestsBefore = openRequests;
  key(VK_RETURN);
  Check(openRequests==requestsBefore+1 && lastOpen==L"Acme West" && !simulatedDrop,
        "Down twice then Enter opens exactly the second client once");
  SendMessageW(g_hClientEdit,WM_KEYDOWN,VK_RETURN,1L|(1L<<30));
  Check(openRequests==requestsBefore+1,"Holding Enter cannot duplicate the request");

  ++scenarios;
  Seed(L"cme"); key(VK_UP);
  Check(GetClientInputText()==L"North Acme","Up from the query fills the last substring match");
  key(VK_DOWN);
  Check(GetClientInputText()==L"North Acme","Down stops at the last row");
  key(VK_UP); key(VK_UP); key(VK_UP);
  Check(GetClientInputText()==L"Acme","Up stops at the first row");
  key(VK_F4);
  Check(GetClientInputText()==L"cme" && !simulatedDrop,"Toggling the dropdown cancels the preview");

  ++scenarios;
  Seed(L"cme");
  SendMessageW(g_hClientEdit,EM_SETSEL,1,2);
  key(VK_DOWN); key(VK_ESCAPE);
  DWORD start=0,end=0;
  SendMessageW(g_hClientEdit,EM_GETSEL,(WPARAM)&start,(LPARAM)&end);
  Check(GetClientInputText()==L"cme" && start==1 && end==2 && primary()==L"Create",
        "Escape restores the query, caret range and original primary action");
  key(VK_DOWN);
  SendMessageW(g_hGui,WM_COMMAND,MAKEWPARAM(102,CBN_SELENDCANCEL),(LPARAM)g_hComboClient);
  simulatedDrop=false;
  open();
  Check(lastOpen==L"Acme","A focus change before clicking Open cannot launch the old substring");

  ++scenarios;
  Seed(L"me w"); key(VK_DOWN); key(VK_RETURN);
  Check(lastOpen==L"Acme West","A single case-insensitive interior match accepts Down then Enter");
  Seed(L"No matches"); key(VK_DOWN); key(VK_RETURN);
  Check(lastOpen==L"No matches" && primary()==L"Create","Down with an empty result list never reuses an old row");
  Seed(L"cme");
  SendMessageW(g_hComboClient, CB_SETCURSEL, 1, 0);
  SendMessageW(g_hGui,WM_COMMAND,MAKEWPARAM(102,CBN_SELCHANGE),(LPARAM)g_hComboClient);
  key(VK_RETURN);
  Check(lastOpen==L"cme","An incidental row highlight alone does not replace a typed name");

  ++scenarios;
  Seed(L"cme");
  if(!SetWindowSubclass(g_hClientEdit,RejectTextSubclass,0x633032,0))
    throw std::runtime_error("Cannot install selection failure fixture");
  rejectNativeText=true; key(VK_DOWN); rejectNativeText=false;
  RemoveWindowSubclass(g_hClientEdit,RejectTextSubclass,0x633032);
  open();
  Check(GetClientInputText()==L"cme" && lastOpen.empty(),"A refused text transfer cannot open the old query");
  NativeReplace(L"Zulu");open();
  Check(lastOpen==L"Zulu","New typing recovers from a rejected client selection");

  ++scenarios;
  Seed(L"Acme"); key(VK_DOWN); key(VK_DOWN);
  NativeReplace(L"Acme West/");
  Check(GetClientInputText()==L"Acme West","Invalid input rolls back to the last complete selection");
  Seed(L"cme");key(VK_DOWN);
  SetClientInputText(L"Zulu");open();
  Check(lastOpen==L"Zulu","Selecting a different client cannot be overridden by stale navigation");
  Check(!fs::exists(g_sDataDir/L"Sites"/L"Ac") && !fs::exists(g_sDataDir/L"Sites"/L"me w"),
        "No search string has been published as a client");
  // The actual search popup can synchronously commit an empty selection
  // when a button takes capture. Block only native focus, after exercising
  // the production button handler and simulated CBN_SELENDOK notification.
  const auto control=[] {
    HWND button=CreateWindowExW(WS_EX_NOACTIVATE,L"BUTTON",L"",WS_CHILD,0,0,1,1,
                                g_hGui,nullptr,g_hInst,nullptr);
    RequireOwned(button);
    return button;
  };
  g_hLinkMain=control();g_hBtnNotes=control();g_hBtnConfig=control();
  for(HWND button:{g_hBtnConfig,g_hBtnNotes,g_hBtnRestoreTabs,
                   g_hLinkMain,g_hBtnGo,g_hBtnPin,g_hBtnClientIcon}) {
    ++scenarios;
    if(!SetWindowSubclass(button,BlockNativeButtonFocus,2,0) ||
       !SetWindowSubclass(button,ButtonHotSubclassProc,1,0))
      throw std::runtime_error("Cannot prepare the button capture test");
    Seed(L"Acme West");
    Check(simulatedDrop && SendMessageW(g_hComboClient,CB_GETCURSEL,0,0)==CB_ERR,
          "An exact typed match can still have a dropped list with no highlighted row");
    commitDuringHide=true;
    SendMessageW(button,WM_SETFOCUS,0,0);
    commitDuringHide=false;
    Check(!simulatedDrop && !g_bClientSelectionRejected &&
          GetSelectedClientNameSanitized(false)==L"Acme West",
          "Button focus keeps the typed exact client for the action");
    RemoveWindowSubclass(button,ButtonHotSubclassProc,1);
    RemoveWindowSubclass(button,BlockNativeButtonFocus,2);
  }
  simulatedList=nullptr;
  RemoveWindowSubclass(g_hClientEdit,ClientEditSubclassProc,1);
}
static void ShortcutIdentityCases(){
  ++scenarios;g_bUiEnabled=false;
  const std::vector<std::wstring> malformed={L"A/B",L"A\\B",L"A:B",L"A?B",L"A*B",L"A\"B",L"A<B",L"A>B",L"A|B"};
  for(const auto &name:malformed){
    lastNotice.clear();const auto noticesBefore=notices;
    const bool launched=ProcessClientLaunchRequest(L"--client "+QuoteCommandLineArgument(name),true);
    Check(!launched&&notices==noticesBefore+1&&lastNotice.find(L"no longer matches a profile")!=std::wstring::npos,"Malformed shortcut identity rejects before resolving the unrelated existing AB profile");
  }
  for(const auto *valid:{L"AB",L"ab"}){
    lastNotice.clear();Check(!ProcessClientLaunchRequest(L"--client "+QuoteCommandLineArgument(valid),true)&&lastNotice.find(L"finishing another profile action")!=std::wstring::npos,"Exact and case-insensitive valid shortcut clients still reach the busy gate");
  }
  lastNotice.clear();Check(!ProcessClientLaunchRequest(L"--client Missing",true)&&lastNotice.find(L"no longer matches a profile")!=std::wstring::npos,"A genuinely missing client remains a rejected shortcut");
  g_bUiEnabled=true;
}
static void ProfileSwitchCases(){
  const std::wstring one=L"C:\\private fixture\\one",two=L"C:\\private fixture\\two";
  for(const auto browser:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}){
    ++scenarios;const std::wstring option=browser==BrowserKind::Firefox?L"--profile":L"--user-data-dir";
    const std::wstring split=option+L" "+QuoteCommandLineArgument(one),equals=option+L"="+QuoteCommandLineArgument(one);
    for(const auto &form:{split,equals}){
      const auto result=ExtractBrowserProfileArgument(L"browser.exe "+form,browser);
      Check(result.present&&result.valid&&result.path==one,"A single absolute profile switch retains its exact native-quoted path");
    }
    for(const auto &suffix:{split,equals,option+L" "+QuoteCommandLineArgument(two),option+L"="+QuoteCommandLineArgument(two),option+L"=",option})for(const auto &first:{split,equals}){
      const auto result=ExtractBrowserProfileArgument(L"browser.exe "+first+L" "+suffix,browser);
      Check(result.present&&!result.valid,"Repeated identical, conflicting, empty or incomplete browser profile switches fail closed");
    }
    for(const auto &tail:{option+L" relative-path",option+L"=relative-path",option,option+L"=",option+L" \"\""}){
      const auto result=ExtractBrowserProfileArgument(L"browser.exe "+tail,browser);
      Check(result.present&&!result.valid,"A relative, empty or incomplete single profile switch remains invalid");
    }
    const auto absent=ExtractBrowserProfileArgument(L"browser.exe --profile-directory=Default https://example.test",browser);
    Check(!absent.present&&absent.valid,"Ordinary browser commands without a profile-root switch remain valid");
  }
  for(const auto &tail:{L"-profile \"C:\\private fixture\\one\" --profile=\"C:\\private fixture\\two\"",L"--profile=\"C:\\private fixture\\one\" -profile \"C:\\private fixture\\one\"",L"--USER-DATA-DIR=C:\\one --user-data-dir=C:\\two"}){
    const auto browser=tail[2]==L'U'?BrowserKind::Chrome:BrowserKind::Firefox;
    const auto result=ExtractBrowserProfileArgument(L"browser.exe "+std::wstring(tail),browser);
    Check(result.present&&!result.valid,"Case variants and Firefox short/long profile aliases cannot hide duplicate roots");
  }
}
// Ten query types, one to five matching clients and six ways to accept or
// cancel a result. Each process owns a fresh, disposable set of profiles.
static void SelectorCase(unsigned id) {
  const wchar_t *queries[] = {L"cMe", L"client 42", L"A&B", L"\u6771\u4eac",
      L"O'Neil", L"Team-9", L"caf\u00e9", L"e\u0301x", L"\u041c\u0438\u0440",
      L"qa_\U0001F680"};
  const unsigned index=id-1, count=1+(index%30)/6, mode=index%6;
  const std::wstring query=queries[index/30];
  const std::wstring token=index<30 ? L"CME" : query;
  ++scenarios;
  if(!SetWindowSubclass(g_hClientEdit,ClientEditSubclassProc,1,0))
    throw std::runtime_error("Cannot attach real edit subclass");
  simulatedList=g_hComboClient;
  SetWindowLongPtrW(g_hComboClient,GWLP_ID,102);
  g_allClientNames.clear();
  for(unsigned i=0;i<count;++i){
    const auto name=std::to_wstring(i+1)+L" "+token+L" Team "+std::to_wstring(id);
    g_allClientNames.push_back(name);
    if(!fs::create_directories(g_sDataDir/L"Sites"/name))
      throw std::runtime_error("Could not create synthetic match");
  }
  g_allClientNames.push_back(L"Unrelated");
  const auto key=[](WPARAM k){SendMessageW(g_hClientEdit,WM_KEYDOWN,k,1);};
  Seed(query);
  Check(simulatedDrop && GetClientInputText()==query &&
        SendMessageW(g_hComboClient,CB_GETCOUNT,0,0)==count,
        "Only the expected clients match the original query");
  unsigned row=0;
  switch(mode){
    case 0:
      key(VK_DOWN);
      break;
    case 1:
      key(VK_UP);
      row=count-1;
      break;
    case 2:
      for(unsigned i=0;i<=count;++i)key(VK_DOWN);
      key(VK_UP);
      row=count>1?count-2:0;
      break;
    case 3:
      key(VK_DOWN);key(VK_ESCAPE);
      Check(!simulatedDrop && GetClientInputText()==query,"Cancelling returns the exact search");
      key(VK_UP);
      row=count-1;
      break;
    case 4:
      key(VK_DOWN);
      row=count-1;
      SendMessageW(g_hComboClient,CB_SETCURSEL,row,0);
      for(const auto n : {CBN_SELENDOK,CBN_CLOSEUP,CBN_SELCHANGE})
        SendMessageW(g_hGui,WM_COMMAND,MAKEWPARAM(102,n),(LPARAM)g_hComboClient);
      simulatedDrop=false;
      break;
    case 5:
      key(VK_UP);
      NativeReplace(query);
      key(VK_DOWN);
      break;
  }
  const auto &expected=g_allClientNames[row];
  wchar_t caption[32]{};
  GetWindowTextW(g_hBtnGo,caption,32);
  Check(GetClientInputText()==expected && std::wstring(caption)==L"Open",
        "The complete client and Open are visible before Enter");
  Check(SendMessageW(g_hComboClient,CB_GETCOUNT,0,0)==count,
        "Navigation did not refilter the original list");
  if(mode==0 || mode==3){
    MSG enter{g_hClientEdit,WM_KEYDOWN,VK_RETURN,1};
    if(!IsDialogMessageW(g_hGui,&enter))DispatchMessageW(&enter);
  }else key(VK_RETURN);
  Check(lastOpen==expected && openRequests==1,"One open uses the intended existing client");
  Check(!fs::exists(g_sDataDir/L"Sites"/query),"No client directory was created for the query");
  std::cout<<"SELECTOR_CASE id="<<id<<" matches="<<count<<" action="<<mode
           <<" row="<<row<<" requests="<<openRequests<<'\n';
  simulatedList=nullptr;
  RemoveWindowSubclass(g_hClientEdit,ClientEditSubclassProc,1);
}
int wmain(int argc,wchar_t **argv){
  unsigned selector=0;
  if(argc!=1){
    if(argc!=3 || std::wstring(argv[1])!=L"--selector-case")return 2;
    wchar_t *end=nullptr;
    const unsigned long value=wcstoul(argv[2],&end,10);
    if(!end || *end || value<1 || value>300)return 2;
    selector=static_cast<unsigned>(value);
  }
  std::vector<HWINEVENTHOOK> hooks;
  try{
    for(const DWORD event:{EVENT_SYSTEM_FOREGROUND,EVENT_OBJECT_SHOW,EVENT_OBJECT_FOCUS}){const auto hook=SetWinEventHook(event,event,nullptr,Observe,GetCurrentProcessId(),0,WINEVENT_OUTOFCONTEXT);if(!hook)throw std::runtime_error("Native event observer unavailable");hooks.push_back(hook);}
    g_hInst=GetModuleHandleW(nullptr);g_bQaInstance=true;g_sExeDir=GetCurrentExecutablePath().parent_path();
    g_sDataDir=fs::current_path()/L"build"/L"app-quality-2026-10-19"/L"clients"/(L"fixture-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if(!fs::create_directories(g_sDataDir/L"Sites"/L"AB"))throw std::runtime_error("Fresh private fixture unavailable");g_sConfigPath=g_sDataDir/L"config.ini";
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES|ICC_TAB_CLASSES};if(!InitCommonControlsEx(&controls))throw std::runtime_error("Cannot initialize controls");
    Gdiplus::GdiplusStartupInput graphics;if(Gdiplus::GdiplusStartup(&g_gdiplusToken,&graphics,nullptr)!=Gdiplus::Ok)throw std::runtime_error("Graphics initialization failed");
    WNDCLASSW wc{};wc.lpfnWndProc=HiddenParent;wc.hInstance=g_hInst;wc.lpszClassName=L"ctSpaces.HiddenLauncherValidation";if(!RegisterClassW(&wc))throw std::runtime_error("Hidden class registration failed");
    g_hGui=CreateWindowExW(WS_EX_NOACTIVATE,wc.lpszClassName,L"Hidden launcher input fixture",WS_OVERLAPPED|WS_CLIPCHILDREN,0,0,600,234,nullptr,nullptr,g_hInst,nullptr);RequireOwned(g_hGui);
    const auto child=[&](const wchar_t *kind,DWORD style){HWND result=CreateWindowExW(WS_EX_NOACTIVATE,kind,L"",WS_CHILD|style,0,0,100,24,g_hGui,nullptr,g_hInst,nullptr);RequireOwned(result);return result;};
    g_hClientEdit=child(L"EDIT",ES_AUTOHSCROLL);g_hComboClient=child(L"COMBOBOX",CBS_DROPDOWN);
    g_hClientEditSurface=child(L"STATIC",0);g_hBtnClientIcon=child(L"BUTTON",0);g_hBtnClientDrop=child(L"BUTTON",0);g_hBtnGo=child(L"BUTTON",0);g_hBtnPin=child(L"BUTTON",0);g_hBtnRestoreTabs=child(L"BUTTON",0);
    LoadBakedThemesFromHeader();g_themeColors=g_aCustomThemes.front().colors;UpdateThemeBrushes();
    if(selector)SelectorCase(selector);
    else{
      InputRollbackCases();ShortcutIdentityCases();ProfileSwitchCases();NavigateClientCases();
    }
    MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){if(message.message==WM_QUIT)continue;if((message.message>=WM_KEYFIRST&&message.message<=WM_KEYLAST)||(message.message>=WM_MOUSEFIRST&&message.message<=WM_MOUSELAST))throw std::runtime_error("Unexpected device input in fixture queue");DispatchMessageW(&message);}
    unsigned visible=0;EnumWindows([](HWND window,LPARAM result)->BOOL{DWORD pid=0;GetWindowThreadProcessId(window,&pid);if(pid==GetCurrentProcessId()&&IsWindowVisible(window))++*reinterpret_cast<unsigned *>(result);return TRUE;},reinterpret_cast<LPARAM>(&visible));
    GUITHREADINFO thread{sizeof(thread)};Check(GetGUIThreadInfo(GetCurrentThreadId(),&thread)&&!thread.hwndActive&&!thread.hwndFocus&&!thread.hwndCapture,"Hidden controls never acquire native activation, focus or input capture");
    Check(!visible&&!nativeShows&&!nativeFocus&&!nativeForeground&&!clipboardRequests&&!launchRequests&&!forbiddenTargets,"No real visible, foreground, focus, clipboard, process, browser or foreign-window action occurs");
    std::cout<<"Launcher background guards: {\"visibleOwnedWindows\":"<<visible<<",\"nativeShowEvents\":"<<nativeShows<<",\"nativeFocusEvents\":"<<nativeFocus<<",\"nativeForegroundEvents\":"<<nativeForeground<<",\"clipboardRequests\":"<<clipboardRequests<<",\"externalProcessRequests\":"<<launchRequests<<",\"foreignWindowRequests\":"<<forbiddenTargets<<",\"nativeEditNotifications\":"<<nativeChanges<<",\"suppressedPopupRequests\":"<<suppressedPopups<<",\"suppressedPresentationRequests\":"<<presentationRequests<<"}\n";
    std::cout<<"Native launcher validation: "<<scenarios<<" scenarios; "<<checks<<" checks; "<<failures<<" failures; native changes="<<nativeChanges<<"; suppressed popups="<<suppressedPopups<<"; suppressed presentation="<<presentationRequests<<"\n";
    DestroyWindow(g_hGui);g_hGui=nullptr;for(const auto hook:hooks)UnhookWinEvent(hook);return failures?1:0;
  }catch(const std::exception &error){std::cerr<<"Fixture setup failure: "<<error.what()<<'\n';for(const auto hook:hooks)UnhookWinEvent(hook);return 2;}
}
