#include "GuidedWalkthrough.h"

#include <windows.h>

#include <array>
#include <limits>

namespace guided_walkthrough {
namespace {

// Command IDs intentionally mirror the stable Options-menu IDs without
// including the launcher's private implementation header.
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
     L"You can Skip at any time. Reopen the full guide later from Options > "
     L"Guided walkthrough or by pressing F1.\r\n\r\n"
     L"This walkthrough is read-only. Moving through it never opens a browser, "
     L"changes a client, or runs the feature being described.",
     0, false},
    {L"create_open", 2, L"Create and open a client",
     L"New tab: CLIENT field, client icon, browser selector, and Create/Open",
     L"On the New tab, choose a browser, then choose an existing client or type "
     L"a new client name. Create makes that client's browser slot and opens it "
     L"immediately. For an existing client, the button says Open. Pressing Enter "
     L"in the client field performs the same primary action.\r\n\r\n"
     L"ctSpaces rejects reserved, invalid, empty, and overlong names. Check the "
     L"field before creating a client: validation may reject a name or adjust "
     L"characters that Windows cannot use. For an existing client, click the client "
     L"icon at the left of the CLIENT field. File Explorer opens the client "
     L"folder containing all of its browser slots. This is not the Temporary "
     L"button. Do not edit or delete profile files while a client browser is "
     L"open.",
     0, false},
    {L"browsers_restore", 3, L"Browsers and Restore tabs",
     L"Lower-left browser selector and Restore tabs switch",
     L"The browser selector chooses Edge, Chrome, Brave, or Firefox for the "
     L"current client. Browsers not found on this computer are disabled. A "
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
     L"Pushpin, pinned-client right-click menu, and Options",
     L"Pin an existing client for quick access; click the pushpin again to "
     L"unpin it. Unpinning removes only the favorite, not client data. You can "
     L"keep up to eight pinned clients; four are shown "
     L"directly and the rest are in overflow. Drag visible pins to reorder them, "
     L"or drag a pin onto the Windows Desktop to create that client's shortcut.\r\n\r\n"
     L"Click a pinned client to open it in the selected browser, or show its "
     L"existing window. Right-click a visible pin for distinct actions. Select client fills the "
     L"CLIENT field without launching. Open client opens the currently selected "
     L"browser, or shows that client/browser session if it is already open. "
     L"Restore tabs toggles the setting for that client and currently selected "
     L"browser without opening it. The menu can also open a copied http(s) URL; "
     L"other clipboard text is ignored. If that client's isolated Firefox "
     L"session is already open, Firefox cannot accept another command-line URL; "
     L"ctSpaces brings the window forward and does not open the copied link.\r\n\r\n"
     L"Create Desktop Shortcut records the browser selected at creation time. "
     L"Its visible name is exactly <client name>.lnk. Recreate it to change the browser; "
     L"ctSpaces updates only its verified managed shortcut. A shortcut request "
     L"hands off to an already-running ctSpaces instead of starting a second "
     L"launcher. Launcher and client/browser taskbar identities remain separate.",
     kCreateShortcutCommand, true, L"Links, shortcuts & ordering",
     L"Pinning itself is not new. Copy a complete http(s) URL, choose a browser, "
     L"then right-click a pinned client and choose Open copied link. Other "
     L"clipboard text is ignored. If that isolated Firefox session is already "
     L"open, it cannot accept another command-line URL, so ctSpaces only brings "
     L"it forward.\r\n\r\n"
     L"Choose Create desktop shortcut from the pin's right-click menu, or drag "
     L"the pin to the Windows Desktop. The resulting <client name>.lnk records "
     L"the browser selected when it is created. Visible pins can also be dragged "
     L"left or right, and their new order is saved."},
    {L"temporary_default", 2, L"Temporary and starter profiles",
     L"Temporary button and Options > Edit Default profile",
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
     L"Options > client icon and window-title commands",
     L"A custom client icon is shared by that client's browser slots and is "
     L"reflected in ctSpaces, supported live windows, and managed shortcuts. "
     L"Set Profile Icon uses a local image. Auto-fetch Icon asks for a website "
     L"domain and sends the domain you enter to Google's favicon service; use "
     L"Set Profile Icon if that network lookup is not appropriate. Remove "
     L"Custom Icon asks for confirmation, then returns the selected existing "
     L"client to the default icon and refreshes supported open windows without "
     L"removing browser data.\r\n\r\n"
     L"Client name first in window titles prefixes supported browser and "
     L"Alt+Tab titles, making many open client windows easier to distinguish.",
     kClientTitleFirstCommand, true, L"Client-first window titles",
     L"Turn on Client name first in window titles to prefix supported browser "
     L"captions with the client name. The same client-first caption appears in "
     L"supported Alt+Tab entries, making many simultaneous client windows "
     L"easier to identify. Supported windows that are already open are updated "
     L"when the setting changes. Client icons were already available; this adds "
     L"the title option."},
    {L"organize", 3, L"Rename and archive clients", L"Options menu",
     L"Rename Client changes the client's name while preserving its browser "
     L"slots, ctSpaces preferences, icon, and verified managed shortcut. Every "
     L"slot for that client must be closed first.\r\n\r\n"
     L"Archive Client hides a closed client from the normal picker without "
     L"deleting its browser data. Use Options > Archived Clients to restore it "
     L"to the normal list. Archiving is organization, not backup or deletion.",
     kRenameClientCommand, true, L"Rename & archive clients",
     L"Rename a closed client while preserving its browser data, browser "
     L"slots, preferences, custom icon, pinned position, Restore tabs choices, "
     L"and verified managed shortcut. Archive Client hides a closed client from "
     L"the normal picker without deleting its browser data. Options > Archived "
     L"Clients restores it to the normal list. Every browser slot for the client "
     L"must be closed before either operation. Archiving is an organization "
     L"tool, not a backup or deletion."},
    {L"cleanup", 3, L"Cache and permanent deletion", L"Options menu",
     L"Vacuum clears supported browser caches while preserving the client's "
     L"stored profile, including logins and history. Clean Up Inactive Clients "
     L"previews clients not opened for three calendar months; an imported or "
     L"new client without reliable history begins a fresh tracking period. "
     L"Delete Multiple Clients has no inactivity waiting period.\r\n\r\n"
     L"Both bulk tools include archived clients, require explicit selection and "
     L"acknowledgement, recheck safety, and skip clients that are open or cannot "
     L"be verified. Deleting a client permanently removes all browser profiles "
     L"for it, including cookies, logins, bookmarks, history, extensions, and "
     L"sessions, plus managed metadata. Existing backup files and retained "
     L"Sites_PreRestore copies are separate and are not removed. Back up first. "
     L"Reset (Nuke) is intentionally unavailable. A failed or locked deletion "
     L"keeps the identifiers and activity date needed to retry. If the selection "
     L"window cannot open, nothing is deleted. If the results window fails, the "
     L"summary is shown through fallback messages.",
     kCleanupInactiveCommand, true, L"Two bulk-delete tools",
     L"Clean Up Inactive Clients previews clients not opened for three calendar "
     L"months; clients without reliable history begin a fresh tracking period. "
     L"Delete Multiple Clients provides the same explicit multi-selection "
     L"workflow without an inactivity wait.\r\n\r\n"
     L"Both tools include archived "
     L"clients, require acknowledgement, and recheck that each selection is "
     L"closed and safe. Confirmed deletion permanently removes every browser "
     L"slot for the selected clients and cannot be undone; back up first. "
     L"Existing backup files are retained. Single-client Delete and Vacuum "
     L"already existed and are not the announced additions."},
    {L"backup_restore", 1, L"Back up and restore",
     L"Options > Manage clients, Back up clients, Import setup or Restore backup",
     L"Select a client in the launcher and choose Add link. Save a name and web address for this client or for all clients. "
     L"The single links button shows your first link and opens the full menu. Saved links and Test link use the regular "
     L"work browser set in Notes, outside the selected client's browser profile.\r\n\r\n"
     L"In Manage clients, check the clients and choose Share. Setup only saves names, icons, browser choices and optional links "
     L"to a .ctsetup file. Review the addresses for private details. Import setup adds missing clients and skips existing "
     L"ones. Each new client needs a fresh sign-in.\r\n\r\n"
     L"Share > Full profile backup saves the same .7z as Back up selected. Close selected browsers first. It includes Notes, "
     L"links, session files and sensitive browser data. Store it securely. This file is unencrypted. Windows or the browser may prevent "
     L"sign-ins from working on a different PC.\r\n\r\n"
     L"Close all client browsers before Restore backup. Review .7z or older .zip files. Merge adds missing clients and keeps current "
     L"matches unless you choose Replace this client or Keep both. Replace all also removes clients absent from the backup "
     L"from the active collection. Replaced profiles move to a recovery folder first.",
     0, false},
    {L"appearance", 3, L"Themes and keyboard",
     L"Options > Themes, and standard keyboard navigation",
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
     L"Options > Quick tour, Guided walkthrough, or What's new",
     L"Guided walkthrough always opens the full topic list, so you can replay "
     L"the guide or jump directly to a subject. What's new uses shorter, "
     L"change-focused summaries instead of presenting an entire guide chapter "
     L"as new.\r\n\r\n"
     L"A dot and (New) identify unread additions or improvements. Next or Done "
     L"marks only the current page as read; Skip, Close, Escape, and the window "
     L"X leave it unread. Reopen the guide from Options or with F1.\r\n\r\n"
     L"The optional 23 step Quick tour highlights real controls and includes "
     L"thirteen inert illustrations. Back, Next, Skip, Done, Escape, and close "
     L"only navigate or exit the tour. Neither help experience performs the "
     L"client or browser actions it describes.",
     kGuidedWalkthroughCommand, true, L"Guides & visual tour",
     L"Press F1 or choose Guided walkthrough to open optional, read-only help "
     L"that can be skipped and reopened at any time. The 23 step Quick tour "
     L"highlights real launcher controls and contains thirteen inert illustrations; "
     L"it never clicks controls, creates clients, launches browsers, reads the "
     L"clipboard, deletes data, or changes preferences. What's new presents "
     L"short summaries of unread additions and improvements. Next or Done marks "
     L"only the current topic as read, while Skip, Close, Escape, and the window "
     L"X leave it unread. New dots do not mean that every older feature described "
     L"elsewhere in the full guide is new."},
    {L"client_filter", 1, L"Find a client while typing", L"CLIENT field",
     L"Type part of an existing client name in the CLIENT field to narrow "
     L"the choices. The text you typed stays in the field while you browse "
     L"the matches. Choose a match to select it; dismiss the list to keep "
     L"typing or create a new client from the full name you enter. This "
     L"walkthrough does not change the field or select a client.",
     0, true, L"Find clients by part of a name",
     L"The CLIENT picker now narrows existing clients as you type part of a "
     L"name. Browsing results keeps your typed text until you choose a "
     L"match, so you can continue entering a new name without losing it."},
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
     L"Notes beside Close all; one searchable client picker",
     L"Click Notes beside Close all, or open Client Notes from a client's menu. "
     L"Use the searchable client picker to switch notebooks. Notes stay local "
     L"to their owning client and use the current light or dark theme. "
     L"Use + to open an Untitled tab immediately and double-click a tab to change "
     L"its name. Each tab has separate notes. Use the toolbar for headings, "
     L"font size, bold, italic, underline, highlighting, lists, checklists and links. "
     L"Web and ticket links open in the PC's default browser, outside client profiles. "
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
     L"Links open in the PC's default browser. More offers searchable actions. "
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
