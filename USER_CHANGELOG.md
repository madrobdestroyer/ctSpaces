# ctSpaces 6.3 What's New

## 6.4.0.0 client links, Manage clients and selective restore

- Save client-specific or shared links and open them in your regular work browser.
- Find a client by name or state, see storage and profiles, and select clients for backup or sharing.
- Preview a backup and choose which clients to add, keep or replace. Review the shared links before importing them.
- Choose **Full profile backup** or **Setup only** from Share. A setup includes names, icons, browser choices and optional links. Existing clients stay in place on import.

See the [update instructions](RELEASE_NOTES_6.4.0.0.md) and [transfer guide](docs/CLIENT_LINKS_AND_TRANSFERS.md).

## 6.3.6.0 client search, profile startup and recovery

- Down and Up now fill in the full name of a matching client. Enter opens
  that client once. Previously, the launcher could create a client using
  the partial search text. Escape restores the search and cursor position.
- Edge, Chrome and Brave profiles can open when another program has a folder
  open for writing and ctSpaces can safely update the startup settings. A
  genuine sharing conflict now includes instructions for retrying.
- Notes keeps adjacent links separate, preserves formatting within a caption
  and warns about invisible Markdown labels.
- The launcher checks pasted addresses more consistently and keeps pin and
  overflow targets inside the visible row.
- Restore checks incoming paths before closing Notes. Backup and restore
  failures give more specific information about access and recovery.

See the [update steps and checksums](RELEASE_NOTES_6.3.6.0.md).

## 6.3.5.0 — backup restore repair

- Fix valid `.7z` backups failing during temporary extraction when the restore
  folder adds enough characters to exceed ordinary Windows path limits. Final
  client-folder limits remain checked before existing data is replaced.
- Report the actual extraction operation, Windows error and archive item when
  available; file-creation failures are no longer labeled as checksum failures.
- Handle an extraction allocation failure safely, preserve existing data, and
  allow a fresh restore attempt.
- Existing backup format, client isolation, Notes layout and browser tab-layout
  behavior remain as in 6.3.4.0. See the
  [patch release notes](RELEASE_NOTES_6.3.5.0.md) and
  [validation record](docs/RELEASE_VALIDATION_6.3.5.0.md).

## 6.3.4.0 — cumulative update since 6.1.1.0

This is the change list for coworkers moving from their last shared version,
6.1.1.0. It includes the 6.2 and 6.3 improvements, not just one patch.

- Client Notes is a formatted notebook with reorderable tabs, searchable
  All notes, archive, recoverable Trash, version history and import/export.
  Each notebook stays with its client; shared templates and snippets produce
  independent client notes.
- Use quick capture, editable templates/snippets, ticket details, local status
  and tags, dated work updates, code boxes, tables and HTML handovers.
- Find/Replace, word wrap, Go to line, text counts, Windows spelling review,
  printing/PDF and previewed Markdown interchange are available on demand.
- Notes follows the selected theme, saves quietly and stays available when the
  launcher is minimized or closed to the tray. Client switches reuse its window.
  Save problems retain the draft; snapshots and conflict tools aid recovery.
- Ticket and note links open in a chosen regular PC browser outside client
  profiles. Right-click a link to copy its complete address.
- Choose global Vertical, Horizontal or Keep browser's choice, with a per-client
  Follow global/Vertical/Horizontal override for new windows. Horizontal sets
  the vertical-tab preference to off. To change Edge's layout from ctSpaces,
  bookmark needed old tabs and close the client window normally, turn Restore
  tabs off for the same client/browser, choose Vertical or Horizontal in the
  app, then open it. Restore off starts a new session instead of reopening old
  tabs; other profile data remains. Restore on reopens the saved layout. After
  closing the new window normally, you can enable it for that newly saved session.
- Exclude clients from an all-client backup and follow scanning, compression
  and verification progress. Restore replaces the active collection rather
  than merging it and retains the previous collection in a safety folder.
- Reliability fixes cover client identity, lifecycle/menu ownership, browser
  profile use, rejected edits, save/link preservation and resize/tab behavior.

Back up before updating or downgrading. Saving upgrades notebook storage;
6.1.1.0 cannot read the new notebook format. Browser support/policy and
actual test coverage are described in the
[release notes](RELEASE_NOTES_6.3.4.0.md) and
[validation](docs/RELEASE_VALIDATION_6.3.4.0.md).
The [shareable change list](docs/CHANGES_SINCE_6.1.1.0.md) is written for the team.

## 6.3.3.0 Compact Notes actions

- Find, Snippets, Templates, Details, Status, Link/Open ticket and Add update
  share one compact row below the note heading, with smaller buttons that match
  the Notes toolbar and selected theme.
- Ticket and tag context stays beside the heading. The editor gains a little
  vertical space while retaining its full width.
- The compact client picker, quiet autosave and same-window client switching
  continue to work as before. Existing walkthrough recordings are unchanged.

## 6.3.2.0 Notes header polish

- The client selector uses a left-aligned name and a separate, DPI-scaled
  chevron on the right. Its width fits the name within sensible bounds, and
  long names truncate before the chevron.
- Normal autosave stays quiet. There is no persistent or brief Saved/Saving
  label; a save failure or invalid details still shows a problem indicator.
- Switching clients reuses the actual same Notes window and preserves its
  position, size and maximized state instead of closing and reopening it.
- The approved Notes layout and existing walkthrough recordings remain intact.

## 6.3.1.0 Notes workspace and whole-app review

This is one deliberate patch release after reviewing the Notes design and testing
the full app. Intermediate fixes kept the existing version number.

- Open Notes beside Close all, then switch clients with one searchable picker.
  Each notebook stays with its owning client.
- Keep the document full width. Details and searchable More actions appear on
  demand and dismiss when you click outside; All notes and Trash remain larger
  management windows with search, previews and recovery controls.
- Use templates and snippets you can create and edit directly, quick capture,
  ticket details, status, tags, work logs, bulk actions and readable handover exports.
- Code blocks show their language and monospace source. Ticket and note links
  open through the PC's default browser.
- Drag notes tabs to reorder, use Move tab left/right from their right-click menu,
  or press Ctrl+Shift+PgUp/PgDn. Reopened notes go to the end of their group.
- Notes retains themed colors, compact paragraph spacing, autosave and remembered
  dimensions. Unused Untitled drafts no longer keep consuming names.
- The launcher comes forward when started and can optionally minimize to the tray.

- Fixed delayed browser closure, stale code-box pixels, header click targets and
  inspector focus/dropdown keyboard behavior during whole-app adversarial review.

## Previous 6.2.3.0 Update

- Fixed notes repainting during resizing and removed the unwanted native outer frame.
- The highlighter arrow now offers yellow, green, blue, pink, and no highlight.
- New tabs open immediately as Untitled; rename them whenever convenient.
- Removed the notes footer to give the document more space. Autosave failures appear in the title.
- Kept theme colors, slim ticket tabs, autosave, and remembered window dimensions.

## 6.2.2.0 Update

Client Notes more closely follows the approved visual reference, with shaded tabs and dropdowns, softer separators, refined formatting icons, and a quieter autosave footer. The selected application theme still controls its colors and accent. Large checklist boxes now retain their appearance after saving and reopening. Existing notes and formatting are preserved, along with slimmer ticket tabs and remembered window dimensions.

## Previous 6.2.1.0 Update

Client Notes has a polished window with an integrated title and close X, slimmer ticket tabs, a grouped icon toolbar, themed dropdowns, and a padded writing area. The footer shows autosave status with no Save or Cancel buttons. Use + to add a ticket tab, and double-click or right-click a tab to rename it.

Headings, subheadings, yellow highlights, and larger checklist markers improve readability. Completed tasks receive a strike-through. The window still opens compactly and remembers your preferred size and maximized state.

## Previous 6.2.0.0 Update

The notes editor starts compact and remembers your preferred window size. Its wider ticket tabs, grouped icon toolbar with hover hints, and padded writing area make longer notes easier to work with. The window can be resized or maximized.

Client Notes now has formatted text, named tabs for individual tickets, and autosave. Existing reminders remain in Notes. Use + Ticket to add a separate note and Rename tab to name the work. The toolbar supports headings, font size, bold, italic, underline, highlighting, lists, checklists, links, undo, redo, and clearing formatting. A Saved automatically status and one Close button replace Save and Cancel. Notes continue to follow client rename, archive, backup, and deletion.

The initial ctSpaces 6.0.0.0 milestone consolidated features previously shipped across 5.2 and 5.3. The 6.1 release added client filtering, local notes, and Close All Clients, followed by readable button hints in 6.1.1.0. Existing client spaces, sign ins, bookmarks, icons, browser history, and saved sessions remain intact during the update.

## Previous 6.1.1.0 Update

The Close all hint now has readable text and follows the selected theme at startup and after theme changes. Restore tabs receives the same correction. Browser behavior and client data are unchanged.

## Previous 6.1.0.0 Milestone

1. Close All Clients requests normal browser closure and leaves ctSpaces running. Refused or delayed closes stay tracked without silent forced termination.
2. Typing filters existing client names by any part of the name. The old autocomplete replacement is removed so overlapping new names stay exactly as typed.
3. Client Notes adds a separate themed local reminders window. Notes move with renames, survive archive, are included in full client backups, and are removed with whole client deletion.
4. The full guide, visual tour, and What's new cover the three additions. The runtime ZIP still contains only `ctSpaces.exe`.

## Previous 6.0.4.0 Milestone

- **Responsive cleanup discovery:** Delete Multiple Clients and inactive cleanup
  move intensive profile discovery and validation away from the main window.
  Themed progress and Cancel feedback keep the launcher responsive while the
  existing safety checks continue to run before deletion.
- **No profile format change:** Client and browser profile layout, browser
  behavior, and the read only guide and Quick Tour remain unchanged.

## Previous 6.0.3.0 Milestone

- **Corrected upgrade guidance:** The 20-step Quick tour and its 12 inert illustrations are unchanged. This release separates the change-only What's-new copy from the full guide, removes the Default/starter-profile New marker, and assigns the eight baseline-relative topic titles listed below.
- **Same safety boundary:** The tour never reads the clipboard, creates clients, launches browsers, reorders pins or sessions, runs cleanup/deletion, or changes preferences. It preserves the existing app-only ZIP contract: the runtime archive contains exactly `ctSpaces.exe`.
- **Baseline-relative New topics:** For colleagues whose supplied last-shipped ZIP was 5.2.0.14, the eight announced topics are **Firefox & browser slots**, **Reorder open tabs**, **Links, shortcuts & ordering**, **Client-first window titles**, **Rename & archive clients**, **Two bulk-delete tools**, **Improved themed popups**, and **Guides & visual tour**. These are accumulated post-baseline guidance markers, not claims that every capability first appeared in 6.0.3.0.

## Historical 6.0.2.0 Milestone

The prior release expanded the read-only Quick tour to 20 steps and 12 inert
illustrations. Its release notes remain historical; the current 6.0.3.0
guidance corrects the baseline-relative New-topic labels above.

## Historical 6.0.1.0 Milestone

- **Optional Quick tour:** Start a short tour from Options or the full guide to
  highlight the real CLIENT field, browser selector, primary action, pins,
  session tabs, folder icon, Restore tabs, Temporary, and Options controls.
  Back, Next, Skip, Done, Escape, and close provide navigation without clicking
  a highlighted control or changing selections, browser preferences, sessions,
  pins, Restore tabs, or client data.
- **More complete built-in help:** The existing walkthrough now explains how to
  open a selected client's profile folder, remove a custom icon, unpin a client,
  drag a pin to the Windows Desktop for a shortcut, and use the session overflow
  menu.
- **Clearer pinned actions:** The guide now distinguishes selecting a pinned
  client from opening it and from changing its browser-specific Restore tabs
  setting. These are documentation additions for existing behavior, not new
  client or browser features.
- **Same focused download:** The release ZIP contains only `ctSpaces.exe`;
  guides, source, license notices, and historical reports stay in the repository.

## Previous 6.0.0.0 Milestone (Historical)

- **One current release:** The 6.0 release gathers the launcher, browser isolation, profile-safety, backup, cleanup, client-management, and guided-help work described below under one current version.
- **No new breaking behavior:** Storage locations, client/browser profile layout, update prompts, shortcuts, settings, and supported workflows remain compatible with 5.3.0.10.
- **Same focused download:** The release ZIP contains only `ctSpaces.exe`; guides, source, license notices, and historical reports stay in the repository.

## Previously Shipped In 5.3.0.10 (Historical)

- **Optional guided walkthrough:** A skippable welcome for fresh users and a full guide available later from Options or F1. Existing users and client-shortcut launches are not forced through onboarding.
- **Precise, read-only help:** Jump between topics covering everyday work, browser separation, Default changes, cleanup and backups. The guide explains actions without performing them.
- **Feature update guidance:** What's new and labelled indicators track individual topic revisions, so future changes can be highlighted without repeating the whole tour.
- **Theme and keyboard support:** The walkthrough follows the selected theme and display scale, with keyboard navigation and readable scrollable explanations.

## Previously Shipped In 5.3.0.9 (Historical)

- **Retryable cleanup failures:** A file lock no longer removes the client identifiers needed to retry deletion. Partial cleanup preserves the activity date, so an unsuccessful cleanup does not restart the three-month timer.
- **Cleanup error recovery:** Failure to open a selection dialog deletes nothing and reports the problem. Failure to open a result dialog preserves the complete summary in themed, bounded pages.
- **Display-scale consistency:** Secondary buttons and text menus use the font and scaling of their own window.
- **Safe overlapping work:** The launcher stays disabled until both an in-progress client launch and any Default-profile processing have finished.

## Previously Shipped In 5.3.0.8 (Historical)

- **Clean up inactive clients:** Settings can preview clients that have not been opened for three calendar months and permanently delete only the clients you explicitly acknowledge. The preview includes archived clients, rechecks activity and browser use before deletion, and skips anything open, changed, unsafe, or unverifiable.
- **Delete multiple closed clients:** `Delete Multiple Clients` provides the same multi-selection preview and safety checks without the three-month waiting period. It starts with nothing selected and requires the permanent-deletion acknowledgement before the delete action is enabled.
- **Clearer cleanup results:** Cleanup previews, warnings, confirmations, scrollable results, and the About window now follow the selected theme. Empty results stay compact, detailed results preserve paragraph breaks, and the details text is not selected automatically.
- **Consistent popup menus:** Pinned-client and open-session overflow menus use the selected theme, and the cleanup broom remains visible in light, dark, and selected states.
- **Simpler text-field menus:** Right-click editable client-name and input fields for Undo, Cut, Copy, Paste, Delete, and Select All. Read-only result fields offer Copy and Select All. Availability follows the current selection, clipboard, undo, password, and read-only state; standard keyboard shortcuts and international text input are unchanged.
- **Cleanup idea credit:** About now credits Cameron Kincer for the Client Cleanup Idea.

## Previously Shipped In 5.3 (Historical)

- **Reorder pinned clients:** Drag visible pins left or right. The new order is saved for the next time ctSpaces opens.
- **Clean open-client labels:** Each open-session tab shows only the client name, without a browser suffix or separator. Drag active client tabs into the order that works best for the current session.
- **Open a copied link in the right client:** Copy a website address, right-click a pinned client, and choose `Open copied link`.
- **Clean client desktop shortcuts:** Create one customer-icon shortcut per client from Settings, the pinned-client menu, or by dragging a visible pin onto the Windows Desktop. Its visible label is exactly the client name (`Client.lnk`) and it records the browser selected when created. Recreate it after selecting another browser to update that same managed link. This does not limit the client's independent browser slots or simultaneous different-browser sessions inside ctSpaces.
- **Safe client rename:** Rename a closed client while keeping all of its browser slots, shared customer icon, pinned position, browser-specific Restore tabs choices, and ctSpaces-created client shortcut.
- **Archive inactive clients:** Hide a closed client from the normal list without deleting any browser data. Restore it later from `Archived Clients` in Settings.
- **Easier Alt+Tab identification:** Turn on `Client name first in window titles` to place the client name at the beginning of ctSpaces browser titles.
- **Single-launch shortcut handling:** A client shortcut hands its request to ctSpaces when the launcher is already running instead of opening a second copy.
- **Private starter bookmark icons:** New Chromium spaces keep the intended Default bookmark icons, while unrelated sites visited during Default editing are removed from the saved icon database. Firefox receives a separate clean Firefox profile rather than Chromium starter data. Existing client spaces and their icon history are never changed by this cleanup.
- **Independent browsers for each client:** A client can now keep separate Edge, Chrome, Brave, and Firefox spaces. For example, Client A may have Chrome and Firefox open together without either browser sharing the other's cookies, logins, history, or sessions.
- **Private legacy upgrade:** An existing Chromium profile stays exactly where it is and is bound to its first selected Chromium browser. ctSpaces does not move its private browser data merely to adopt the new multi-browser layout; additional browsers receive separate clean slots.
- **Clean transient spaces:** Default editing and temporary browsing remain one-session-at-a-time operations across every browser. They never reuse a standard client's browser slot.
- **Safer whole-client deletion:** Delete now names and removes the entire client, including every browser slot, only after fresh path/layout checks and a second open-browser check. Shortcut cleanup removes only links verified as ctSpaces-managed and leaves unrelated Desktop shortcuts untouched.
- **Reset fails closed:** Reset remains disabled while its selected-browser destructive behavior awaits separate authorization. It does not silently substitute whole-client deletion.
- **Safer saved settings:** Configuration changes are staged and committed atomically, and Unicode client names remain intact when an older settings file is migrated. If an existing configuration cannot be decoded or read reliably, ctSpaces preserves it instead of treating it as empty and pruning pins, archived clients, or Restore-tabs choices.
- **Hardened starter archives:** Default-profile archive handling rejects unsafe paths, duplicates, Windows device names, links/reparse points, unexpected item types, and excessive declared sizes before committing a sanitized archive.
- **Reliable deep-path rename:** Client and shortcut names are checked against the real Windows path budget. Case-only rename safely preserves even the deepest supported browser-profile files instead of using an overlong temporary name.
- **Fresh browser-use checks:** Rename, archive, Delete, export, and restore inspect every relevant browser profile and fail closed if a process is active or cannot be identified reliably. Restore repeats that check immediately before replacing live client data.
- **Safer updates and shortcuts:** Executables and `.lnk` files are written to verified same-folder stages and committed without overwriting a raced or unrelated item. Failed transactions preserve the prior owned file or report the exact retained path.
- **Reliable existing client shortcuts:** Recreating a ctSpaces-owned client shortcut safely updates its recorded browser and still works correctly when Windows carries the old file's creation time into the replacement.
- **Separate taskbar buttons:** ctSpaces keeps its launcher separate from the client browser opened by a Desktop shortcut, while each client/browser pair retains its own taskbar identity.
- **Reliable live client titles:** Normal Edge and Firefox captions are recognized correctly, and changing `Client name first in window titles` updates browser windows that are already open.

These additions keep the main launcher compact. Rename, archive, shortcut, and title controls live in Settings or the pinned-client right-click menu rather than adding another permanent row of buttons.

The separation provided by ctSpaces is browser-profile isolation for everyday account workflows. It is not an operating-system security sandbox, encryption boundary, or protection from malicious websites or extensions.

## Updating

Close ctSpaces, then run the ctSpaces 6.0 executable and approve the update when prompted. Client browser profiles are stored separately and remain available afterward.

## Previous 5.2 Changes (Historical)

ctSpaces 5.2 refreshed the launcher and improved session, icon, theme, update, and backup reliability.

### Highlights

- **Redesigned launcher:** A compact dark-friendly layout makes it easier to choose a client, see its customer icon, and understand whether ctSpaces will create, open, or show it.
- **Pinned clients:** Favorite clients can be pinned with their customer icons for one-click opening or switching. Right-click a pin to select it, open it, or change its `Restore tabs` setting before launch.
- **More visible favorites:** The Pinned label now sits above the shortcuts, allowing four pinned clients to remain visible before overflow.
- **Integrated client selector:** The customer logo has its own clean space inside the editable client field, keeping long names, typing, and the client list from colliding.
- **Modern client list control:** The dated boxed arrow has been replaced by a subtle themed chevron while keeping the familiar type-or-select behavior.
- **Better spacing:** When no clients are pinned, the unused Pinned/None row disappears and the launcher becomes shorter. Pinned shortcuts return automatically when the first favorite is added.
- **Clearer pin control:** The old bookmark ribbon has been replaced by the angled pushpin used in the new design.
- **Open-client tabs:** Each open client appears in a compact tab. Use the tab to return to that client or close its browser window.
- **Overflow menu:** When several clients are open, extra tabs move into a menu instead of being squeezed together. Clients can also be closed from that menu.
- **Saved client sessions:** Existing clients can reopen their previous browser session, including the tabs they were using.
- **Per-client tab choice:** A new `Restore tabs` switch lets each existing client either reopen its previous tabs or start on a normal new tab. Turning it off does not remove sign-ins, cookies, bookmarks, history, or other saved client data.
- **Browser-close restore:** Closing a client from the browser itself now releases that client cleanly, so tabs can be restored the next time it is opened through ctSpaces. If the browser asks to close all tabs, choosing `Close all` still saves the session used by `Restore tabs`.
- **Temporary browsing:** Temporary spaces always start fresh and are removed after they are closed.
- **Browser choice:** ctSpaces can use Microsoft Edge, Google Chrome, or Brave, and the browser can now be changed directly from the footer.
- **Themes:** Existing themes remain available. New dark choices include Gothic, red-and-black Crimson, Graphite Copper, Black Cherry, Midnight Moss, Ink Blue, and Violet Ash.
- **Softer dark themes:** The modern dark themes now use lighter charcoal surfaces for better visibility while keeping their original accent colors.
- **Clearer wording:** The former `Color` option is now named `Themes` throughout the app.
- **Backup and restore:** All client spaces can be exported to a backup file and restored later.

### Profile Improvements

- Client icons now appear on the client browser window and taskbar.
- Changing a client icon now updates the already-open client browser and taskbar without restarting that client.
- Website icons in bookmarks have been restored.
- Client profiles can be reset more safely. If the reset cannot finish, the existing profile is kept.
- The default new-client profile can still be edited without affecting existing clients.
- New clients start with a normal browser new tab instead of restoring an unrelated session.

### Fixes

- Fixed saved-login and autofill suggestions briefly appearing and immediately closing while browsing in a client space.
- Closing ctSpaces now asks once and closes all open client browsers without making you approve a second close-all-tabs message in every browser window. Each client receives a brief opportunity to save its session and sign-ins first.
- Fixed new clients unexpectedly opening random websites or `about:blank`.
- Fixed bookmark entries showing a generic globe instead of website icons.
- Fixed updates sometimes reporting that ctSpaces was still running after it had been closed.
- Improved the install and update messages so it is clearer whether ctSpaces is being installed, updated, or launched temporarily.
- Fixed client tabs becoming too wide or cramped when several clients were open.
- Vertically centered the client name and rebuilt the selector as one themed surface, preventing Windows from repainting a white outline, hiding the customer logo, or restoring the old dropdown face.
- Removed the extra block that could appear beside the client-list arrow while typing or opening the dropdown.
- Fixed the white native dropdown button reappearing after the list opened by restacking the themed selector after Windows completes each open/close transition.
- Prevented the lower native combo from painting through the overlapping themed selector and editor, which could still leave the entire client field white in 5.1.0.12.
- Tightened the dropdown lane and enlarged its chevron so the right side no longer looks like unused whitespace.
- Added close controls for clients listed in the overflow menu.
- Fixed the Themes picker becoming slow or unresponsive when moving quickly through several themes. Previewing is now lightweight, and the heavier menu and icon updates happen once after Apply.
- Made the Auto-fetch Icon window larger, cleaner, and consistent with the selected theme and Windows display scaling.
- Fixed an intermittent issue where changing an open client's icon saved the new icon but did not immediately update its browser window or taskbar button.
- Fixed the remaining Windows taskbar cache issue so an open client's button is rebuilt with the new icon immediately.
- Fixed a crash or failed update that could occur when replacing an icon while that client's browser was already open.
- Auto-fetch Icon now starts with a blank website field instead of guessing the client name as a `.com` address.
- Icon downloads and conversions are prepared safely before replacing the client's current icon.
- Improved closing behavior so browser sessions and sign-ins have time to save normally.
- Improved backup reliability by preventing a backup while client browser windows are still open.
- Updated the built-in archive engine to 7-Zip 26.02 for current security and reliability fixes.
- Replaced PowerShell backup creation with the built-in 7-Zip engine. New `.7z` backups include a ctSpaces manifest, preserve hidden and very large files, fail if any source file is skipped, and are integrity-tested before being saved.
- Restore now checks archive paths, item count, disk space, CRCs, manifest, and profile count before replacing data. Older `.zip` backups remain restorable, and the previous `Sites` folder is still retained for recovery.

### Simplified Interface

- Removed the ticket-number and screenshot controls that made the launcher feel crowded.
- Kept the client tabs, profile icon, temporary-space button, settings menu, and all previous theme choices.
- Added a single editable client field, a clean pushpin toggle, and a slim pinned row with compact logo-and-name shortcuts.

### Updating To 5.2 (Historical)

Run the new ctSpaces 5.2 file and approve the update when prompted. Your existing client spaces and saved browser information will remain available after the update.
