// Exercise the real update controller with in-memory Win32, transport and
// installation boundaries. No browser, windows, files or other processes.
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>
#include <thread>
#include <tuple>
#include "../UpdateService.h"
#include "../resource.h"
#include "../version.h"

using ctspaces_update::Status;
namespace fs = std::filesystem;
static unsigned assertions;
static void CheckFlow(bool ok, const char *description) {
  if (!ok) {
    std::cerr << "FAIL after " << assertions << " checks: " << description << "\n";
    std::exit(1);
  }
  ++assertions;
}

static bool g_bQaInstance, g_bDefaultProfileUiBusy, g_bArchiveTaskInProgress;
static bool g_bCloseAllClientsPending, g_bClosePendingDuringLaunch, g_bExitWhenProfilesClose;
static std::atomic_bool g_isLaunchInFlight, g_bCleanupBusy, g_bClientNotesBusy;
static HINSTANCE g_hInst;
static HWND g_hNotesWindow, g_hQuickTourDialog, g_hGuideDialog;
static std::mutex g_activeProfilesMutex;
static std::vector<int> g_sessions, g_activeProfiles;
static fs::path g_sDataDir, g_sConfigPath;
static int id;
static HWND fakeLauncher = reinterpret_cast<HWND>(&id);
static bool front, alive, veto, installed, closeProgress, verifiedInput, handoffWorks;
static bool cancelDuringDownload, transferInProgress;
static Status checkStatus, downloadStatus;
static std::atomic_uint requests, downloads;
static unsigned offered, attempts, reopened, notices, timer, lastChecked;
static int selection;
static constexpr auto approval = "simulated-approval";

namespace ctspaces_update {
Result Check(std::stop_token) noexcept {
  ++requests;
  Result r{checkStatus, {}};
  r.offer.version = "99.0.0.0";
  r.offer.receipt = approval;
  return r;
}
Status Download(std::string_view receipt, Bytes &bytes, std::stop_token stop) noexcept {
  ++downloads;
  if (receipt != approval || alive) return Status::Invalid;
  if (cancelDuringDownload) {
    for (int i = 0; i < 2000 && !stop.stop_requested(); ++i) Sleep(1);
    return stop.stop_requested() ? Status::Cancelled : Status::Invalid;
  }
  if (downloadStatus == Status::Available) bytes = {1, 2, 3, 4};
  return downloadStatus;
}
}

static fs::path GetCurrentExecutablePath() { return {}; }
using Mutation = std::tuple<std::wstring, std::wstring, std::wstring>;
static bool SaveConfigMutations(const wchar_t *, const std::vector<Mutation> &values, bool report) {
  CheckFlow(!report && values.size() == 1 && std::get<0>(values[0]) == L"updates" &&
            std::get<1>(values[0]) == L"last_check", "only local check time saved");
  lastChecked = std::stoul(std::get<2>(values[0]));
  return true;
}
static bool LaunchInstalledVersion(const fs::path &) { ++reopened; return true; }

namespace launcher_update {
constexpr UINT_PTR Timer = 0x4355;
using ctspaces_update::Bytes;
using ctspaces_update::Offer;
static bool InstalledHere(const fs::path &) { return installed && !g_bQaInstance; }
static bool HandOff(const Offer &offer, const Bytes &bytes) {
  ++attempts;
  verifiedInput = !alive && offer.receipt == approval && bytes == Bytes{1, 2, 3, 4};
  return handoffWorks;
}
}

static LRESULT FakeSend(HWND window, UINT msg, WPARAM, LPARAM) {
  if (msg == WM_CLOSE && window == fakeLauncher && !veto) alive = false;
  return 0;
}
static BOOL FakePost(HWND, UINT msg, WPARAM w, LPARAM) {
  if (msg == TDM_CLICK_BUTTON && w == IDCANCEL) closeProgress = true;
  return TRUE;
}
static HRESULT FakeDialog(const TASKDIALOGCONFIG *config, int *choice, int *, BOOL *) {
  if (config->cButtons == 2) {
    ++offered;
    CheckFlow(config->hwndParent == fakeLauncher && config->nDefaultButton == IDCANCEL &&
              std::wstring_view(config->pButtons[0].pszButtonText) == L"Update" &&
              std::wstring_view(config->pButtons[1].pszButtonText) == L"Later", "safe in-app choices");
    CheckFlow(std::wstring_view(config->pszMainInstruction).find(L"99.0.0.0") != std::wstring_view::npos,
              "new version in prompt");
    *choice = selection;
    return S_OK;
  }
  CheckFlow(config->pfCallback && (config->dwFlags & TDF_CALLBACK_TIMER), "progress callback");
  closeProgress = false;
  transferInProgress = config->hwndParent == nullptr;
  const auto callback = config->pfCallback;
  const auto data = config->lpCallbackData;
  callback(fakeLauncher, TDN_CREATED, 0, 0, data);
  if (transferInProgress && cancelDuringDownload)
    callback(fakeLauncher, TDN_BUTTON_CLICKED, IDCANCEL, 0, data);
  for (unsigned i = 0; i < 3000 && !closeProgress; ++i) {
    callback(fakeLauncher, TDN_TIMER, i, 0, data);
    if (!closeProgress) Sleep(1);
  }
  CheckFlow(closeProgress && callback(fakeLauncher, TDN_BUTTON_CLICKED, IDCANCEL, 0, data) == S_OK,
            "progress closes even after cancellation");
  return S_OK;
}

#define GetPrivateProfileIntW(...) (lastChecked)
#define IsWindow(w) ((w) == ::fakeLauncher && alive)
#define IsWindowVisible(w) (alive)
#define IsWindowEnabled(w) (alive)
#define IsIconic(w) false
#define GetForegroundWindow() (front ? ::fakeLauncher : nullptr)
#define GetGUIThreadInfo(id, info) ((info)->flags = 0, true)
#define GetCapture() nullptr
#define SetTimer(w, id, interval, proc) ((void)(w), timer = (interval))
#define SendMessageW FakeSend
#define PostMessageW FakePost
#define MessageBoxW(w, msg, title, flags) ((void)(w), (void)(msg), ++notices)
#define TaskDialogIndirect FakeDialog
#include "../UpdateUi.inl"
#undef GetPrivateProfileIntW
#undef IsWindow
#undef IsWindowVisible
#undef IsWindowEnabled
#undef IsIconic
#undef GetForegroundWindow
#undef GetGUIThreadInfo
#undef GetCapture
#undef SetTimer
#undef SendMessageW
#undef PostMessageW
#undef MessageBoxW
#undef TaskDialogIndirect

static void Reset() {
  using namespace launcher_update;
  Shutdown(false);
  accepted.reset();
  waiting.reset();
  lastChecked = timer = notices = attempts = offered = reopened = 0;
  requests = 0;
  downloads = 0;
  front = alive = installed = handoffWorks = true;
  veto = verifiedInput = cancelDuringDownload = false;
  selection = IDCANCEL;
  checkStatus = downloadStatus = Status::Available;
  Schedule(fakeLauncher, true);
}
static void Poll() {
  for (int i = 0; i < 3000 && launcher_update::worker.joinable(); ++i) {
    launcher_update::Tick(fakeLauncher);
    if (launcher_update::worker.joinable()) Sleep(1);
  }
  CheckFlow(!launcher_update::worker.joinable(), "async check completes");
}

int main() {
  using namespace launcher_update;
  Reset();
  Schedule(fakeLauncher, false);
  Manual(fakeLauncher);
  CheckFlow(!enabled && !requests && notices == 1, "portable copy cannot update");
  g_bQaInstance = true;
  Schedule(fakeLauncher, true);
  CheckFlow(!enabled, "QA instance does not check");
  g_bQaInstance = false;
  installed = false;
  Schedule(fakeLauncher, true);
  CheckFlow(!enabled, "run-once copy cannot update");
  Reset();
  front = false;
  Tick(fakeLauncher);
  CheckFlow(!requests && !offered, "no interruption while in background");
  front = true;
  g_sessions.push_back(1);
  Tick(fakeLauncher);
  Poll();
  CheckFlow(waiting && !offered && !downloads, "client windows defer prompt");
  g_sessions.clear();
  g_hNotesWindow = fakeLauncher;
  Tick(fakeLauncher);
  CheckFlow(waiting && !offered, "Notes defers prompt");
  g_hNotesWindow = nullptr;
  g_isLaunchInFlight = true;
  CheckFlow(!SafeToClose(), "launch guard");
  g_isLaunchInFlight = false;
  g_bCleanupBusy = true;
  CheckFlow(!SafeToClose(), "cleanup guard");
  g_bCleanupBusy = false;
  g_activeProfiles.push_back(1);
  CheckFlow(!SafeToClose(), "profile guard");
  g_activeProfiles.clear();
  Tick(fakeLauncher);
  CheckFlow(offered == 1 && !waiting && !accepted && !Due() && alive && !downloads, "Later defers");
  Tick(fakeLauncher);
  CheckFlow(requests == 1, "no immediate recheck");
  lastChecked -= 86401;
  CheckFlow(Due(), "daily recheck");

  Reset();
  checkStatus = Status::Current;
  Tick(fakeLauncher);
  Poll();
  CheckFlow(requests == 1 && !Due(), "successful automatic check starts the daily interval");
  checkStatus = Status::Available;
  Manual(fakeLauncher);
  CheckFlow(requests == 2 && offered == 1 && !downloads && alive,
            "manual check finds a new release during the daily interval");
  Manual(fakeLauncher);
  CheckFlow(requests == 3 && offered == 2 && !downloads && alive,
            "manual check polls again immediately after Later");

  for (auto s : {Status::Current, Status::Unavailable, Status::Invalid}) {
    Reset();
    checkStatus = s;
    Tick(fakeLauncher);
    Poll();
    CheckFlow(!notices && !offered && alive, "silent when automatic");
    Manual(fakeLauncher);
    CheckFlow(notices == 1 && !offered && alive && !downloads, "manual result without install");
  }
  Reset();
  g_bArchiveTaskInProgress = true;
  Manual(fakeLauncher);
  CheckFlow(waiting && !offered && notices == 1, "manual busy");
  g_bArchiveTaskInProgress = false;
  selection = 100;
  veto = true;
  Manual(fakeLauncher);
  CheckFlow(!accepted && alive, "deferred close cannot install");
  alive = false;
  Shutdown(true);
  CheckFlow(!downloads && !attempts, "later unrelated exit does not install");
  Reset();
  selection = 100;
  Manual(fakeLauncher);
  CheckFlow(accepted && !alive && !downloads, "close before download");
  Shutdown(true);
  CheckFlow(downloads == 1 && attempts == 1 && verifiedInput && !reopened, "one click, one handoff");
  Reset();
  selection = 100;
  Manual(fakeLauncher);
  Shutdown(false);
  CheckFlow(!downloads && !attempts, "abnormal exit cancels");
  for (auto s : {Status::Unavailable, Status::Invalid, Status::Available}) {
    Reset();
    selection = 100;
    downloadStatus = s;
    handoffWorks = false;
    Manual(fakeLauncher);
    Shutdown(true);
    CheckFlow(downloads == 1 && attempts == (s == Status::Available ? 1u : 0u) &&
              reopened == 1 && notices == 1, "failed update reopens previous app");
  }
  Reset();
  selection = 100;
  cancelDuringDownload = true;
  Manual(fakeLauncher);
  Shutdown(true);
  CheckFlow(downloads == 1 && !attempts && reopened == 1 && !notices, "cancel while downloading");
  std::atomic_bool finished{true};
  std::jthread thread([] {});
  Progress simultaneous{thread, finished};
  const auto context = reinterpret_cast<LONG_PTR>(&simultaneous);
  CheckFlow(Progress::Callback(fakeLauncher, TDN_BUTTON_CLICKED, IDCANCEL, 0, context) == S_OK &&
            simultaneous.cancelled, "cancel at worker completion prevents installation");
  std::cout << "PASS " << assertions << " launcher update flow checks\n";
  return 0;
}
