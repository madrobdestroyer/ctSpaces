// Background-only startup action/parser failure tests. Presentation,
// process opens and external launches are intercepted before Windows executes.
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "RetainedFixture.h"
static unsigned presentationRequests=0,launchRequests=0,forbiddenPaint=0,queuedPaintRequests=0;
static std::vector<DWORD> closeTargets;
static std::vector<DWORD> waitTargets;
static HWND shortcutReceiver = nullptr;
static std::vector<MSG> shortcutPosts;
static bool refuseShortcutPost = false;
static std::wstring attemptedExecutable, attemptedCommand;
static bool loadingLauncherSettings = false;
static unsigned modeledAppIds = 0, deniedKnownFolders = 0;
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
static BOOL WINAPI NoShow(HWND,int){++presentationRequests;return FALSE;}
static HWND WINAPI NoFocus(HWND){++presentationRequests;return nullptr;}
static BOOL WINAPI NoForeground(HWND){++presentationRequests;return FALSE;}
static HWND WINAPI NoActive(HWND){++presentationRequests;return nullptr;}
static BOOL WINAPI NoRaise(HWND){++presentationRequests;return FALSE;}
static BOOL WINAPI SafePosition(HWND window,HWND after,int x,int y,int width,int height,UINT flags){
  if((flags&SWP_SHOWWINDOW)||!(flags&SWP_NOACTIVATE)){++presentationRequests;return FALSE;}
  return ::SetWindowPos(window,after,x,y,width,height,flags);
}
static void RequireOwned(HWND window){DWORD pid=0;if(!window||!IsWindow(window)||!GetWindowThreadProcessId(window,&pid)||pid!=GetCurrentProcessId()){++forbiddenPaint;throw std::runtime_error("Refused invalid or foreign redraw target");}}
static BOOL WINAPI SafeInvalidate(HWND,const RECT *,BOOL){++queuedPaintRequests;return FALSE;}
static BOOL WINAPI SafeRedraw(HWND w,const RECT *r,HRGN region,UINT flags){RequireOwned(w);return ::RedrawWindow(w,r,region,flags);}
static BOOL WINAPI SafePost(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  RequireOwned(window);
  if (window == shortcutReceiver) {
    if (refuseShortcutPost) {
      SetLastError(ERROR_NOT_ENOUGH_QUOTA);
      return FALSE;
    }
    shortcutPosts.push_back(MSG{window, message, wParam, lParam});
  }
  return TRUE;
}
static HANDLE WINAPI NoProcess(DWORD access,BOOL,DWORD pid){
  if (shortcutReceiver && access == PROCESS_QUERY_LIMITED_INFORMATION && pid == GetCurrentProcessId())
    return ::OpenProcess(access, FALSE, pid);
  if(access&PROCESS_TERMINATE)closeTargets.push_back(pid);if(access==SYNCHRONIZE)waitTargets.push_back(pid);SetLastError(ERROR_ACCESS_DENIED);return nullptr;
}
static HWND WINAPI OnlyShortcutReceiver(LPCWSTR, LPCWSTR) { return shortcutReceiver; }
static BOOL WINAPI SuppressForegroundGrant(DWORD pid) { return shortcutReceiver && pid == GetCurrentProcessId(); }
static LRESULT WINAPI DispatchShortcutCopyData(HWND window, UINT message, WPARAM wParam,
                                              LPARAM lParam, UINT, UINT, PDWORD_PTR answer) {
  if (!window || window != shortcutReceiver || message != WM_COPYDATA || !answer)
    return 0;
  *answer = static_cast<DWORD_PTR>(WndProc(window, message, wParam, lParam));
  return TRUE;
}
static HINSTANCE WINAPI NoShell(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,INT){++launchRequests;return reinterpret_cast<HINSTANCE>(ERROR_ACCESS_DENIED);}
static BOOL WINAPI NoShellEx(SHELLEXECUTEINFOW *){++launchRequests;SetLastError(ERROR_ACCESS_DENIED);return FALSE;}
static BOOL WINAPI NoCreateProcess(LPCWSTR executable,LPWSTR command,LPSECURITY_ATTRIBUTES,LPSECURITY_ATTRIBUTES,BOOL,DWORD,LPVOID,LPCWSTR,LPSTARTUPINFOW,LPPROCESS_INFORMATION){
  ++launchRequests;
  attemptedExecutable = executable ? executable : L"";
  attemptedCommand = command ? command : L"";
  SetLastError(ERROR_ACCESS_DENIED);
  return FALSE;
}
static BOOL WINAPI NoTray(DWORD,PNOTIFYICONDATAW){++launchRequests;return FALSE;}
static BOOL WINAPI NoCursor(LPPOINT point){if(point)*point={};return FALSE;}
static BOOL WINAPI NoCaptureRelease(){++presentationRequests;return FALSE;}
static HWND WINAPI NoCapture(HWND){++presentationRequests;return nullptr;}
static UINT WINAPI FakePopup(HMENU,UINT,int,int,HWND,LPTPMPARAMS){return 0;}
static HRESULT WINAPI DenyKnownFolder(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR *path) {
  ++deniedKnownFolders;
  if (path)
    *path = nullptr;
  return E_ACCESSDENIED;
}
static HRESULT WINAPI AcceptFixtureAppId(PCWSTR) {
  ++modeledAppIds;
  return S_OK;
}
#define ShowWindow NoShow
#define SetFocus NoFocus
#define SetForegroundWindow NoForeground
#define SetActiveWindow NoActive
#define BringWindowToTop NoRaise
#define SetWindowPos SafePosition
#define InvalidateRect SafeInvalidate
#define RedrawWindow SafeRedraw
#define PostMessageW SafePost
#define OpenProcess NoProcess
#define FindWindowW OnlyShortcutReceiver
#define AllowSetForegroundWindow SuppressForegroundGrant
#define SendMessageTimeoutW DispatchShortcutCopyData
#define ShellExecuteW NoShell
#define ShellExecuteExW NoShellEx
#define CreateProcessW NoCreateProcess
#define Shell_NotifyIconW NoTray
#define GetCursorPos NoCursor
#define SetCapture NoCapture
#define ReleaseCapture NoCaptureRelease
#define TrackPopupMenuEx FakePopup
#define SHGetKnownFolderPath DenyKnownFolder
#define SetCurrentProcessExplicitAppUserModelID AcceptFixtureAppId
#define CTSPACES_INSTALLER_TEST_HOOKS
#define wWinMain ProductionEntryNotRun
#ifdef CTSPACES_STARTUP_ACTION_BEFORE
#include "../build/app-audit-round7-2026-10-15/startup-actions/ctSpaces-before.cpp"
#elif defined(CTSPACES_STARTUP_ACTION_AFTER)
#include "../build/app-audit-round7-2026-10-15/startup-actions/ctSpaces-after.cpp"
#else
#include "../ctSpaces.cpp"
#endif
#undef wWinMain
#undef OpenProcess
#undef PostMessageW

static unsigned notices=0,checks=0,failures=0;
static std::wstring lastNotice;
static std::vector<std::wstring> shortcutNotices;
int CtSpacesInstallerTestMessageBox(HWND,LPCWSTR message,LPCWSTR,UINT flags){++notices;lastNotice=message?message:L"";if(shortcutReceiver)shortcutNotices.push_back(lastNotice);return loadingLauncherSettings && (flags & MB_TYPEMASK) == MB_YESNO ? IDNO : IDOK;}
bool CtSpacesInstallerTestTryGetExeVersion(const fs::path &,std::wstring &){return false;}
void CtSpacesInstallerTestAfterClientDeletePreflight(const fs::path &){}
static void Check(bool condition,const char*message){++checks;if(!condition)++failures;std::cout<<(condition?"PASS ":"FAIL ")<<message<<'\n';}
static std::string Bytes(const fs::path &path){std::ifstream input(path,std::ios::binary);if(!input)throw std::runtime_error("Private fixture read failed");return {std::istreambuf_iterator<char>(input),{}};}
static UINT BrowserCommand(BrowserKind browser){switch(browser){case BrowserKind::Edge:return IDM_BROWSER_EDGE;case BrowserKind::Chrome:return IDM_BROWSER_CHROME;case BrowserKind::Brave:return IDM_BROWSER_BRAVE;case BrowserKind::Firefox:return IDM_BROWSER_FIREFOX;}throw std::runtime_error("Unknown fixture browser");}
static void BrowserPreferenceFailureCases(){
  const auto fixture=fs::current_path()/L"build"/L"app-audit-round7-2026-10-15"/L"startup-actions"/L"fixtures"/(L"browser-choice-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
  if(!fs::create_directories(fixture))throw std::runtime_error("Fresh fixture directory unavailable");
  g_sDataDir=fixture;g_sConfigPath=fixture/L"config.ini";g_bUiEnabled=true;
  unsigned transitions=0;const unsigned failuresBefore=failures;
  for(BrowserKind from:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox})for(BrowserKind to:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}){
    if(from==to)continue;g_selectedBrowser=from;
    Check(SaveBrowserPreference(),"Initial browser preference saves in the private config");
    const auto original=Bytes(g_sConfigPath);const unsigned noticeBefore=notices;
    HANDLE lock=CreateFileW(g_sConfigPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("Private config sharing lock failed");
    WndProc(nullptr,WM_COMMAND,BrowserCommand(to),0);
    CloseHandle(lock);
    Check(g_selectedBrowser==from,"Rejected browser command retains the previously saved browser selection");
    Check(Bytes(g_sConfigPath)==original,"Rejected browser command preserves exact saved config bytes");
    Check(notices==noticeBefore+1&&lastNotice.find(L"browser preference")!=std::wstring::npos,"Rejected browser command reports the failed save");
    WndProc(nullptr,WM_COMMAND,BrowserCommand(to),0);
    Check(g_selectedBrowser==to,"Unlocked browser command retry applies the requested browser");
    g_selectedBrowser=from;LoadBrowserPreference();
    Check(g_selectedBrowser==to,"Browser command retry reloads the exact requested browser");
    ++transitions;
  }
  std::cout<<"Browser preference commands: "<<transitions<<" transitions, "<<(failures-failuresBefore)<<" failures\n";
}
static void StartupParserCases(){
  const unsigned failuresBefore=failures;
  const std::wstring invalid[]={L"--client Alpha --browser",L"--client Alpha --browser edge --browser firefox",L"--client Alpha --browser=edge --browser=invalid",L"--client Alpha --browser=chrome --browser",L"--client Alpha --browser=",L"--client Alpha --browser invalid"};
  for(const auto &arguments:invalid){const auto request=ParseClientLaunchRequest(arguments);if(request)std::wcout<<L"Accepted malformed browser intent: "<<arguments<<L"\n";Check(!request,"Incomplete or ambiguous explicit browser selection must not fall back or be ignored");}
  unsigned validCases=0;
  for(BrowserKind browser:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox})for(bool equalsForm:{false,true})for(const std::wstring client:{L"Alpha",L"Alpha Office",L"\u65e5\u672c \U0001f680"}){
    std::wstring upper=GetBrowserId(browser);for(auto&character:upper)character=static_cast<wchar_t>(towupper(character));
    for(const std::wstring id:{std::wstring(GetBrowserId(browser)),upper,std::to_wstring(static_cast<int>(browser))}){
      const std::wstring arguments=L"--client "+QuoteCommandLineArgument(client)+(equalsForm?L" --browser=":L" --browser ")+id+L" --url \"https://example.test/a?x=one&y=two\"";
      const auto request=ParseClientLaunchRequest(arguments);
      Check(request&&request->clientName==client&&request->browser==browser&&request->url==L"https://example.test/a?x=one&y=two","Supported browser forms/aliases retain quoted Unicode client and URL intent");++validCases;
    }
  }
  for(const std::wstring invalidId:{L"unknown",L"-1",L"4",L"3.2",L"--qa-guide-startup"})for(bool equalsForm:{false,true})
    Check(!ParseClientLaunchRequest(L"--client Alpha"+std::wstring(equalsForm?L" --browser=":L" --browser ")+invalidId),"Invalid explicit browser values reject instead of selecting a fallback");
  const auto legacy=ParseClientLaunchRequest(L"--qa-instance=fixture --client \"\u65e5\u672c Office\" --qa-data-dir=\"C:\\fixture data\" --qa-shortcut-dir=private --qa-guide-startup --wait-for-pid=123");
  Check(legacy&&legacy->clientName==L"\u65e5\u672c Office"&&!legacy->browser,"Documented QA/wait startup switches preserve browser-less Unicode client requests");
  Check(!ParseClientLaunchRequest(L"--browser=edge")&&!ParseClientLaunchRequest(L"--client")&&!ParseClientLaunchRequest(L"--client= --browser=edge"),"Absent or empty client values do not produce a shortcut launch request");
  std::cout<<"Valid startup browser cases="<<validCases<<"\n";
  std::cout<<"Startup browser parser: "<<(failures-failuresBefore)<<" failures\n";
}
static void CopyDataRejectionCases(){
  constexpr ULONG_PTR tag=0x43545350;
  wchar_t bounded[]={L'-',L'-',L'c',L'l',L'i',L'e',L'n',L't'};
  COPYDATASTRUCT request{tag,sizeof(bounded),bounded};
  Check(!WndProc(nullptr,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&request)),"Nonterminated bounded handoff payload rejects before presentation");
  request.dwData=0;Check(!WndProc(nullptr,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&request)),"Unknown handoff tag rejects before presentation");
  request.dwData=tag;request.cbData=3;Check(!WndProc(nullptr,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&request)),"Partial UTF16 handoff payload rejects before presentation");
  request.cbData=32769*sizeof(wchar_t);Check(!WndProc(nullptr,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&request)),"Oversized handoff payload rejects before reading beyond fixture bytes");
  Check(!WndProc(nullptr,WM_COPYDATA,0,0),"Null handoff record rejects before presentation");
}
static void StartupArgumentBoundaryCases(){
  for(const auto *field:{L"--client",L"--url",L"--browser"}) for(const auto *option:{L"--qa-instance",L"--qa-data-dir",L"--qa-shortcut-dir",L"--wait-for-pid"}) {
    const auto quoted=std::wstring(field)+L" "+QuoteCommandLineArgument(std::wstring(L"Office ")+option+L"=literal branch");
    const auto exact=std::wstring(field)+L" "+QuoteCommandLineArgument(std::wstring(option)+L"=literal");
    Check(!FindStartupArgument(quoted,option) && !FindStartupArgument(exact,option),"Quoted request values cannot select an internal instance, data directory or wait target");
    const auto standalone=quoted+L" "+option+L"="+QuoteCommandLineArgument(L"C:\\private data\\\u65e5\u672c");
    Check(FindStartupArgument(standalone,option)==std::optional<std::wstring>{L"C:\\private data\\\u65e5\u672c"},"A standalone startup value preserves native quoted paths and Unicode");
  }
  Check(!FindStartupArgument(L"--client \"Office --qa-guide-startup branch\"",L"--qa-guide-startup",false) && FindStartupArgument(L"--client Office --qa-guide-startup",L"--qa-guide-startup",false).has_value(),"Only a standalone guide-startup flag changes guide startup intent");
  for(const auto *arguments:{L"--client \"Acme --wait-for-pid=123 Office\"",L"--client \"--wait-for-pid=123\"",L"--url \"https://example.test/?q= --wait-for-pid=123 next\" --client Alpha"}) {
    waitTargets.clear();WaitForPreviousLauncher(arguments);
    Check(waitTargets.empty(),"Client or URL argument text cannot become a startup wait-for-process switch");
  }
  for(const auto *arguments:{L"--client Alpha --wait-for-pid=123",L"--wait-for-pid=123 --client \"Acme Office\""}) {
    waitTargets.clear();WaitForPreviousLauncher(arguments);
    Check(waitTargets==std::vector<DWORD>{123},"A real standalone startup wait switch targets only its explicit process");
  }
  for(const auto *arguments:{L"--wait-for-pid=0",L"--wait-for-pid=4294967296",L"--wait-for-pid=123suffix",L"--wait-for-pid=-1"}) {
    waitTargets.clear();WaitForPreviousLauncher(arguments);
    Check(waitTargets.empty(),"Malformed or out-of-range wait values do not inspect a process");
  }
  for(const auto *arguments:{L"--client Alpha --client Beta",L"--client=Alpha --client=Beta",L"--client Alpha --client=Beta",L"--client Alpha --url=https://first.test --url=https://second.test",L"--client Alpha --url https://first.test --url=https://second.test"})
    Check(!ParseClientLaunchRequest(arguments),"Duplicate client or URL switches reject ambiguous shortcut intent");
  waitTargets.clear();
}
static void GeneratedStartupCases(){
  unsigned seed=0x633012u;
  const std::wstring pieces[]={L"Office",L" ",L"\u65e5\u672c",L"\U0001f680",L"\\",L"\"",L"--wait-for-pid=123",L"--qa-instance=literal",L"--qa-guide-startup",L"--client",L"--url=https://literal.test",L"_"};
  for(unsigned sample=0;sample<256;++sample){
    std::wstring client=L"QA ";
    for(unsigned part=0;part<7;++part){seed=seed*1664525u+1013904223u;client+=pieces[seed%std::size(pieces)];}
    const std::wstring url=L"https://example.test/"+std::to_wstring(sample)+L"?q=quoted \\\"value\\\"";
    for(const auto browser:{BrowserKind::Edge,BrowserKind::Chrome,BrowserKind::Brave,BrowserKind::Firefox}){
      const auto arguments=L"--client "+QuoteCommandLineArgument(client)+L" --url="+QuoteCommandLineArgument(url)+L" --browser="+GetBrowserId(browser);
      const auto request=ParseClientLaunchRequest(arguments);
      Check(request && request->clientName==client && request->url==url && request->browser==browser,"Generated native-quoted request preserves exact client, browser and URL intent");
      Check(!FindStartupArgument(arguments,L"--wait-for-pid") && !FindStartupArgument(arguments,L"--qa-instance") && !FindStartupArgument(arguments,L"--qa-guide-startup",false),"Generated client text cannot introduce internal startup controls");
      const auto explicitArguments=arguments+L" --qa-instance=real_633 --qa-data-dir="+QuoteCommandLineArgument(L"C:\\QA data\\\u65e5\u672c\\")+L" --wait-for-pid=123";
      Check(FindStartupArgument(explicitArguments,L"--qa-instance")==std::optional<std::wstring>{L"real_633"} && FindStartupArgument(explicitArguments,L"--qa-data-dir")==std::optional<std::wstring>{L"C:\\QA data\\\u65e5\u672c\\"} && FindStartupArgument(explicitArguments,L"--wait-for-pid")==std::optional<std::wstring>{L"123"},"Generated quoted values cannot hide or change independent startup switches");
    }
  }
  std::cout<<"Generated startup seed=0x633012, requests=1024\n";
}
static void WriteShortcutFixture(const fs::path &path, const char *bytes) {
  std::ofstream output(path, std::ios::binary);
  output << bytes;
  if (!output)
    throw std::runtime_error("Could not write a private shortcut fixture");
}

static void RunShortcutRound(unsigned round) {
  constexpr const char *cases[] = {
      "stale-shortcut-delivers-one-explanation", "archived-after-shortcut-acceptance",
      "client-removed-after-shortcut-acceptance", "launcher-busy-after-shortcut-acceptance",
      "cleanup-busy-before-shortcut-acceptance", "cleanup-busy-after-shortcut-acceptance",
      "shortcut-queue-post-denial-and-retry", "pending-shortcut-retains-own-command",
      "destroyed-launcher-discards-pending-shortcut", "explicit-chromium-shortcut-keeps-browser-and-url",
  };
  g_sDataDir = retained_fixture::CreateRoot(fs::current_path() / L"build" / L"sc", L"handoff");
  g_sConfigPath = g_sDataDir / L"config.ini";
  shortcutReceiver = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"Background shortcut fixture",
                                    WS_POPUP, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                    GetModuleHandleW(nullptr), nullptr);
  RequireOwned(shortcutReceiver);
  g_hGui = shortcutReceiver;
  g_bUiEnabled = true;

  const auto clientRoot = g_sDataDir / L"Sites" / L"New client";
  fs::create_directories(clientRoot);
  WriteShortcutFixture(clientRoot / L"notes.txt", "PRIVATE CLIENT SENTINEL");
  const std::wstring missing = L"--client \"Old client\" --browser chrome";
  const std::wstring existing = L"--client \"New client\" --browser chrome";
  const auto senderExecutable = GetCurrentExecutablePath();
  const auto send = [&](const std::wstring &command) {
    return GetExistingInstanceExitCode(senderExecutable, true, command).value_or(-1);
  };
  const auto delivered = [&](const std::wstring &command) {
    return send(command) == 0 && shortcutPosts.size() == 1 &&
           shortcutPosts.front().message == WM_APP_CLIENT_SHORTCUT &&
           shortcutPosts.front().wParam == 0 && shortcutPosts.front().lParam == 0 &&
           shortcutNotices.empty();
  };
  const auto dispatch = [&] {
    for (const auto &message : std::exchange(shortcutPosts, {}))
      WndProc(message.hwnd, message.message, message.wParam, message.lParam);
  };
  const auto onlyNotice = [](std::wstring_view part) {
    return shortcutNotices.size() == 1 &&
           shortcutNotices.front().find(part) != std::wstring::npos;
  };

  switch (round) {
  case 1: {
    const int exitCode = send(missing);
    const auto noticesBeforeDispatch = shortcutNotices.size();
    const auto posted = shortcutPosts.size();
    Check(exitCode == 0 && posted == 1 && noticesBeforeDispatch == 0,
          "Sender receives confirmation before any launcher notice is shown");
    dispatch();
    std::cout << "SHORTCUT_STALE sender=" << exitCode
              << " synchronous_notices=" << noticesBeforeDispatch << " queued=" << posted
              << " specific=" << onlyNotice(L"no longer matches a profile")
              << " generic=" << std::ranges::any_of(shortcutNotices, [](const auto &notice) {
                   return notice.find(L"Nothing was handed off") != std::wstring::npos;
                 }) << '\n';
    Check(onlyNotice(L"no longer matches a profile"),
          "A stale delivered shortcut gives only one specific explanation");
    WndProc(shortcutReceiver, WM_APP_CLIENT_SHORTCUT, 0, 0);
    Check(shortcutNotices.size() == 1, "An empty second notification cannot replay a shortcut");
    break;
  }
  case 2:
    Check(delivered(existing), "Unarchived target is delivered without any modal notice");
    g_archivedClients = {L"New client"};
    dispatch();
    Check(onlyNotice(L"This client is archived"), "Deferred processing rechecks archive state and explains the refusal once");
    break;
  case 3: {
    Check(delivered(existing), "Present target is delivered before its directory changes");
    const auto moved = g_sDataDir / L"withdrawn";
    fs::rename(clientRoot, moved);
    dispatch();
    Check(onlyNotice(L"no longer matches a profile") &&
              Bytes(moved / L"notes.txt") == "PRIVATE CLIENT SENTINEL" && !fs::exists(clientRoot),
          "A withdrawn target is refused without recreating or altering the client");
    break;
  }
  case 4:
    Check(delivered(existing), "Idle launcher accepts and defers the shortcut");
    g_bUiEnabled = false;
    dispatch();
    Check(onlyNotice(L"finishing another profile action"), "The launch-busy transition produces one retry notice");
    break;
  case 5:
    g_bCleanupBusy = true;
    Check(send(existing) == 1 && shortcutPosts.empty(), "Already-busy cleanup does not confirm or queue a shortcut");
    Check(onlyNotice(L"Nothing was handed off"), "The rejected delivery reports once to the sender");
    g_bCleanupBusy = false;
    break;
  case 6:
    Check(delivered(existing), "An idle cleanup state permits one queued request");
    g_bCleanupBusy = true;
    dispatch();
    Check(onlyNotice(L"finishing another profile action"), "A cleanup that starts while queued blocks the launch with one notice");
    g_bCleanupBusy = false;
    break;
  case 7:
    refuseShortcutPost = true;
    Check(send(missing) == 1 && shortcutPosts.empty() && onlyNotice(L"Nothing was handed off"),
          "A failed queue post does not acknowledge or execute the shortcut");
    refuseShortcutPost = false;
    shortcutNotices.clear();
    Check(delivered(missing), "Releasing the posting failure allows a fresh retry");
    dispatch();
    Check(onlyNotice(L"no longer matches a profile"), "Retry executes the newly accepted command exactly once");
    break;
  case 8:
    Check(delivered(missing), "The first accepted shortcut owns the pending slot");
    g_archivedClients = {L"New client"};
    Check(send(existing) == 1 && shortcutPosts.size() == 1 && onlyNotice(L"Nothing was handed off"),
          "A second sender cannot overwrite the pending shortcut");
    shortcutNotices.clear();
    dispatch();
    Check(onlyNotice(L"no longer matches a profile"), "Only the original command is dispatched");
    break;
  case 9:
    Check(delivered(missing), "Launcher owns a pending shortcut before destruction");
    WndProc(shortcutReceiver, WM_DESTROY, 0, 0);
    dispatch();
    Check(shortcutNotices.empty() && !g_hGui, "Destroy discards the pending shortcut without presenting its error");
    break;
  case 10: {
    const auto executable = g_sDataDir / L"chrome.exe";
    const auto profile = clientRoot / L"Browsers" / L"chrome" / L"Profile";
    fs::create_directories(profile);
    WriteShortcutFixture(executable, "PRIVATE SENTINEL - NEVER LAUNCHED");
    g_activeProfiles.emplace(ClientBrowserKey{L"New client", BrowserKind::Chrome},
                             ActiveProfileInfo{0x7ffff010, executable, profile, ProfileType::Standard, {}, {}});
    g_selectedBrowser = BrowserKind::Edge;
    const std::wstring url = L"https://example.test/new?one=1&two=2";
    Check(delivered(existing + L" --url=" + url), "An explicit browser and URL are queued together");
    dispatch();
    Check(attemptedExecutable == executable.wstring() &&
              attemptedCommand.find(L"--user-data-dir=" + QuoteCommandLineArgument(profile.wstring())) != std::wstring::npos &&
              attemptedCommand.find(L"--new-tab " + url) != std::wstring::npos &&
              g_selectedBrowser == BrowserKind::Edge,
          "The intercepted process uses the current Chrome slot and exact URL without changing the launcher default");
    Check(onlyNotice(L"Windows could not start Google Chrome"), "A denied browser launch is explained once by the receiver");
    break;
  }
  }

  Check(shortcutPosts.empty() && !fs::exists(g_sConfigPath),
        "Shortcut processing leaves no callback queued and does not save a preference");
  Check(!IsWindowVisible(shortcutReceiver) && GetForegroundWindow() != shortcutReceiver &&
            launchRequests == (round == 10 ? 1u : 0u) && closeTargets.empty() && waitTargets.empty(),
        "The modeled handoff opens no browser and presents no actual window");
  DestroyWindow(shortcutReceiver);
  shortcutReceiver = nullptr;
  g_hGui = nullptr;
  std::cout << "APP_SHORTCUT_ROUND round=" << round << " case=" << cases[round - 1] << '\n';
  std::cout << "Shortcut handoff: " << checks << " checks, " << failures
            << " failures; actual input/foreground/browser=0.\n";
}
static void RunLauncherSettingsRound(unsigned index) {
  struct Test {
    const char *name;
    const char *tray;
    const char *title;
    bool expectedTray;
    bool expectedTitle;
  };
  constexpr Test cases[] = {
      {"tray-value-with-suffix", "1suffix", "1", false, true},
      {"title-negative-value", "0", "-1", false, false},
      {"tray-nonboolean-and-title-hexadecimal", "2", "0x1", false, false},
      {"numeric-prefix-with-inline-junk", "1 ; note", "2suffix", false, false},
      {"missing-and-empty-options", nullptr, "", false, false},
      {"native-space-padded-options", "  1  ", "\t0  ", true, false},
      {"native-quoted-padded-options", "\" 1 \t\"", "\"1\"", true, true},
      {"legacy-decimal-zero-padding", "0001", "000", true, false},
      {"bounded-option-with-long-suffix", "1zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz", "1", false, true},
      {"read-only-canonical-options", "1", "1", true, true},
  };
  const auto &test = cases[index - 1];
  const auto exeDirectory = GetCurrentExecutablePath().parent_path();
  if (fs::exists(exeDirectory / L"ctSpaces.portable") ||
      fs::exists(exeDirectory / L"taskbar-identity.log"))
    throw std::runtime_error("Unexpected existing fixture marker or taskbar evidence");
  const auto fixture = retained_fixture::CreateRoot(exeDirectory / L"settings", L"private");
  const auto config = fixture / L"config.ini";
  {
    std::ofstream output(config, std::ios::binary);
    output << "[user]\r\nkeep=PRIVATE SENTINEL\r\n";
    if (test.tray)
      output << "minimize_to_tray=" << test.tray << "\r\n";
    if (test.title)
      output << "client_title_first=" << test.title << "\r\n";
    if (!output)
      throw std::runtime_error("Cannot write private startup settings fixture");
  }
  if (index == 10 && !SetFileAttributesW(config.c_str(), FILE_ATTRIBUTE_READONLY))
    throw std::runtime_error("Cannot make private startup settings read-only");
  const auto original = Bytes(config);
  const DWORD originalAttributes = GetFileAttributesW(config.c_str());
  std::wstring arguments = L"--qa-instance=settings-" + std::to_wstring(GetCurrentProcessId()) +
                           L" --qa-data-dir=" + QuoteCommandLineArgument(fixture.wstring());
  loadingLauncherSettings = true;
  const int result = ProductionEntryNotRun(GetModuleHandleW(nullptr), nullptr, arguments.data(), SW_HIDE);
  loadingLauncherSettings = false;
  const bool actualTitle = g_bClientTitleFirst.load();
  std::cout << "APP_LAUNCHER_SETTINGS_ROUND round=" << index << " case=" << test.name << '\n';
  std::cout << "LAUNCHER_SETTINGS tray=" << g_minimizeToTray << " expected_tray=" << test.expectedTray
            << " title=" << actualTitle << " expected_title=" << test.expectedTitle << '\n';
  Check(result == 0 && g_bQaInstance && g_sDataDir == fixture &&
            modeledAppIds == 1 && deniedKnownFolders == 1 && notices == 2 &&
            lastNotice.find(L"Run this copy once") != std::wstring::npos,
        "Actual isolated startup loads preferences, declines setup, and exits before launching");
  Check(g_minimizeToTray == test.expectedTray && actualTitle == test.expectedTitle,
        "Launcher applies only the requested valid boolean preferences");
  Check(Bytes(config) == original && GetFileAttributesW(config.c_str()) == originalAttributes &&
            std::distance(fs::directory_iterator(fixture), fs::directory_iterator{}) == 1,
        "Startup leaves exact settings bytes and attributes with no unrelated changes");
  Check(!g_hGui && launchRequests == 0 && presentationRequests == 0 && forbiddenPaint == 0 &&
            closeTargets.empty() && waitTargets.empty(),
        "The startup route creates no windows and reaches no live install, browser, or presentation boundary");
  std::cout << "Launcher settings case: " << checks << " checks, " << failures
            << " failures; actual windows/launches=0.\n";
}

#include "ShortcutUrlEdgeCases.inl"
#include "LaunchWebTextCases.inl"
#include "AddressComponentCases.inl"
#include "SetupDecisionRounds.inl"
#include "LaunchCorrectionRounds.inl"
int wmain(int argc,wchar_t **argv){try{
  if(argc==3 && (!wcscmp(argv[1],L"--launch-correction") || !wcscmp(argv[1],L"--setup-paths"))) {
    for(unsigned n=0;n<=10;++n)if(std::to_wstring(n)==argv[2]){
      if(!wcscmp(argv[1],L"--launch-correction"))CheckLaunchCorrection(n);
      else CheckSetupPaths(n);
      return failures ? 1 : 0;
    }
    return 2;
  }
  if (argc == 2 && (!wcscmp(argv[1],L"--components") || !wcscmp(argv[1],L"--pasted-url"))) {
    RunAddressComponents(!wcscmp(argv[1],L"--pasted-url"));
    return failures ? 1 : 0;
  }
  if (argc == 2 && !wcscmp(argv[1],L"--web-text")) {
    RunWebsiteTextChecks();
    return failures ? 1 : 0;
  }
  if (argc == 3 && !wcscmp(argv[1],L"--setup-decision")) {
    for(unsigned i=0;i<=10;++i) if(std::to_wstring(i)==argv[2]) {
      CheckSetupDecision(i);
      return failures ? 1 : 0;
    }
    return 2;
  }
  if (argc == 3 && !wcscmp(argv[1],L"--shortcut-pair")) {
    const std::wstring_view value=argv[2];
    if (value==L"10") RunShortcutPair(10);
    else if(value.size()==1 && value.front()>=L'0' && value.front()<=L'9') RunShortcutPair(value.front()-L'0');
    else return 2;
    return failures ? 1 : 0;
  }
  if (argc == 3 && !wcscmp(argv[1], L"--shortcut-url-edge")) {
    const std::wstring_view value = argv[2];
    if (value == L"10")
      RunShortcutUrlEdge(10);
    else if (value.size() == 1 && value.front() >= L'1' && value.front() <= L'9')
      RunShortcutUrlEdge(static_cast<unsigned>(value.front() - L'0'));
    else
      return 2;
    return failures ? 1 : 0;
  }
  if (argc == 3 && !wcscmp(argv[1], L"--launcher-settings-round-y")) {
    const std::wstring_view value = argv[2];
    if (value == L"10")
      RunLauncherSettingsRound(10);
    else if (value.size() == 1 && value.front() >= L'1' && value.front() <= L'9')
      RunLauncherSettingsRound(static_cast<unsigned>(value.front() - L'0'));
    else
      return 2;
    return failures ? 1 : 0;
  }
  if (argc == 2) {
    constexpr std::wstring_view prefix = L"--shortcut-round-";
    std::wstring_view argument = argv[1];
    if (argument.starts_with(prefix)) {
      argument.remove_prefix(prefix.size());
      if (argument == L"10") {
        RunShortcutRound(10);
      } else if (argument.size() == 1 && argument.front() >= L'1' && argument.front() <= L'9') {
        RunShortcutRound(static_cast<unsigned>(argument.front() - L'0'));
      } else {
        throw std::runtime_error("Shortcut round selector must be 1 through 10");
      }
      return failures ? 1 : 0;
    }
  }
  if(argc>1 && !wcscmp(argv[1],L"--generated-round13")){
    GeneratedStartupCases();
    Check(presentationRequests==0 && launchRequests==0 && closeTargets.empty() && waitTargets.empty(),"Generated startup probes never open processes or manipulate the desktop");
    std::cout<<checks<<" generated startup checks; "<<failures<<" failures\n";return failures?1:0;
  }
  BrowserPreferenceFailureCases();StartupParserCases();CopyDataRejectionCases();StartupArgumentBoundaryCases();
  Check(!g_hGui&&!g_hClientEdit&&!g_hComboClient,"Fixture creates no HWNDs");
  Check(presentationRequests==0&&launchRequests==0&&forbiddenPaint==0&&closeTargets.empty(),"No presentation, launch, foreign repaint or process-close action reaches Windows");
  std::cout<<checks<<" startup/action checks; "<<failures<<" failures; suppressed queued paint requests="<<queuedPaintRequests<<'\n';return failures?1:0;
}catch(const std::exception&error){std::cerr<<"Fixture setup failure: "<<error.what()<<'\n';return 2;}}


