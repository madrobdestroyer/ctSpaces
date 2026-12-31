// Part of ctSpaces.cpp. All prompts and state transitions run on the launcher
// thread. Workers perform only the anonymous release check or verified download.
namespace launcher_update {
using ctspaces_update::Status;

static bool enabled = false;
static bool dialogOpen = false;
static std::optional<Offer> accepted;
static std::optional<Offer> waiting;
static ctspaces_update::Result result;
static std::atomic_bool complete = false;
static std::jthread worker;

static bool SafeToClose() {
  if (g_bQaInstance || g_isLaunchInFlight.load() || g_bDefaultProfileUiBusy ||
      g_bArchiveTaskInProgress || g_bCloseAllClientsPending || g_bCleanupBusy.load() ||
      g_bClientNotesBusy.load() || g_bClosePendingDuringLaunch || g_bExitWhenProfilesClose ||
      g_hNotesWindow || g_hQuickTourDialog || g_hGuideDialog || !g_sessions.empty()) return false;
  std::lock_guard lock(g_activeProfilesMutex);
  return g_activeProfiles.empty();
}

static bool Foreground(HWND owner) {
  GUITHREADINFO info{sizeof(GUITHREADINFO)};
  return IsWindowVisible(owner) && IsWindowEnabled(owner) && !IsIconic(owner) &&
         GetForegroundWindow() == owner && GetGUIThreadInfo(GetCurrentThreadId(), &info) &&
         !(info.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE)) &&
         !GetCapture();
}

static unsigned long long Now() {
  return static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::system_clock::now().time_since_epoch()).count());
}

static bool Due() {
  const auto last = GetPrivateProfileIntW(L"updates", L"last_check", 0, g_sConfigPath.c_str());
  const auto now = Now();
  return !last || now < last || now - last >= 24 * 60 * 60;
}

static void RememberCheck() {
  SaveConfigMutations(L"last update check",
                      {{L"updates", std::wstring(L"last_check"), std::to_wstring(Now())}}, false);
}

static void Schedule(HWND owner, bool installedMode) noexcept {
  try {
    enabled = installedMode && InstalledHere(GetCurrentExecutablePath());
    if (enabled) SetTimer(owner, Timer, Due() ? 4500 : 1800000, nullptr);
  } catch (...) { enabled = false; }
}

struct ModalGuard {
  ModalGuard() { dialogOpen = true; }
  ~ModalGuard() { dialogOpen = false; }
};

static void StartCheck() {
  if (worker.joinable()) return;
  complete = false;
  worker = std::jthread([](std::stop_token token) {
    result = ctspaces_update::Check(token);
    complete.store(true, std::memory_order_release);
  });
}

struct Progress {
  std::jthread &thread;
  std::atomic_bool &done;
  bool cancelled = false;
  bool autoClosing = false;
  static HRESULT CALLBACK Callback(HWND hwnd, UINT msg, WPARAM w, LPARAM, LONG_PTR data) {
    auto &self = *reinterpret_cast<Progress *>(data);
    if (msg == TDN_CREATED) {
      SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 30);
    } else if (msg == TDN_TIMER && self.done.load(std::memory_order_acquire)) {
      self.autoClosing = true;
      PostMessageW(hwnd, TDM_CLICK_BUTTON, IDCANCEL, 0);
    } else if (msg == TDN_BUTTON_CLICKED && w == IDCANCEL && !self.autoClosing) {
      self.cancelled = true;
      self.thread.request_stop();
      if (self.done.load(std::memory_order_acquire)) return S_OK;
      SendMessageW(hwnd, TDM_SET_ELEMENT_TEXT, TDE_MAIN_INSTRUCTION,
                   reinterpret_cast<LPARAM>(L"Cancelling update\u2026"));
      return S_FALSE;
    }
    return S_OK;
  }
  bool Show(HWND owner, const wchar_t *title, const wchar_t *content) {
    TASKDIALOGCONFIG config{sizeof(TASKDIALOGCONFIG)};
    config.hwndParent = owner;
    config.hInstance = g_hInst;
    config.dwFlags = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CALLBACK_TIMER |
                     TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    config.pszWindowTitle = L"ctSpaces";
    config.pszMainIcon = MAKEINTRESOURCEW(IDI_CTSPACES);
    config.pszMainInstruction = title;
    config.pszContent = content;
    config.pfCallback = Callback;
    config.lpCallbackData = reinterpret_cast<LONG_PTR>(this);
    if (FAILED(TaskDialogIndirect(&config, nullptr, nullptr, nullptr)) || !done.load()) {
      cancelled = true;
      thread.request_stop();
    }
    thread.join();
    return !cancelled;
  }
};

static bool Ask(HWND owner, const Offer &offer) {
  TASKDIALOG_BUTTON choices[] = {{100, L"Update"}, {IDCANCEL, L"Later"}};
  const auto title = L"ctSpaces " + offer.DisplayVersion() + L" is available";
  TASKDIALOGCONFIG config{sizeof(TASKDIALOGCONFIG)};
  config.hwndParent = owner;
  config.hInstance = g_hInst;
  config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
  config.pszWindowTitle = L"Update ctSpaces";
  config.pszMainIcon = MAKEINTRESOURCEW(IDI_CTSPACES);
  config.pszMainInstruction = title.c_str();
  config.pszContent = L"You have version " CTSPACES_VERSION_WTEXT L".\n\n"
                      L"ctSpaces will close, download and verify the update, then reopen automatically.";
  config.pButtons = choices;
  config.cButtons = static_cast<UINT>(std::size(choices));
  config.nDefaultButton = IDCANCEL;
  int choice = 0;
  return SUCCEEDED(TaskDialogIndirect(&config, &choice, nullptr, nullptr)) && choice == 100;
}

static void FinishCheck(HWND owner, bool manual) {
  if (result.status == Status::Available) {
    waiting = std::move(result.offer);
  } else {
    waiting.reset();
    if (result.status == Status::Current) RememberCheck();
    if (manual && result.status != Status::Cancelled) {
      const auto message = result.status == Status::Current
          ? L"ctSpaces " CTSPACES_VERSION_WTEXT L" is up to date."
          : result.status == Status::Invalid
              ? L"ctSpaces could not verify this release. Nothing was installed."
              : L"ctSpaces could not reach a public release on GitHub. Try again later.";
      MessageBoxW(owner, message, L"Check for updates", MB_OK | MB_ICONINFORMATION);
    }
  }
}

static void OfferWhenReady(HWND owner, bool manual) {
  if (!waiting || !IsWindow(owner)) return;
  if (!SafeToClose()) {
    if (manual)
      MessageBoxW(owner, L"An update is available. Close client windows, Notes and any open "
                         L"dialogs, then try again. ctSpaces will leave your work open.",
                  L"Update ctSpaces", MB_OK | MB_ICONINFORMATION);
    return;
  }
  if (!manual && !Foreground(owner)) return;
  const bool update = Ask(owner, *waiting);
  if (!IsWindow(owner)) return;
  if (update && !SafeToClose()) return;
  RememberCheck();
  if (update) accepted = std::move(waiting);
  waiting.reset();
  if (update) {
    // Keep the existing exit checks. A cancelled or deferred exit must never
    // cause a later unrelated close to install an update.
    SendMessageW(owner, WM_CLOSE, 0, 0);
    if (IsWindow(owner)) accepted.reset();
  }
}

static void Manual(HWND owner) noexcept {
  if (dialogOpen || accepted) return;
  ModalGuard guard;
  try {
    if (!enabled) {
      MessageBoxW(owner, L"Check for updates from your installed ctSpaces shortcut.",
                  L"Check for updates", MB_OK | MB_ICONINFORMATION);
      return;
    }
    StartCheck();
    Progress progress{worker, complete};
    if (!progress.Show(owner, L"Checking for updates\u2026", L"Looking for a newer release on GitHub.")) return;
    FinishCheck(owner, true);
    OfferWhenReady(owner, true);
  } catch (...) {
    MessageBoxW(owner, L"The update check could not finish. Try again later.",
                L"Check for updates", MB_OK | MB_ICONWARNING);
  }
}

static void Tick(HWND owner) noexcept {
  if (!enabled || dialogOpen || accepted) return;
  ModalGuard guard;
  try {
    if (worker.joinable()) {
      if (!complete.load(std::memory_order_acquire)) return;
      worker.join();
      FinishCheck(owner, false);
    } else if (!waiting && Due()) {
      if (!Foreground(owner)) {
        SetTimer(owner, Timer, 10000, nullptr);
        return;
      }
      StartCheck();
      SetTimer(owner, Timer, 500, nullptr);
      return;
    }
    if (waiting) OfferWhenReady(owner, false);
    if (IsWindow(owner)) SetTimer(owner, Timer, waiting ? 5000 : 1800000, nullptr);
  } catch (...) {
    if (IsWindow(owner)) SetTimer(owner, Timer, 1800000, nullptr);
  }
}

static void Shutdown(bool normalExit) noexcept {
  if (worker.joinable()) {
    worker.request_stop();
    worker.join();
  }
  if (!normalExit || !accepted) return;
  try {
    Status status = Status::Unavailable;
    std::atomic_bool done = false;
    Bytes app;
    std::jthread download([&](std::stop_token token) {
      status = ctspaces_update::Download(accepted->receipt, app, token);
      done.store(true, std::memory_order_release);
    });
    const auto title = L"Updating ctSpaces to " + accepted->DisplayVersion();
    Progress progress{download, done};
    if (progress.Show(nullptr, title.c_str(), L"Downloading and verifying your update\u2026")) {
      if (status == Status::Available && HandOff(*accepted, app)) return;
      MessageBoxW(nullptr, status == Status::Invalid
          ? L"Verification failed. ctSpaces will reopen without installing this download."
          : L"The update could not finish. ctSpaces will reopen your current version. "
            L"You can try again from Help.",
          L"Update stopped", MB_OK | MB_ICONWARNING);
    }
  } catch (...) {
    MessageBoxW(nullptr, L"The update was interrupted. Reopening your current version.",
                L"Update stopped", MB_OK | MB_ICONWARNING);
  }
  try {
    if (LaunchInstalledVersion(g_sDataDir / L"ctSpaces.exe")) return;
  } catch (...) {}
  MessageBoxW(nullptr, L"Please reopen ctSpaces from your usual shortcut.",
              L"Restart ctSpaces", MB_OK | MB_ICONINFORMATION);
}
} // namespace launcher_update
