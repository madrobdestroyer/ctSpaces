// Kept under the original name for compatibility with saved ctSpaces-workspace
// records. Manage clients edits these selections. All normal Open actions use
// the same launch path, and only the regular work browser receives saved URLs.
namespace workspace_ui {
using namespace client_workspace;
using client_links_ui::Books;
static void Alert(HWND owner,const std::wstring &message) {
  MessageBoxW(owner,message.c_str(),L"Open client",MB_OK|MB_ICONWARNING);
}

static bool Available() {
  return g_bUiEnabled && !g_isLaunchInFlight.load() && !g_bClientNotesBusy.load() &&
         !g_bCleanupBusy.load() && !g_bCloseAllClientsPending;
}

struct State {
  Books books;
  Menu items;
  Record record;
  Selection initial;
  BrowserKind browser=BrowserKind::Edge;

  // A modal editor or a Notes save prompt can pump messages. Never apply its
  // checkmarks to another client, a replaced folder or newly edited links.
  bool StillCurrent(HWND owner) const {
    Books fresh;
    Record now;
    std::wstring why;
    if(!Available() || !client_links::Equal(books.client,client_links_ui::Current()) ||
       !fresh.LoadBoth(books.client,why) || !books.Unchanged(fresh) ||
       !Load(fresh.local,now,why) || record.original!=now.original) {
      Alert(owner,why.empty()?L"The client or its settings changed. Review the choices in Manage clients.":why);
      return false;
    }
    return true;
  }


  void Open() const {
    // Validate every chosen link and the one work browser before opening
    // anything. Shell dispatch never receives a client/profile argument.
    const auto workBrowser=initial.rows.empty()?std::nullopt:NotesLinkBrowser();
    fs::path executable;
    if(workBrowser) {
      executable=GetBrowserExecutable(*workBrowser);
      if(!IsExactBrowserExecutable(executable,*workBrowser)) {
        Alert(g_hGui,L"Your regular browser is unavailable. Choose an installed browser in Configure links or Notes.");
        return;
      }
    }
    for(size_t i:initial.rows) {
      const auto &url=items[i].link.url;
      if(!client_links::ValidUrl(url) || !IsValidWebUrl(url) || !ValidNotesUrl(url)) {
        Alert(g_hGui,L"Check the selected web addresses in Configure links.");return;
      }
    }
    if(!StillCurrent(g_hGui))return;
    if(initial.notes) {
      // The existing Notes path owns unsaved work, recovery and client switches.
      // If the user cancels that switch, stop before dispatching anything else.
      if(g_hNotesWindow && !IsWindowEnabled(g_hNotesWindow)) {
        SetForegroundWindow(GetLastActivePopup(g_hNotesWindow));return;
      }
      ShowClientNotes(books.client);
      const auto *notes=g_hNotesWindow?reinterpret_cast<ClientNotesDialogState *>(
          GetWindowLongPtrW(g_hNotesWindow,DWLP_USER)):nullptr;
      if(!notes || !client_links::Equal(notes->clientName,books.client) ||
         !client_links::Equal(notes->clientRoot.native(),books.local.path.parent_path().native()) ||
         !StillCurrent(g_hGui))return;
    }
    for(size_t i:initial.rows) {
      if(!Available() || !client_links::Equal(client_links_ui::Current(),books.client) ||
         !DispatchExternalUrl(g_hGui,items[i].link.url,workBrowser,executable))return;
    }
    // Launch last because a new profile disables the UI until startup finishes.
    if(initial.profile && (initial.rows.empty() || StillCurrent(g_hGui)))OpenPinnedClient(books.client,browser);
  }
};

} // namespace workspace_ui

static BrowserKind BrowserForClient(const std::wstring &name) {
  if(name.empty() || (g_browserOverridden && client_links::Equal(name,g_browserChoiceClient)))
    return g_selectedBrowser;
  fs::path root;
  if(!TryGetSafeClientProfilePath(name,root))return g_selectedBrowser;
  return static_cast<BrowserKind>(client_setup::Browser(root,static_cast<unsigned>(g_selectedBrowser)));
}

// Return false only for a normal profile-only launch. If a saved selection
// changed, do not silently launch an unchecked profile or a substituted link.
static bool OpenConfiguredClient(const std::wstring &name,BrowserKind browser) {
  using namespace workspace_ui;
  static bool busy=false;
  if(busy || !Available())return true;
  busy=true;
  struct Reset {bool &flag;~Reset(){flag=false;}} reset{busy};
  try {
    fs::path folder;
    if(!IsExistingClientProfile(name) || !TryGetSafeClientProfilePath(name,folder))return false;
    if(GetFileAttributesW((folder/client_workspace::fileName).c_str())==INVALID_FILE_ATTRIBUTES &&
       GetLastError()==ERROR_FILE_NOT_FOUND)return false;
    State state;
    std::wstring why;
    if(!client_links::Equal(client_links_ui::Current(),name) ||
       !state.books.LoadBoth(name,why) || !client_workspace::Load(state.books.local,state.record,why)) {
      Alert(g_hGui,why.empty()?L"Select the client again before opening it.":why);
      return true;
    }
    state.browser=browser;
    state.items=state.books.Menu();
    state.initial=client_workspace::Resolve(state.record,state.items);
    if(state.initial.needsReview) {
      Alert(g_hGui,L"This client's startup choices need review. Open Manage clients, check what should open and save changes.");
    } else if(!client_links_ui::displayed.Unchanged(state.books)) {
      RefreshClientLinks();
      Alert(g_hGui,L"The client or its links changed. Check the selected client and try again.");
    } else state.Open();
  } catch(...) {Alert(g_hGui,L"Could not open the selected client safely.");}
  return true;
}

static void OpenClientFromPin(const std::wstring &name) {
  if(!workspace_ui::Available())return;
  // Selecting can rebuild the pin list. Own the name across that operation.
  const std::wstring client=name;
  if(!SelectPinnedClient(client))return;
  const auto browser=BrowserForClient(client);
  if(!OpenConfiguredClient(client,browser))OpenPinnedClient(client,browser);
}
