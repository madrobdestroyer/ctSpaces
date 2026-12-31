#include "GuidedWalkthrough.h"

#include <windows.h>

#include <array>
#include <limits>

namespace guided_walkthrough {
namespace {

// Command IDs intentionally mirror the stable Options-menu IDs without
// including the launcher's private implementation header.
constexpr unsigned kManageClientsCommand = 41400;
constexpr unsigned kGuidedWalkthroughCommand = 41017;
constexpr unsigned kRenameClientCommand = 41012;
constexpr unsigned kCreateShortcutCommand = 41015;
constexpr unsigned kClientTitleFirstCommand = 41016;
constexpr unsigned kCleanupInactiveCommand = 41120;
constexpr unsigned kFirefoxCommand = 42004;
constexpr unsigned kClientNotesCommand = 41020;

const std::vector<Topic> kTopics = {
    {L"welcome", 1, L"Your client spaces", L"Main window",
     L"ctSpaces gives each client a persistent browser profile: separate "
     L"sign-ins, cookies, browsing history, extensions, and session state. "
     L"Each client also has a separate slot for every supported browser.\r\n\r\n"
     L"These are normal browser profiles, not Incognito windows, encrypted "
     L"containers, or security boundaries. Anyone who can access your Windows "
     L"account and ctSpaces data may be able to access their contents.\r\n\r\n"
     L"Choose the gear to manage clients, change Preferences or open Help. "
     L"You can skip this guide at any time. Return through Help > Guided walkthrough or press F1.\r\n\r\n"
     L"This walkthrough is read-only. Moving through it never opens a browser, "
     L"changes a client, or runs the feature being described.",
     0, false},
    {L"create_open", 4, L"Create and open a client",
     L"New tab and the gear > Manage clients",
     L"On New, type part of an existing client name. Click a match or highlight it with Down. "
     L"Check the full name and press Enter or Open. To create a new client, enter a new name, "
     L"choose a browser and select Create. Windows reserves some characters and names.\r\n\r\n"
     L"To set what opens, choose the gear > Manage clients. Select a row on the left. "
     L"Under When I open this client, check the browser profile, Notes or both. Use Change to choose "
     L"the client's browser. Check any saved links you want to open with this client, then choose Save changes. "
     L"The checks beside client names on the left are for sharing and backup.\r\n\r\n"
     L"Open, Enter and clicking a pin use these choices. A client starts with just its browser profile. "
     L"Saved links always open in your regular browser, even when you open them with a client. "
     L"Show brings an open browser window forward.\r\n\r\n"
     L"The client icon in the CLIENT field opens its folder in File Explorer. Leave profile files alone "
     L"while the browser is running.",
     kManageClientsCommand, true, L"Choose what opens with a client",
     L"Open Manage clients and select a row. On the right, choose the client profile, Notes and saved links. "
     L"Save changes. Open or click a pin to use the choices. Saved links always use your regular browser."},
    {L"browsers_restore", 3, L"Browsers and Restore tabs",
     L"Lower-left browser selector and Restore tabs switch",
     L"Manage clients > Change saves a browser for one client when you choose Save changes. "
     L"Use the launcher browser selector to choose Edge, Chrome, Brave or Firefox for the current action. "
     L"Browsers missing from this computer are disabled. A "
     L"client's browser slots are independent; ctSpaces does not merge or "
     L"convert their cookies, history, extensions, or sessions. The same client "
     L"can have Edge and Chrome or Firefox open at the same time.\r\n\r\n"
     L"For an existing slot, Restore tabs is a per-client, per-browser request "
     L"for the next launch. The browser still decides what it can restore. "
     L"Turning it off does not sign out or erase cookies. A newly created slot "
     L"always starts fresh.\r\n\r\n"
     L"When upgrading a client from 5.2, its existing Chromium data stays in "
     L"place and binds to the first Chromium browser used to open it; choose the "
     L"browser you previously used. Firefox selected first receives a clean separate slot "
     L"without binding or moving the existing Chromium data. Later browser "
     L"slots also start clean.",
     kFirefoxCommand, true, L"Firefox & browser slots",
     L"Browser selection already existed in 5.2. Newer releases add Firefox "
     L"and an independent profile slot for every supported browser, so one "
     L"client can use Edge, Chrome, Brave, and Firefox simultaneously without "
     L"sharing sign-ins, cookies, history, extensions, or sessions. Restore "
     L"tabs is now saved separately for each client and browser. When first "
     L"opening a legacy client in Chromium, choose the Chromium browser that "
     L"was previously used; that first open binds the existing data in place. "
     L"Firefox and additional browser slots start separately."},
    {L"sessions", 4, L"Open browser windows",
     L"Tabs across the top, Show, close x, and tab overflow",
     L"Open client windows appear as session tabs. The same client open in two "
     L"browsers can produce tabs with the same client name; ctSpaces tracks the "
     L"browser processes separately. Select a tab or use Show to bring its "
     L"window forward. Drag tabs to reorder them.\r\n\r\n"
     L"The x asks that browser session to close normally. Close all asks every "
     L"tracked client browser to close and leaves the launcher open. It asks "
     L"for confirmation first. Temporary and Default editor windows stay "
     L"open. A browser that refuses to close remains visible as a session. "
     L"Closing ctSpaces "
     L"while client browsers remain open requires confirmation so tracked "
     L"windows are not abandoned accidentally. Extra tabs move into the "
     L"overflow menu. Its first section lists client labels; choose one to show "
     L"that window. Below the divider, choose Close followed by a client label "
     L"to ask that session to close.",
     0, true, L"Reorder open tabs",
     L"Drag open-client tabs left or right to arrange them for the current "
     L"ctSpaces run. This order is intentionally temporary and is not restored "
     L"the next time the launcher starts. Open-session tabs now use clean, "
     L"client-only labels rather than adding a browser suffix. Those are "
     L"organization and presentation improvements, not a replacement for the "
     L"existing session workflow: selecting a tab, using Show, closing a "
     L"session, and using the overflow menu were already available."},
    {L"pins_shortcuts", 4, L"Favorites, links, and shortcuts",
     L"Pushpin, pinned-client menu and Manage clients",
     L"Pin an existing client for quick access; click the pushpin again to "
     L"unpin it. Unpinning removes only the favorite, not client data. You can "
     L"keep up to eight pinned clients; four are shown "
     L"directly and the rest are in overflow. Drag visible pins to reorder them, "
     L"or drag a pin onto the Windows Desktop to create that client's shortcut.\r\n\r\n"
     L"Click a pin to use that client's saved opening choices. Right-click a pin and choose Select client "
     L"to fill the CLIENT field without opening anything. Open client uses the same choices as a click. "
     L"Restore tabs changes the preference for the selected browser without starting it.\r\n\r\n"
     L"Use Add link on the launcher or Edit links in Manage clients to save a web address for one client "
     L"or all clients. Saved links and links in Notes open in your regular browser. Use them for documentation, "
     L"sign-in pages and tickets. The pin menu's Open copied link sends a copied web address to the isolated "
     L"client browser. Use that command only for a client's own sites. "
     L"Other clipboard text is ignored. If that client's isolated Firefox "
     L"session is already open, Firefox cannot accept another command-line URL; "
     L"ctSpaces brings the window forward and does not open the copied link.\r\n\r\n"
     L"In Manage clients, select a row and open the ... menu for Create desktop shortcut. "
     L"A desktop shortcut opens the client profile using the browser chosen when you created it. "
     L"Its visible name is exactly <client name>.lnk. Recreate it to change the browser; "
     L"ctSpaces updates only its verified managed shortcut. A shortcut request "
     L"hands off to an already-running ctSpaces instead of starting a second "
     L"launcher. Launcher and client/browser taskbar identities remain separate.",
     kCreateShortcutCommand, true, L"Links, shortcuts & ordering",
     L"For a client's own website, copy the complete HTTP or HTTPS address. Right-click a pin and "
     L"choose Open copied link. For work-account sites use saved links in your regular browser. Other "
     L"clipboard text is ignored. If that isolated Firefox session is already "
     L"open, it cannot accept another command-line URL, so ctSpaces only brings "
     L"it forward.\r\n\r\n"
     L"Choose Create desktop shortcut from the pin's right-click menu, or drag "
     L"the pin to the Windows Desktop. The resulting <client name>.lnk records "
     L"the browser selected when it is created. Visible pins can also be dragged "
     L"left or right, and their new order is saved."},
    {L"temporary_default", 2, L"Temporary and starter profiles",
     L"Temporary button and Preferences > Edit default profile",
     L"Temporary opens a disposable profile. Only one temporary profile exists "
     L"at a time. ctSpaces removes it after it closes when Windows releases its "
     L"files; locks can delay cleanup, and deletion is not a secure erase. Do "
     L"not do important work or store credentials there.\r\n\r\n"
     L"Default is a reusable Chromium starter profile for future client browser "
     L"slots. Editing it does not change existing clients, and Firefox does not "
     L"use it. After the Default browser closes, Save retains intended starter "
     L"bookmarks, bookmark favicons, and extension packages while excluding "
     L"private cookies, logins, history, and sessions. No/Discard leaves the "
     L"previous saved Default unchanged. Saved changes affect new profiles only. "
     L"Never sign a real client into Default.",
     0, false},
    {L"identity", 4, L"Icons and window titles",
     L"Manage clients > ... > Profile icon and Preferences",
     L"Select a client row, open the ... menu, then select Profile icon. The same icon represents this client "
     L"across browser slots, supported live windows and managed shortcuts. Choose icon uses a local image. "
     L"Auto-fetch icon asks for a domain and sends it to Google's favicon service. Use Choose icon if you prefer "
     L"to keep the domain private. Remove custom icon asks for confirmation, then returns the selected existing "
     L"client to the default icon and refreshes supported open windows without "
     L"removing browser data.\r\n\r\n"
     L"Under Preferences, Client name first in window titles prefixes supported browser and "
     L"Alt+Tab titles, making many open client windows easier to distinguish.",
     kClientTitleFirstCommand, true, L"Client-first window titles",
     L"Turn on Client name first in window titles to prefix supported browser "
     L"captions with the client name. The same client-first caption appears in "
     L"supported Alt+Tab entries, making many simultaneous client windows "
     L"easier to identify. Supported windows that are already open are updated "
     L"when the setting changes. Client icons were already available; this adds "
     L"the title option."},
    {L"organize", 3, L"Rename and archive clients", L"Manage clients > ... and Maintenance",
     L"Close every browser for this client first. Select the client row in Manage clients, then use the ... menu. "
     L"Rename client keeps the browser slots, preferences, icon and verified desktop shortcut.\r\n\r\n"
     L"Archive client hides the client from the launcher and keeps its browser data. The Archived filter "
     L"shows hidden clients. To return one to the launcher, choose Maintenance > Restore archived client. "
     L"Keep a separate backup if you need a recovery copy.",
     kRenameClientCommand, true, L"Rename & archive clients",
     L"Use Manage clients > ... to rename or archive a closed client. Restore an archived client "
     L"from Maintenance. Both operations preserve the client's browser profiles."},
    {L"cleanup", 3, L"Cache and permanent deletion", L"Manage clients > ... and Maintenance",
     L"Check Storage for the size of each client. Close the client's browsers, select the row and use ... > "
     L"Clear cache to remove supported temporary browser files. Maintenance > Clean up inactive clients "
     L"shows clients last opened at least three calendar months ago. A client without reliable history "
     L"begins a new tracking period. Delete multiple clients has no waiting period.\r\n\r\n"
     L"Both bulk tools include archived clients, require explicit selection and "
     L"acknowledgement, recheck safety, and skip clients that are open or cannot "
     L"be verified. Deleting a client permanently removes all browser profiles "
     L"for it, including cookies, logins, bookmarks, history, extensions, and "
     L"sessions, plus managed metadata. Existing backup files and retained "
     L"Sites_PreRestore copies are separate and are not removed. Back up first. "
     L"Profile reset is unavailable. A failed or locked deletion "
     L"keeps the identifiers and activity date needed to retry. If the selection "
     L"window cannot open, nothing is deleted. If the results window fails, the "
     L"summary is shown through fallback messages.",
     kCleanupInactiveCommand, true, L"Two bulk-delete tools",
     L"Manage clients > Maintenance includes Clean up inactive clients and Delete multiple clients. "
     L"The first uses a three-month inactivity threshold. The second allows immediate selection. Both include "
     L"archived clients and require acknowledgement before permanent deletion. Back up first."},
    {L"backup_restore", 5, L"Share, back up and restore",
     L"Gear > Manage clients > Share, Import setup or Restore backup",
     L"To give a teammate your client list, open Manage clients, check clients on the left and choose Share > Setup only. "
     L"The .ctsetup file includes names, icons, browser choices, favorites and bookmarks, and ctSpaces links. "
     L"Use Review to leave out private sites. Open with client lets you suggest links like a client documentation page. "
     L"Review the full addresses before sending the file.\r\n\r\n"
     L"On the receiving PC, choose Import setup and select the file. Add new clients skips existing names. "
     L"Have some of the clients already? Choose Add + update to add missing clients and update links for existing clients "
     L"in one import. Check the Action column. Only new clients get bookmarks, icons and browser choices.\r\n\r\n"
     L"Choose Links only to update just the matching clients. If all clients are already here and the setup contains links, "
     L"this tab opens first. Review links and choose Update links. Existing profiles, bookmarks and Notes stay in place. "
     L"Existing addresses are reused. A different address with the same name gets a number.\r\n\r\n"
     L"Open with client is off by default on import. To use it, review the suggested addresses and select Use checked links. "
     L"Existing startup choices stay in place. Nothing opens during import. Approved links use your regular browser.\r\n\r\n"
     L"Bookmarks appear in their original browser folders when you first open that browser. Saved ctSpaces links "
     L"open in your regular browser. Each new client needs a fresh sign-in. Setup leaves out Notes, passwords, "
     L"cookies, history and sessions.\r\n\r\n"
     L"To move or recover full profiles, close the selected browsers and choose Back up selected or Share > Full "
     L"profile backup. The .7z includes Notes, saved links, opening choices and private browser data. Store it "
     L"privately. It is unencrypted. You may need to sign in again after moving.\r\n\r\n"
     L"Close all client browsers before Restore backup. Merge adds missing clients. For matches choose Keep current, "
     L"Replace this client or Keep both. Replace all removes clients absent from the backup from the active list. "
     L"Replaced profiles move to a recovery folder first.",
     kManageClientsCommand, true, L"Add clients and update links together",
     L"In Manage clients > Import setup, choose Add + update for a mix of new and existing clients. "
     L"Existing profiles, Notes, bookmarks and startup choices stay in place. "
     L"Review Open with client to approve extra links in your regular browser."},
    {L"appearance", 3, L"Themes and keyboard",
     L"Preferences > Themes and standard keyboard navigation",
     L"The Themes dialog previews a selection immediately. Apply saves it; "
     L"Cancel restores the theme that was active when the dialog opened.\r\n\r\n"
     L"Use Tab and Shift+Tab to move through controls, arrow keys in lists, and "
     L"Enter in the client field to launch. Press F1 from the main window to "
     L"open this walkthrough at any time. Right-click editable fields for Undo, "
     L"Cut, Copy, Paste, Delete, and Select All. Read-only result fields offer "
     L"Copy and Select All; normal shortcuts and international input still work.",
     0, true, L"Improved themed popups",
     L"Existing themes now apply more consistently to About, cleanup selection "
     L"and results, secondary dialogs, and context and overflow menus. Empty "
     L"cleanup results stay compact while detailed results remain readable and "
     L"scrollable. Editable fields now provide a standard right-click menu with "
     L"Undo, Cut, Copy, Paste, Delete, and Select All; read-only result fields "
     L"offer Copy and Select All. These are usability improvements to existing "
     L"themes and workflows, not a claim that themes themselves are new."},
    {L"updates", 4, L"Guides and feature updates",
     L"Gear > Help > Quick tour, Guided walkthrough or What's new",
     L"Guided walkthrough always opens the full topic list, so you can replay "
     L"the guide or jump directly to a subject. What's new uses shorter, "
     L"change-focused summaries instead of presenting an entire guide chapter "
     L"as new.\r\n\r\n"
     L"A dot and (New) identify unread additions or improvements. Next or Done "
     L"marks only the current page as read. Skip, Close, Escape and the window "
     L"X leave it unread. Return to Help or press F1 to reopen the guide.\r\n\r\n"
     L"Quick tour highlights launcher controls and shows examples. Back, Next, Skip, Done, Escape and close "
     L"only navigate or exit the tour. Neither guide performs the client actions it describes.",
     kGuidedWalkthroughCommand, true, L"Guides & visual tour",
     L"Find both guides in Help. Quick tour highlights the launcher and illustrates Manage clients, sharing "
     L"and backup. Guided walkthrough includes detailed instructions. Press F1 to return at any time."},
    {L"client_filter", 1, L"Find a client while typing", L"CLIENT field",
     L"Type part of the name, then use Down to fill in a matching client or click the match. "
     L"Check the full name beside Open and press Enter. Press Escape to dismiss the list. "
     L"Check that the button says Create before creating a new client.",
     0, true, L"Find clients by part of a name",
     L"Type part of the name and press Down or click a result. Check the completed name before pressing Enter."},
    {L"close_all", 1, L"Close all browser sessions",
     L"Close all beside the open-session tabs",
     L"Close all asks for confirmation, then asks each tracked client browser "
     L"to close normally and keeps ctSpaces open. It leaves Temporary and "
     L"Default editor windows open. Sessions disappear as browsers close. If "
     L"one browser does not respond or refuses to close, its session remains "
     L"available. The tour only highlights the button; it never presses it.",
     0, true, L"Close all browser windows",
     L"Use Close all to ask every tracked client browser to close while the "
     L"launcher stays open. After confirmation, each browser receives a "
     L"normal close request. Temporary and Default editor windows stay open; "
     L"any session that remains open stays in the launcher."},
    {L"client_notes", 4, L"Keep notes for a client",
     L"Notes beside Close all or Manage clients > View Notes",
     L"Choose Notes on the launcher or select a client in Manage clients and choose View Notes. "
     L"Use the searchable client picker to switch notebooks. Notes stay local "
     L"to their owning client and use the current light or dark theme. "
     L"Use + to open an Untitled tab immediately and double-click a tab to change "
     L"its name. Each tab has separate notes. Use the toolbar for headings, "
     L"font size, bold, italic, underline, highlighting, lists, checklists and links. "
     L"Web and ticket links open in your regular browser, outside client profiles. Choose it in More > Link browser. "
     L"Edits and tab names save automatically after a brief typing pause. "
     L"The top-right X finishes any pending save. A save failure appears in the title; "
     L"your draft stays open to retry or copy. Details shows ticket, status and tags. "
     L"Templates and Snippets can be created and edited directly. All notes finds "
     L"saved notes; closing a tab does not delete them. Trash restores deleted notes "
     L"with no automatic expiry. Notes are local files and are not "
     L"encrypted, so avoid putting secrets in them. Notes travel with the "
     L"client when it is renamed, archived, restored, backed up, or restored "
     L"from backup. Deleting the client removes its notes too.",
     kClientNotesCommand, true, L"Client Notes",
     L"Client Notes now lets you close and reopen tabs without losing notes. "
     L"Open Notes beside Close all and use one searchable client picker. "
     L"All notes searches saved notes; Trash offers recovery without automatic expiry. "
     L"Use Details for ticket, status and tags; templates and snippets have direct editors. "
     L"Links open in your regular browser. More offers searchable actions. "
     L"Edits autosave, undo survives tab switches, and the theme-based editor "
     L"remembers its size without a footer."},
};

bool IsMissingPathError(DWORD error) {
  return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

bool KnownProfilePathIsAbsent(const std::filesystem::path &path) {
  SetLastError(ERROR_SUCCESS);
  const DWORD attributes = GetFileAttributesW(path.c_str());
  if (attributes != INVALID_FILE_ATTRIBUTES)
    return false;
  return IsMissingPathError(GetLastError());
}

unsigned ReadUnsigned(const std::filesystem::path &configPath,
                      const std::wstring &key) {
  wchar_t text[32]{};
  const DWORD length = GetPrivateProfileStringW(
      L"guide", key.c_str(), L"", text, static_cast<DWORD>(std::size(text)),
      configPath.c_str());
  if (length == 0 || length >= std::size(text) - 1)
    return 0;

  constexpr auto maximum = (std::numeric_limits<unsigned>::max)();
  unsigned revision = 0;
  for (DWORD index = 0; index < length; ++index) {
    if (text[index] < L'0' || text[index] > L'9')
      return 0;
    const auto digit = static_cast<unsigned>(text[index] - L'0');
    if (revision > (maximum - digit) / 10)
      return 0;
    revision = revision * 10 + digit;
  }
  return revision;
}

} // namespace

const std::vector<Topic> &Catalog() { return kTopics; }

bool IsFreshDataFolder(const std::filesystem::path &dataDirectory) {
  if (dataDirectory.empty())
    return false;
  // An absent data folder is the clearest first-run signal.
  SetLastError(ERROR_SUCCESS);
  const DWORD dataAttributes = GetFileAttributesW(dataDirectory.c_str());
  if (dataAttributes == INVALID_FILE_ATTRIBUTES) {
    return IsMissingPathError(GetLastError());
  }
  if ((dataAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
      (dataAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
    return false;
  }

  return KnownProfilePathIsAbsent(dataDirectory / L"config.ini") &&
         KnownProfilePathIsAbsent(dataDirectory / L"Sites") &&
         KnownProfilePathIsAbsent(dataDirectory / L"Default") &&
         KnownProfilePathIsAbsent(dataDirectory / L"Temp");
}

State LoadState(const std::filesystem::path &configPath) {
  State state;
  state.readRevisions.assign(kTopics.size(), 0);
  if (configPath.empty() ||
      config_persistence::InspectConfigFile(configPath) !=
          config_persistence::ConfigFileState::Regular) {
    return state;
  }
  state.welcomeHandled = config_persistence::ReadIniBoolean(
      configPath, L"guide", L"welcome_handled");
  state.welcomePending = config_persistence::ReadIniBoolean(
      configPath, L"guide", L"welcome_pending");
  for (size_t index = 0; index < kTopics.size(); ++index) {
    state.readRevisions[index] =
        ReadUnsigned(configPath, L"read_" + std::wstring(kTopics[index].id));
  }
  return state;
}

bool IsUnread(const State &state, size_t topicIndex) {
  return topicIndex < kTopics.size() &&
         (topicIndex >= state.readRevisions.size() ||
          state.readRevisions[topicIndex] < kTopics[topicIndex].revision);
}

bool HasUnreadAnnouncement(const State &state) {
  for (size_t index = 0; index < kTopics.size(); ++index) {
    if (kTopics[index].announce && IsUnread(state, index))
      return true;
  }
  return false;
}

std::vector<size_t> AllTopicIndices() {
  std::vector<size_t> indices;
  indices.reserve(kTopics.size());
  for (size_t index = 0; index < kTopics.size(); ++index)
    indices.push_back(index);
  return indices;
}

std::vector<size_t> UnreadAnnouncementIndices(const State &state) {
  std::vector<size_t> indices;
  for (size_t index = 0; index < kTopics.size(); ++index) {
    if (kTopics[index].announce && IsUnread(state, index))
      indices.push_back(index);
  }
  return indices;
}

std::vector<config_persistence::IniMutation> WelcomePendingMutations() {
  return {{L"guide", std::wstring(L"welcome_pending"), std::wstring(L"1")}};
}

std::vector<config_persistence::IniMutation> WelcomeHandledMutations() {
  return {{L"guide", std::wstring(L"welcome_handled"), std::wstring(L"1")},
          {L"guide", std::wstring(L"welcome_pending"), std::wstring(L"0")}};
}

std::vector<config_persistence::IniMutation>
ReadTopicMutations(const State &state, size_t topicIndex,
                   bool alsoHandleWelcome) {
  std::vector<config_persistence::IniMutation> mutations;
  if (alsoHandleWelcome) {
    mutations = WelcomeHandledMutations();
  }
  if (topicIndex < kTopics.size() && IsUnread(state, topicIndex)) {
    mutations.push_back(
        {L"guide", L"read_" + std::wstring(kTopics[topicIndex].id),
         std::to_wstring(kTopics[topicIndex].revision)});
  }
  return mutations;
}

void ApplyWelcomePending(State &state) { state.welcomePending = true; }

void ApplyWelcomeHandled(State &state) {
  state.welcomeHandled = true;
  state.welcomePending = false;
}

void ApplyTopicRead(State &state, size_t topicIndex) {
  if (topicIndex >= kTopics.size())
    return;
  if (state.readRevisions.size() < kTopics.size())
    state.readRevisions.resize(kTopics.size(), 0);
  // Never downgrade a future revision written by a newer build.
  if (state.readRevisions[topicIndex] < kTopics[topicIndex].revision)
    state.readRevisions[topicIndex] = kTopics[topicIndex].revision;
}

} // namespace guided_walkthrough
