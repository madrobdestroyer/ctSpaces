# ctSpaces User Guide

This guide covers ctSpaces 6.5. For setup and version prompts, see
[Installation and updates](INSTALLATION_AND_UPDATES.md). Use **Help → Check for updates** to check for a newer release.

## When just one profile reports Windows error 32

An Edge, Chrome or Brave profile may need its startup settings updated while
other clients are already up to date. Older builds could get stuck at that
step if a different program had a folder open for writing.

Update to **6.5.0.0**, then reopen the same client with the same browser.
If Windows still reports a sharing conflict, close the browser for that
client, wait a few seconds and try again. Leave the client folder and its
`Preferences` file intact. If it keeps happening, record the full message,
the selected browser and the four-part file version for support. You can
omit client names and private paths from a screenshot.

## Links in Notes

Adjacent captions remain separate even when they point to the same web
address. Changing a word's formatting inside a caption keeps the link
together. When importing Markdown, review warnings about empty or invisible
labels and correct them in the source. You can edit an existing address if
it no longer passes validation.

## What ctSpaces Does

ctSpaces opens separate browser profiles for each client. A client may have independent Microsoft Edge, Google Chrome, Brave, and Mozilla Firefox spaces. Each client/browser pair keeps its own:

- Website sign-ins and cookies.
- Browser tabs and session history.
- Bookmarks and website icons.
- Extensions and extension settings.
- Browsing history, site storage, and cached files.

This lets you work with several client accounts without signing out, mixing cookies, or relying on Incognito windows. It also lets the same client use more than one browser when a site works better in a particular browser.

The optional custom client icon is different: it is stored once for the client and shared by all of that client's browser slots.

ctSpaces profiles are normal persistent browser profiles. They are not Incognito windows, operating-system security sandboxes, encrypted containers, or protection from unsafe sites, extensions, processes, or Windows users. ctSpaces disables browser sync when it launches a Chromium profile; Firefox uses its isolated profile arguments without a ctSpaces sync-disable flag.

## Main Window

The launcher is divided into a few compact areas:

- **New tab:** returns to the client selection view.
- **Client tabs:** display only the client name for each space opened by the current ctSpaces session. If one client is open in two browsers, both tabs intentionally use that client name; ctSpaces still tracks each browser slot separately.
- **Overflow button:** appears when all open clients cannot fit. It can show or close hidden client tabs.
- **Pinned row:** shows favorite existing clients as compact customer-icon shortcuts. Left-click one to open it or switch to its open tab, drag pins to reorder them, or right-click one for more choices.
- **Client field:** type any part of an existing name to filter the list, or type an exact new name. Filtering does not complete or replace your text. Choose a result explicitly to use its full name.
- **Pushpin button:** adds or removes the selected existing client from the Pinned row. It stays unavailable for names that have not been created yet.
- **Create button:** appears for a new typed name and creates that client when selected.
- **Open button:** opens the selected client. Pressing Enter in the client field does the same thing.
- **Show button:** appears when an open client tab is selected and brings that browser window forward.
- **Client selector:** keeps the selected client's logo inside the editable name field. Clicking the logo opens that client's profile folder in File Explorer.
- **Temporary profile button:** opens a fresh disposable browser profile.
- The gear opens **Manage clients**, **Preferences**, **Help** and **About ctSpaces**. Find themes, browser selection and global tab layout under **Preferences**. **Help** includes Quick tour, Guided walkthrough and What's new.
- **Browser selector:** shows the browser used for the next launch and opens the browser menu directly. Changing it selects another independent browser slot; it does not convert or share the current slot.
- **Restore tabs switch:** controls whether the selected existing client/browser slot reopens its previous tabs the next time that slot is launched. It is unavailable for a new client name.

## Open A New Client

1. Select the `New` tab.
2. Type a client name in the Client Profile field.
3. Select `Create` or press Enter.
4. For Edge, Chrome, or Brave, ctSpaces creates the new browser slot from the Chromium Default profile template. For Firefox, it creates a separate clean Firefox profile.
5. The browser opens a normal new tab.

A brand-new client/browser slot does not restore the Default editor's old tabs or another client or browser's session.

## Open An Existing Client

1. Type part of the name and press **Down**, or click a matching client.
2. Check that the full name appears and the button reads **Open**.
3. Press **Enter** or select **Open**.

Existing standard clients request their previous browser session by default, so tabs from their last normal shutdown can reopen. The browser ultimately decides what can be restored.

Only one instance of the same client/browser pair can be opened through one ctSpaces launcher at a time. The same client may be open in different browsers simultaneously, such as Client A in both Chrome and Firefox.

## Filter Clients

Type any part of a client name in the Client field. Matching is not case sensitive. For example, `cme` matches `Acme`, `Acme West`, and `North Acme`. Archived clients remain hidden from this list.

Press **Down** to fill in the first match. **Down** again moves to the next
match. **Up** moves back. If you start with **Up**, the last match appears.
You can also click a name. **Enter** opens the client shown in the field.
Press **Escape** while using the arrows to restore `cme` and the original
cursor position.

If the button reads **Create**, pressing **Enter** can create a new client
with the text in the field. To create `Acme New`, type the full new name
and choose **Create**. The update leaves any profiles created by an earlier
version in place.

## Client Notes

**Quick note** in **Manage clients → …** or a pinned client's menu captures plain text with an
optional title and autosaves it into that client's notebook. **More … / Ctrl+K**
searches commands with hints. Use it for snippets, status/tags, dated work log
updates, and a readable handover export. **All notes** combines search and filters,
offers four sort orders, and lets you select several notes for one action. The
[Notes productivity guide](NOTES_PRODUCTIVITY.md) explains these flows and their scope.

The main window has a **Notes** button beside **Close all**. It opens the selected
client or returns to your last notebook. Notes uses the launcher's themed rounded
controls, client icons and accent colour. Small action icons keep their text labels.
Inside Notes, there is one client picker:
click the client name, then type to search every active client. Pinned and recent
clients appear first, with up to eight matches. Use arrow keys and Enter, or click
a client. Switching saves the original notebook before opening the destination;
a failed save keeps the original notebook and its draft open.

The full-width editor has slim tabs. The selected tab names the note; double-click
it to rename it, or hover for its full name. Ticket/tag context appears on a small
separate line only when supplied. Notes without that metadata get the space back.
One compact row above the editor contains **Find**, **Snippets**, **Templates**,
**Add update**, **Format**, and **Details**. A small status icon and label appear
beside Details: a magnifier for Investigating, a clock for Waiting, a flag for
Follow-up, or a circled check for Resolved. The indicator is read-only; use
**Details** to change status, tags or ticket information. **No status** hides it.
The ticket reference above the row opens a linked ticket when it has a URL.
A number without a URL is plain read-only information; edit it in **Details**.
An unlinked note has no redundant Link ticket control.
Normal autosave has no status message; only save problems or invalid details are
shown. **Details** combines ticket number, ticket URL, local status, and tags.
Valid changes save automatically. Status organizes work locally and does not
synchronize a ticketing system. **Open ticket** opens a linked URL in your chosen
regular PC browser outside client profiles. In **Details**, use **Open links in**
directly below the ticket URL to choose that browser once for all note links.
The dropdown shows the current choice; **More > Link browser** is also available.

**Switch client**, **Details**, and **More …** are temporary panels. Click outside
one or press Escape to dismiss it without resizing the editor. More supports
searching actions by name or description (Ctrl+K). Invalid details are not written;
reopening Details keeps their unfinished fields while that notebook remains open.

**Templates** lets you create, edit, save and use reusable starters directly.
**From current note** optionally copies the current note into a new template draft.
**Snippets** also has **New snippet**, a direct content editor, **Save snippet** and
**Insert in note**. **From selection** captures selected text, or the whole note if
nothing is selected. You can create and edit snippets even with every note tab closed.
Choosing **Code** in the style dropdown opens a language picker and source editor,
then inserts an editable bordered code box with a language caption. Code is text
and is never executed; notebook/history/RTF exports retain the box.

Click **Notes** beside **Close all**, or select an existing client and choose **Manage clients → View Notes**. The notes window uses the selected application theme and remains usable independently of the launcher. It remembers its size and maximized state. Drag an edge or corner to resize, double-click the title area to maximize or restore, and use the top-right **X** to close the window. Autosave needs no footer or Save/Cancel row.

Normal autosave is quiet: Notes does not show a Saved or Saving label. A save
failure or invalid Details draft displays a problem indicator until resolved.
Switching clients keeps the current Notes window position, size and maximized
state; notebook contents still belong to the selected client.

New blank notes use **12-point Normal text**, single line spacing, and no extra
space before or after paragraphs. Blank lines you type or paste remain intact.
Existing notes automatically lose the former four-point gap after normal paragraphs
when opened. Their text, explicit blank lines, font sizes, headings and differently
configured spacing remain intact. The original rich text is retained in version
history and the adjustment uses normal autosave. For other unwanted gaps, select
the affected body paragraphs and choose **Normal text** even if already selected.
That explicit command also applies 12-point text and removes heading size/bold
styling from the selected text. Changing only font size does not change paragraph spacing.

On first use, the compact **How client notes work** overview explains writing, saving, finding notes, tickets, templates and Trash. It offers direct Templates, All notes, Trash, and Walkthrough buttons. Reopen it with **Help** in the notes title area or **More > Help**.

**Trash**, beside **All notes**, opens deleted notes immediately. It is also available in searchable More actions and replaces the old Recently deleted label. Restore returns notes to the notebook. **Delete forever** removes selected notes; **Empty trash** removes all deleted notes for this client, including hidden search results, after confirmation. Notes in Trash have no automatic expiry.

Choose **Help > Step-by-step walkthrough**, or **More > Notes walkthrough**, for fourteen steps with actual example screenshots. Use Next/Back or choose a topic to jump directly to it. The guide explains everyday editing, saved tabs, searching, tickets, templates, transfers, restoring notes, permanent deletion and recovery. It is read-only and never performs the actions it describes. A [walkthrough with screenshots](NOTES_WALKTHROUGH.md) is also available in this documentation.

**+** or **Ctrl+T** opens an Untitled note immediately. Double-click a tab to rename it when useful. Each tab has its own **X**; closing a tab preserves the note in **All notes**. **Ctrl+W** closes the current tab and **Ctrl+Shift+T** reopens the last closed tab in this session. Untouched, empty Untitled drafts are discarded when their tab or the Notes window closes, so their numbers become available again. Renamed notes, written content, and notes with metadata remain saved. Existing saved notes still reserve their names; the next blank note uses the lowest available Untitled number. Closing every tab leaves an empty workspace; **+** and **All notes** remain available.

Right-click a tab to rename, duplicate, pin/unpin, close, close others, close all, archive, or move it to Trash. Drag tabs to reorder within the pinned or unpinned group; an accent line marks where the tab will land. **Move tab left/right** in the right-click menu, or **Ctrl+Shift+PgUp / Ctrl+Shift+PgDn**, moves the active tab one position. Reopening a closed note from All notes or with Ctrl+Shift+T puts it at the end of its group. Choosing an already-open note leaves its position unchanged. When the row fills, the left and right arrows scroll through your open tabs; adding a note reveals its tab without closing earlier notes. Scroll over tabs or use **Ctrl+Tab / Ctrl+Shift+Tab** to navigate; hover for the full name and a reordering hint. Names are unique, up to 64 characters. Open, closed, archived and deleted notes together count toward the 10,000-note limit.

**All notes** and **Trash** remember their separate window dimensions and start in
**This client** scope. The **All clients — search only** scope searches titles,
content, tickets, tags, and client names across independent notebooks. Each result
identifies its client. **Open client** enters that client's notebook; editing,
archive, restore, deletion, and exports happen within an individual notebook.
The combined scope cannot change notes, and switching scopes clears bulk selections.
Deleting one client leaves other clients' notebooks untouched.

**All notes** searches titles, ticket numbers and content, with a preview of the selected result. It initially selects the current note, when that note is in the results. The list shows each note's ticket number and whether it is open, saved with its tab closed, archived or deleted. The preview gives the ticket reference its own line and offers **Open ticket link** when a valid URL is supplied. Its filters show current notes, open tabs, archived notes, Trash, or current and archived notes together. Each view explains what it contains and what its actions do. Restore an archived/deleted note before opening it. **To trash** keeps a recoverable copy; Archive hides a note from the current list.

Trash is this client's trash bin: notes remain indefinitely, with no automatic expiry, until you explicitly confirm **Delete forever** for one note or **Empty trash…** for every deleted note. Empty trash shows the total count and client before confirmation, includes deleted notes hidden by the current search, and permanently removes their revision histories. It leaves current notes, archived notes and other clients' notebooks intact. **No** is the default confirmation choice; a failed save blocks the operation before erasing notes. Deleted notes still count toward the 10,000-note limit. **More > All formatting and window commands** can enable checklist progress in the preview information.

Select text to show a compact formatting palette beside it, or press **Format** to open it at your typing position. The palette provides normal text, headings, subheadings, labeled code blocks, font size, bold, italic, underline, highlighting, bullets, numbering, checklists, links, undo/redo and clearing formatting. It preserves your selection when you use a control. **Escape**, an outside click or scrolling dismisses it; resizing or switching notes also clears it. Formatting takes no permanent space above the document, and **Ctrl+B / Ctrl+I / Ctrl+U** work while the palette is hidden. The highlighter arrow shows color swatches and the selection's current highlight; the marker applies or removes the chosen color. Click a checklist box to toggle completion and strike through its text. Enter continues a checklist with an unchecked item; Enter on an empty item exits it. Tab and Shift+Tab adjust list indentation. Pasting inserts plain text.

**More > All formatting and window commands** adds strikethrough, a timestamp, code style, copying the entire note, and templates for ticket investigations, maintenance, contacts and handover. **Ticket details (optional)** shows creation/edit dates and explains the ticket number and HTTP/HTTPS URL fields. The number labels the note in All notes and can be searched; the URL enables Open ticket link in All notes and More. These fields do not fetch or synchronize ticket data. **Always on top** and optional checklist progress are remembered settings. **Ctrl++ / Ctrl+- / Ctrl+0**, or Ctrl+mouse wheel, change view zoom without changing font sizes. Undo/redo history stays with the active note and the 15 most recently visited open notes. Closing a tab releases its editor and undo history; reopening restores its saved content and cursor. Older open notes restore their document, selection, scroll and zoom when revisited, but start a fresh undo history. This keeps long sessions within Windows' native window-resource limit. The active note, cursor, scroll and zoom persist across window openings.

Use **Ctrl+F** to find text in the active note, **F3 / Shift+F3** for next/previous, and **Ctrl+H** for replacement of the next match or all matches. The temporary search rows offer Match case, Whole word and Wrap, with a match count and inline feedback. Typing a query does not move the caret; Replace all is one Undo action. Escape closes the rows and returns their space to the editor. Right-click the document, or press the Menu key / Shift+F10, for Undo, Redo, Cut, Copy, Paste, and Select all. Right-click directly on a detected URL or labeled link to also see **Open link** and **Copy link address**. Copy link address copies the destination, even when the visible label is different. The ticket link at the top has the same menu. With the caret or selection in a link, the Menu key / Shift+F10 offers these link commands too. Paste inserts plain text. For a labeled web link, select text and choose Link, then enter its label and address. Select that label again to edit it, or use **More > Remove selected link / Copy selected link address**. Each labeled-link occurrence keeps its own address; editing or removing one does not change another occurrence with the same visible caption. Detected HTTP/HTTPS URLs work directly. **All note links**, including tickets, pasted URLs, and labeled links, ask before opening in your chosen regular PC browser, outside client profiles. **More > Link browser** remembers one choice for every client notebook: System default, Microsoft Edge, Google Chrome, Brave or Firefox. Only installed browsers can be selected. This does not change your Windows default browser or the browsers used for client profiles. For example, choose Edge for work links while leaving Chrome as your personal default. If the chosen browser becomes unavailable, ctSpaces reports it rather than opening the link in a different browser.

The searchable **More** panel contains these editing tools. Type a tool's name to find it without adding controls to the main toolbar:

| Tool | Use |
| --- | --- |
| Word wrap | Switch between wrapped prose and horizontally scrolling logs. The remembered choice changes the view, not saved text. |
| Go to line — Ctrl+G | Jump to a logical line number, including deliberate soft breaks and lines within code boxes, independent of visual wrapping. |
| Document information | Read word, character, logical-line and selected-character counts. Counts also appear in Details. |
| Check spelling — F7 | Review prose using installed Windows dictionaries. Select text to limit the review. Corrections require an explicit Change; code, native tables, links and technical tokens are skipped. Also available by right-clicking the document. |
| Print or save as PDF — Ctrl+P | Print the note or its selected text. Choose Microsoft Print to PDF in the Windows printer dialog for PDF output. A separate print copy uses black text on white paper. The native Windows print host does not provide an in-dialog preview for this app. |
| Import Markdown | Preview a UTF-8 .md or .markdown file, then create a separate note in this client. The preview explains unsupported conversions. |
| Export Markdown | Save supported headings, emphasis, lists, checklists, inline code and web links as a portable copy. The preview explains formatting that Markdown cannot retain. Native tables and boxed code require a disclosed text copy. Use RTF for exact formatting or notebook export for metadata and history. |
| Insert table | Add a simple editable table, up to 12 rows and 12 columns. Tab and Shift+Tab move between existing cells without adding rows. Native tables remain intact in RTF and notebook exports. |

Automatic URL detection follows the Windows rich-text editor. If only part of a pasted URL is clickable, use the Link command to save the complete address explicitly; labeled links and ticket URLs retain their full destinations, including Unicode query text.

Text, formatting and note changes save automatically after a brief typing pause. Switching tabs and closing the window flush pending edits. A failed save leaves the draft open and reports the failure in the title. **More > Retry saving**, **Copy entire note**, **Export this note**, and **Resolve save conflict** provide recovery actions. Conflict resolution can preview the latest saved notebook or keep changed drafts as separate recovered copies alongside it. A client rename/archive/delete/restore closes its notes safely first; a failed save blocks that operation.

Crash snapshots are written while editing. On the next opening, ctSpaces offers to recover changed notes from an abandoned session as separate copies. **More > Version history** previews and restores earlier text/formatting. History keeps up to 20 revisions and 32 MiB per note, sampled at most once a minute during editing; explicit restores retain the replaced content. It is a recovery aid, not a complete keystroke log. Undo history is limited to the current notes-window session.

**Import** previews UTF-8 TXT or supported text-only RTF before adding a note. Notebook imports add uniquely named copies, including recovered archived/deleted entries, without replacing existing notes. **Export this note** writes TXT or RTF; **Export client notebook** writes a `.ctn` file including note metadata, links, archived/deleted entries and history. Use notebook export for a complete copy: RTF/TXT exports contain document text/formatting and do not include the separate ticket and labeled-link metadata. Move/copy to another client offers a dropdown of other active clients; typing filters suggestions without replacing unfinished input. Select a client or type its full name, then confirm the destination. A move saves the destination first and retains its source in Trash.

**Templates** (also in More) combines saved starters and a direct editor. Ticket investigation organizes the issue, findings, actions and next steps; Maintenance checklist tracks the maintenance window, backup, changes and verification; Client contacts records contact and escalation details; Handover records status, work and the next owner. Select a starter to edit its name, hint or formatted content, or click **New template** to write your own here. **Save template** keeps it for every client. **Use template** saves pending edits and creates an independent client note. **From current note** optionally copies your current note into a new draft. Switching templates or closing asks whether to save, discard or cancel when edits are unsaved. Updating or deleting a template leaves existing notes unchanged. Templates have an explicit Save button; client notes continue to autosave. Customizations are stored separately in the app data directory under `NotesTemplates`; a single client notebook export does not include this shared library.

Each note allows 32 MiB of UTF-8 text and 64 MiB of RTF; the complete notebook, including history, is limited to 256 MiB. Current ctSpaces reads notebook formats 1–5 and legacy TXT/RTF notes. Saving uses format 2 for the base notebook, 3 for status/tags, 4 for revision links, or 5 for occurrence-specific links as required by the data. An older release that does not support the saved format rejects that notebook. Keep a full backup before downgrading, or export individual notes as TXT/RTF. Opening untouched legacy content alone creates no new notebook.

Notes stay with their client through rename, client archive, and full backup. Deleting the entire client deletes its notes and recovery files. Notes are local, unencrypted files. Images, attachments, reminders, cloud sync, collaboration and password storage are saved for later in the notes roadmap and are not part of this release.

## Choose Whether A Browser Slot Restores Tabs

1. Select an existing client in the Client field and choose the browser whose slot you want to change.
2. Leave `Restore tabs` on to request that slot's previous tabs on its next launch, or turn it off to start that slot on the browser's normal new tab.

The choice is saved separately for each client/browser pair and affects that slot's next launch. Chrome and Firefox may therefore have different Restore tabs settings for the same client. Turning it off does not clear cookies, sign-ins, bookmarks, history, extensions, site data, or saved browser-session files. New slots, the Default editor, and temporary profiles always start fresh, so the switch stays off and unavailable for them.

For a pinned favorite, first choose the intended browser, then right-click its shortcut and check or uncheck `Restore tabs` for that browser slot before opening it. `Select client` places it in the editable Client field without launching it. Right-click the pinned overflow control to select one of the hidden favorites and use the main switch.

## Choose Vertical Or Horizontal Browser Tabs

Under **Gear → Preferences**, choose the tab layout for all clients.

- **Keep browser's choice** is the default. ctSpaces does not enforce a layout.
- **Vertical tabs** requests the browser's native vertical tab layout.
- **Horizontal tabs** explicitly requests vertical tabs off for new windows.

To make an exception, select an existing client and choose **Manage clients → … → Tab layout for this client**, or right-click its pinned shortcut and choose **Tab layout**. Select **Follow global setting**, **Vertical tabs**, or **Horizontal tabs**. The client override applies to all of that client's browser slots. For example, all clients can use vertical tabs while one client uses horizontal tabs. Switching that client back to Follow global immediately saves the inheritance choice for its next launch.

ctSpaces prepares the new-window layout preference the next time that browser profile launches. Open browsers are not restarted or edited. Temporary browsers use the global choice; the Default profile editor keeps its own layout. Normal PC browsers used outside ctSpaces, including the regular browser used for Notes links, are unaffected. This setting does not clear sessions, sign-ins, bookmarks, extensions or notes.

**To apply a new Edge layout from ctSpaces:**

1. Bookmark any currently open tabs you need, then close that client's Edge window normally.
2. In ctSpaces, select the same client and **Microsoft Edge**.
3. Turn **Restore tabs off**.
4. Choose **Vertical tabs** or **Horizontal tabs** in ctSpaces, using the global setting or that client's override.
5. Open the client. The new session opens with the selected layout.

After closing that new window normally, you can turn **Restore tabs on** again to request the newly saved session. Open any tabs you want that session to restore before closing it. Edge controls the restored window's actual layout; ctSpaces does not reorient a restored window or require you to change its layout inside Edge. Re-enabling Restore tabs after this workflow is guidance, rather than a separately claimed live-test result.

**Why turn Restore tabs off first?** With it on, Edge can restore an already saved window's previous vertical/horizontal layout instead of the new ctSpaces choice. Turning it off starts a new session instead of reopening those old tabs; it keeps sign-ins, bookmarks, history, extensions and other profile data. The layout setting does not convert the earlier saved window in place or change an already-running browser.

The override is stored with the client, so it follows client rename, archive, backup and restore and disappears when that entire client is deleted. Keep browser's choice stops enforcement; it does not restore a historical layout that a previous choice replaced. For Firefox, ctSpaces also removes its own layout override from `user.js`, while preserving the user's other preference text.

This uses each browser's native preference, with separate handling for Edge, Chrome, Brave and Firefox. The browser must support native vertical tabs, and organization policies or experimental browser modes can prevent the requested layout. These conditions are not overridden by ctSpaces.

## Pin Favorite Clients

1. Select an existing client in the Client field.
2. Select the pushpin beside the field.
3. The client and its customer icon appear in the Pinned row.

Click a pinned client to open it. This uses [the actions you saved in Manage clients](#choose-what-opens-with-a-client). If the chosen browser profile is already open, ctSpaces can show its existing window. Use its context menu for `Select client`, `Open client`, `Open copied link`, browser specific `Restore tabs`, `Create desktop shortcut`, and `Client Notes`. Select the filled pushpin again to remove it from favorites. Up to eight clients can be pinned; the first four remain visible and additional pins appear under the overflow control.

Drag visible pins left or right to put them in your preferred order. The order is saved automatically. Dragging a visible pin onto an open area of the Windows Desktop creates that client's desktop shortcut.

## Choose what opens with a client

Choose the actions you want for each client in **Manage clients**.

1. Select **Gear → Manage clients**. Click a client's name on the left.
   In a narrow window choose **Client settings** to see the details.
2. Under **When I open this client**, choose the browser profile, Notes,
   or both. **Change** sets the client's preferred browser. Use **Edit
   links** to create a work link, such as the client’s documentation page.
3. Check any saved links you want to open automatically. Checking only
   links is fine. At least one item must be checked. Choose **Save changes**.
4. Choose **Open**, press **Enter** on the full name or click a pinned
   client. **Open now** in Manage clients does the same. **Save + open**
   applies your changes first. Press **Space** to toggle a focused item.

For example, choosing Edge, Notes and Docs opens the client's Edge profile,
its notebook and its documentation page. **Saved links always use your regular
browser.** This keeps work sign-ins separate even when both use Edge. If
the client profile is already open, ctSpaces brings it forward.

If a link disappears, changes address or moves between scopes, review and
save the choices again before opening the client. Full backups preserve
the choices. To share suggested links with a new tech, use
[Setup only](CLIENT_LINKS_AND_TRANSFERS.md#share-or-import-a-setup).

## Save work links for a client

Select an existing client and choose **Add link**. Enter a label and URL,
choose **This client only** or **All clients**, then choose **Save changes**.
Use **Configure links** in the menu to edit the list. Each row shows which clients use that link. The star marks a preferred link.
Choose **Change** beside the regular browser setting to choose the browser
for saved links and Notes. The launcher browser selector
controls the client's separate profile.

## Manage clients

Open **Gear → Manage clients**. Start typing in
**Find a client** or choose **All clients**, **Open**, **Pinned** or
**Archived**. Select a row to edit the highlighted client's settings.

- **View Notes**, **Open folder**, **Edit links** and **…** beside the
  client's name use that row. The menu includes rename, profile icons,
  desktop shortcuts, tab layout, quick note, cache, archive and deletion.
- **Maintenance** covers archived client recovery, inactive cleanup and
  deleting multiple clients. **New client** returns to a blank launcher.
- Click a saved link once to change whether it opens automatically.
  Double-click to open it just this time in your regular browser.
- Check the clients you want to **Share** or **Back up**. In the table,
  the arrow keys move the highlight and **Space** toggles a checkmark.
  **Select shown** and **Clear shown** affect only the filtered rows.
  The selected count includes hidden checks.

See [client links and transfers](CLIENT_LINKS_AND_TRANSFERS.md) for
backup contents and import choices.

## Open A Copied Link In A Client

1. Copy a complete `http://` or `https://` website address.
2. Right-click the client's visible pinned shortcut.
3. Select `Open copied link`.

If the selected client/browser slot is already open and can accept a new command-line URL, the link opens in that slot. If it is closed, ctSpaces launches the selected slot with its saved Restore tabs choice and opens the copied link. An already-running isolated Firefox slot cannot reliably accept a second command-line URL, so ctSpaces explains that limitation instead of starting another writer. Invalid text and non-web addresses are not offered.

## Create A Client Desktop Shortcut

Select an existing client and choose **Manage clients → … → Create desktop shortcut**, choose `Create desktop shortcut` from a pinned client's right-click menu, or drag a visible pin onto the Desktop.

The shortcut uses the customer's icon when available, and its visible Desktop label is exactly the client name (`Client.lnk`). It opens that client in the browser selected when the shortcut was created. There is one managed Desktop link per client; after choosing another browser in ctSpaces, create the shortcut again to update that same link. The ctSpaces launcher and opened browser remain separate taskbar buttons. If ctSpaces is already running, the request is handed to the existing launcher instead of opening a second copy. Recreating or renaming a ctSpaces-owned shortcut replaces it safely; unrelated shortcuts are left alone.

The clean shortcut does not restrict the client's browser spaces. Change the browser selector to open the same client in independent Edge, Chrome, Brave, or Firefox slots, including more than one browser at the same time. For a very long client name, the exact `Client.lnk` path may not fit the safe Windows path budget at the current Desktop location. In that case shortcut creation stops and leaves the Desktop unchanged instead of inventing a different visible label.

## Work With Several Clients

- Open additional clients from the `New` tab.
- Change the browser selector to open another independent browser slot for the same client.
- Select a client tab to bring its browser window forward.
- Drag open client tabs left or right to arrange them for the current ctSpaces session.
- Select the `x` on a client tab to close that browser normally.
- Use the overflow button when there are more open clients than the tab row can display.
- The overflow menu has one section for showing clients and another for closing them.

Closing a client normally gives the browser time to save its current session and sign-in state.

Use `Close all` to request normal closure of the tracked saved client browsers together while keeping ctSpaces open. Confirm the request, then respond to any prompts in the browser windows. Browsers that refuse or delay closure stay tracked; this command does not silently force them to exit. It leaves the Default editor, Temporary profile, and unrelated browser windows open and does not delete saved client data.

You may also close the slot from the browser window. If the browser asks whether to close all tabs, choose `Close all` to finish closing it. When that client/browser slot's `Restore tabs` switch is on, ctSpaces requests those saved tabs the next time that slot is opened. The browser does not need a separate "close and save" button.

## Make Browser Windows Easier To Identify

Open **Gear → Preferences** and check `Client name first in window titles` to place the client name at the beginning of each ctSpaces browser title. This makes similar browser windows easier to distinguish in Alt+Tab. The setting applies immediately to already-open ctSpaces client windows and is saved until changed again.

## Profile Types

| Type | Saved after closing | Restores a prior session | Purpose |
|---|---:|---:|---|
| New standard Chromium client/browser slot | Yes | No on its first launch | Creates one persistent Edge, Chrome, or Brave space from the Chromium Default template. |
| New standard Firefox slot | Yes | No on its first launch | Creates a clean independent Firefox profile; Chromium starter bookmarks and extensions are not copied into it. |
| Existing standard client/browser slot | Yes | Yes by default; optional per client/browser pair | Returns to that browser slot's normal saved state. |
| Temporary profile | No | No | One-off browsing that is removed after closing; only one may run across all browsers. |
| Default editor | Only if you approve saving it | No | Changes the sanitized starter for future Chromium client/browser slots and Chromium temporary profiles; only one editor may run across all browsers. |

## Temporary Browsing

Select the temporary profile button for a clean one-off browser space.

- Any previous temporary folder is removed before launch.
- In Edge, Chrome, or Brave, the temporary profile starts from the current Chromium Default template. In Firefox, it starts as a clean Firefox profile.
- It does not restore a previous session.
- Its folder is removed after the temporary browser closes.
- Only one temporary profile may be open at a time, even if the browser selector is changed.

Do not use the temporary profile for work that must remain available later.

## Choose A Browser

Select the browser control in the lower-left corner, or open **Gear → Preferences → Browser selection**, and choose:

- Microsoft Edge.
- Google Chrome.
- Brave Browser.
- Mozilla Firefox.

Unavailable browsers are disabled in the menu. The selected browser is saved as the default for future launches, but each client keeps a different profile slot for each browser. Selecting Chrome and later Firefox for the same client does not copy or mix either browser's cookies, logins, history, bookmarks, extensions, or sessions. Both slots may be open together; selecting a client/browser pair that is already open switches to that existing session.

Existing clients created before the multi-browser layout keep their legacy Chromium profile in place. The first Chromium browser selected for that client is durably bound to the legacy root; private data is not moved. Firefox and additional Chromium browsers receive separate clean nested slots.

The Default profile editor is Chromium-only because `Default.7z` contains Chromium profile data. If Firefox is selected, ctSpaces asks you to select Edge, Chrome, or Brave before editing Default. Firefox client and temporary profiles are still supported and are created cleanly without copying Chromium starter data.

## Choose A Theme

Open **Gear → Preferences → Themes**.

- `System (Auto)` follows the Windows app theme.
- `System (Light, Default)` forces the light style.
- `System (Dark)` forces the dark style.
- The remaining entries are built-in color themes.
- `Dark - Gothic` is the featured dark style for fresh installations.
- `Dark - Crimson` provides the dedicated red-and-black style.
- Additional modern dark choices include Graphite Copper, Black Cherry, Midnight Moss, Ink Blue, and Violet Ash.

Selecting a theme previews it immediately. `Apply` saves it; `Cancel` returns to the previous theme. Existing installations keep their saved theme, while a fresh installation starts with Gothic.

## Client Icons

The selected client icon is stored once at the client root and shared by that client's browser slots. It appears in ctSpaces and on the client's browser windows and taskbar buttons.

### Set An Icon

1. Select a client.
2. Choose **Manage clients → … → Profile icon → Choose icon**.
3. Select an `.ico` file or another image format supported by Windows imaging.

Non-ICO images are converted into a multi-size Windows icon. If that client is already open, the browser and taskbar icon refresh without restarting the browser.

### Fetch An Icon From A Website

1. Select a client.
2. Choose **Manage clients → … → Profile icon → Auto-fetch icon**.
3. Enter a domain such as `example.com`. The field starts blank so ctSpaces does not guess a website from the client name.

ctSpaces downloads a 64-pixel website icon through Google's favicon service and converts it to `client.ico`. This action requires internet access.

### Remove An Icon

Choose **Manage clients → … → Profile icon → Remove custom icon** to delete `client.ico` and return to the browser's default icon.

## Profile Tools

Open **Gear → Manage clients** and select **…** by the highlighted client’s name. Look under **Maintenance** to restore an archived client. Whole-client actions such as Rename, Archive, and Delete require every browser slot for that client to be closed.

- **Reset (Nuke):** deliberately remains disabled and fails closed. Its selected-browser destructive behavior requires separate authorization before it can be enabled; it does not delete or recreate anything in the current build.
- **Clear cache** removes browser cache, code cache, GPU cache, service-worker cache, and shader cache. Cookies, history, and saved logins are preserved.
- **Rename Client:** changes a closed client's name while retaining its complete set of browser slots, shared customer icon, pinned position, browser-specific Restore tabs choices, and ctSpaces-managed client shortcut.
- **Archive Client:** hides a closed, inactive client from the normal list without deleting any browser slot or its browser-specific Restore tabs choices.
- **Archived Clients:** lists hidden clients and restores the selected client to the normal list.
- **Delete Profile:** permanently removes the entire selected client, including its legacy data and Edge, Chrome, Brave, and Firefox slots. ctSpaces revalidates the exact client path/layout and checks again that every browser slot is closed immediately before deletion. It removes only shortcuts verified as ctSpaces-managed and leaves unrelated shortcuts untouched.

Export a backup before Delete when the client may be needed again. Delete cannot be undone.

## Edit The Default Profile

The Default profile is the Chromium starter used for future Edge, Chrome, and Brave client slots and temporary profiles. It is not copied into Firefox profiles.

1. Open **Gear → Preferences → Edit default profile**.
2. Add or change the bookmarks, extensions, and preferences that future Chromium slots should receive.
3. Close the Default browser window.
4. Choose whether to save those changes as the new starter.

When the Default profile is saved, ctSpaces keeps starter Bookmarks, intended extensions, a narrow set of preferences, and only favicon records exactly linked to those starter bookmarks. Unrelated favicon URLs, orphan rows, timestamps, and SQLite sidecars are removed. Bookmark backups, sign-ins, cookies, history, sessions, account state, local/site storage, caches, and other private browser databases remain excluded. If you choose not to save, or saving fails, the disposable editor profile is removed and the previously saved starter remains unchanged. Existing clients and all of their browser slots are never changed by editing the Default profile.

Only one Default editor may be open at a time. The editor supports Edge, Chrome, and Brave; if Firefox is selected, ctSpaces asks you to choose a Chromium browser first.

Do not sign into a real client account while editing the Default profile. Account data is not meant to become part of the starter.

## Back Up All Clients

From **Manage clients**, check the clients, select **Share**, then choose
**Full profile backup (.7z)** to include profiles, session files, Notes and
all links. Use **Restore backup** to open it.
**Setup only** can include web bookmarks and suggestions for which links
to open. It leaves out Notes, history, passwords, cookies, sessions and
cache. Both options keep your client selection as you switch.

1. Choose **Gear → Manage clients**. The current client starts checked if available. To include everyone, choose **All clients**, clear the search and click **Select all**.
2. Search and uncheck any clients you want to leave out. Check the selected count, including hidden rows. **Select shown** and **Clear shown** affect only visible rows.
3. Close browsers using the selected profiles. Excluded clients can remain open.
4. Choose **Back up selected** and save the verified `.7z` file. Cancel starts no backup.

Backup is blocked if a selected client's browser is using its profile, or if relevant process inspection is uncertain. The selection applies to this backup only; it does not delete, archive, or change any client's data.

The default filename includes the date and time. The backup includes saved links, the all-client list, each selected client’s Notes and any existing browser profile data, including caches and stored site data. You can select clients that have only Notes. A few clients can therefore contain many files and take time to back up. The progress window identifies scanning, compression, source rechecking, archive integrity verification, and final saving. Compression and verification show separate percentages. Scanning shows the number of items and bytes found. Elapsed time is shown while reports arrive.

ctSpaces writes to a temporary file, verifies the selected client list, manifest, and archive integrity, and only then places the verified backup at the selected location. An existing destination stays intact if creation or validation fails. Backups may contain sensitive client browser data. Store them appropriately.

## Restore A Backup

1. Close every supported browser process using a ctSpaces client profile, including one started manually with a ctSpaces profile path.
2. Choose **Manage clients → Restore backup**.
3. Select a verified `.7z` or supported older `.zip` backup. Review the clients and links.
4. Choose merge or full replacement, then check the summary before confirming.

Restore is blocked if ctSpaces detects any supported browser process using a profile below `Sites`, or if a relevant process cannot be inspected reliably.

For full replacement, before replacing the current `Sites` folder, ctSpaces checks the archive paths and size, extracts into a staging folder, verifies the embedded manifest and profile count, and moves the current data to a recovery folder such as `R7A2F`. Record the exact path that ctSpaces shows. The name does not give the date. Older `Sites_PreRestore_...` folders remain available. A damaged or invalid backup never replaces the current `Sites` folder.

**Merge with current clients** keeps existing matches by default. Choose
**Replace this client** or **Keep both** for an individual match. You can
skip a new client. **Replace entire collection** requires confirmation and
removes clients missing from the backup from the active collection. Replaced
data goes to a recovery folder.

**Add missing all-client links** preserves existing shared names. To onboard a
teammate, use **Manage clients → Share → Setup only**. Review
favorites, bookmarks and saved links. Under **Open with client**, suggest
addresses that should open with specific clients. The recipient chooses
**Import setup** and selects the file.

- **Add new clients** skips names already on the PC.
- [**Links only**](CLIENT_LINKS_AND_TRANSFERS.md#import-links-for-existing-clients) adds selected links to matching clients and skips missing clients.
- [**Add + update**](CLIENT_LINKS_AND_TRANSFERS.md#add-clients-and-update-links-together) handles both groups in one import. Check the separate counts before confirming. Only new clients get the selected setup and bookmarks.

Existing clients keep their browser data, bookmarks, Notes and existing
startup choices. To accept suggested links, choose **Open with client →
Review → Use checked links** before confirming. They open in the regular
browser the next time you open the client. No sites open during import.

Browser security can tie some passwords or cookies to a Windows user or computer. A ctSpaces backup preserves the files but cannot guarantee that every protected sign-in will work on a different computer.

## Close ctSpaces

ctSpaces brings its launcher forward on a normal visible start. Launching it again
restores the existing launcher, including when it is hidden in the tray.

Enable **Gear menu > Minimize to tray** to hide the launcher in the Windows
notification area when you minimize it. Click its ctSpaces icon to restore it,
or right-click the icon for **Show launcher** and **Exit ctSpaces and Notes**. The option is
remembered and starts off. Turning it off keeps ordinary taskbar minimization.
If Windows cannot register the tray icon, the window remains accessible through
the taskbar.

Notes has its own taskbar window. Minimizing or closing the launcher while Notes is open leaves Notes available and autosaving. Closing the launcher sends it to the tray in this case, with ordinary taskbar minimization as a fallback if Windows cannot register the tray icon. Closing the last Notes window leaves the hidden launcher available in the tray. Use **Exit ctSpaces and Notes** to close the entire application; pending Notes changes must save successfully first.

If Notes and all client browsers are closed, closing the launcher exits immediately.

If clients are open, ctSpaces asks whether it should close all client browser windows and exit. Choosing Yes requests a normal browser shutdown so session and sign-in data can finish writing. Choosing No leaves ctSpaces and the clients open.

## Client Name Rules

- Leading and trailing whitespace is removed.
- Windows-invalid filename characters are removed: `\ / : * ? " < > |`.
- Trailing periods and spaces are removed.
- Windows-reserved names such as `CON`, `PRN`, `AUX`, `NUL`, `COM1`, and `LPT1` are not accepted.
- `Default` and `Temp` are reserved internal names.
- Client names are treated case-insensitively.
- A new client, rename target, or restored client must leave enough room under the current ctSpaces data-folder path for every managed browser slot. This limit is path-dependent, so an extremely long otherwise-valid name is rejected with a request to use a shorter name.

Use clear names that remain unique after invalid characters are removed.

The broader syntax check remains compatible with older profile and backup names. When an historical path is already beyond what this Windows build can inspect safely, ctSpaces fails the affected filesystem operation closed instead of partially changing or omitting that client.

## Where Data Is Stored

The installed app and shared settings are stored under:

```text
%LOCALAPPDATA%\InfinitySys\ctSpaces
```

Each standard client has a container under:

```text
%LOCALAPPDATA%\InfinitySys\ctSpaces\Sites\<ClientName>
```

New-format browser profiles are stored in that container under `Browsers\edge`, `Browsers\chrome`, `Browsers\brave`, and `Browsers\firefox`. A pre-existing legacy Chromium profile may remain at the client root and is bound in place rather than moved.

See [Data, Backups, and Privacy](DATA_BACKUP_AND_PRIVACY.md) for the complete folder guide and safety notes.
