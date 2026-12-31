# Guided walkthrough and feature updates

In ctSpaces **6.5.0.0**, open **Gear → Help** for **Quick tour**,
**Guided walkthrough** and **What's new**.

The built-in guide explains ctSpaces without performing any client operations.
Reading a page does not create a client, launch a browser, change a profile,
toggle Restore tabs, fetch an icon, or delete data.

## Starting or skipping the guide

On a fresh, ordinary launch, ctSpaces offers a welcome. Choose **Start** to
begin or **Skip** if you already know the application. Skipping does not disable
Help. Existing installations are not forced through the welcome after updating.

Choose **Guided walkthrough** or press **F1** to return later.
Use the topic list to jump directly to the subject you need. **Back** and
**Next** move through the guide, and **Done** finishes it. You can leave with
**Skip/Close**, Escape, or the window's close button.

## Quick tour of the real controls

Choose **Quick tour** in the menu, full guide or welcome screen.

Quick tour has 27 steps. Steps 5 and 6 explain
[what opens with each client](USER_GUIDE.md#choose-what-opens-with-a-client)
and how work links use the regular browser. Steps 23 and 24 show when
to [share a setup](CLIENT_LINKS_AND_TRANSFERS.md#share-or-import-a-setup)
or make a full profile backup. The transfer guide covers
[**Add + update**](CLIENT_LINKS_AND_TRANSFERS.md#add-clients-and-update-links-together)
for a teammate who has some clients and [**Links only**](CLIENT_LINKS_AND_TRANSFERS.md#import-links-for-existing-clients)
for one who already has them all. The 15 walkthrough topics include these
choices under **Create and open a client**, **Favorites, links, and
shortcuts**, and **Share, back up and restore**.

The tour points out the client field, browser selector, launcher button,
pins, links, session tabs and settings. It also illustrates actions such
as creating a shortcut, renaming a client or restoring an archived client.
If no clients are pinned or open, it explains the empty state.
If the client-folder icon is hidden because no existing client is selected,
that step highlights the CLIENT field and explains what to select first.

Use **Back**, **Next**, **Skip**, and **Done**; Escape and the callout's close
button also exit. The launcher controls cannot be clicked while the tour is
open. The tour does not change the selected client or browser, toggle a pin or
Restore tabs, create or open a profile, read the clipboard, run cleanup/deletion,
reorder pins or sessions, or mark walkthrough topics as read. Inert illustration
panels perform no actions. It
is manually replayable and is never started automatically.

Launching a client through its shortcut must not be interrupted by automatic
onboarding. A fresh user's pending welcome is deferred until an ordinary visible
launch. Background/minimized startup is also kept free of an automatic guide.

## What the guide explains

- How client and browser profiles stay separate, and why this is workflow
  isolation rather than an operating-system security sandbox.
- Creating a client, opening an existing one, and showing an open window.
- Typing part of a name to filter the list. Press **Down** to fill in a match and **Enter** to open it. Keep typing to create a different name.
- Closing all tracked clients normally while keeping the launcher open.
- Saving local client notes and understanding their rename, archive, backup, and deletion lifetime.
- Opening an existing client's folder in File Explorer from the client icon at
  the left of the CLIENT field (not from the Temporary button). The folder
  contains all browser slots; do not edit or delete its profile files while a
  client browser is open.
- Selecting a browser and using the independent Restore tabs setting.
- Open-session tabs and their overflow menu: client-label entries show windows,
  while `Close <client>` entries below the divider close sessions.
- Pinning and unpinning clients (which removes only the favorite), pinned-menu
  Select/Open/Restore-tabs choices, the normal click-to-open-or-show action,
  copied links, and desktop shortcuts made from the menu or by dragging a pin
  onto the Windows Desktop.
- Temporary browsing and explicitly saving or discarding Default changes.
- Client icons, favicon fetching, removing a custom icon to return to the
  default without removing browser data, and client-first window titles.
- Renaming, archiving, and bringing archived clients back.
- Cache clearing, three-calendar-month cleanup, and immediate multi-client
  deletion, including what is permanently removed and what is protected.
- [Client links, Manage clients and setup sharing](CLIENT_LINKS_AND_TRANSFERS.md), plus backups, merge choices, recovery folders and privacy.
- Themes, keyboard navigation, and returning to Help.

Each topic gives the relevant control/menu location and explains important
consequences. Management actions still require their normal selection,
confirmation and safety checks outside the guide.

## Guides and feature updates

**What's new** explains the move to Manage clients and the new sharing choices. Opening a Help topic never imports a setup or opens a saved link.

**What's new** lists announced guidance that you have not acknowledged yet.
A small indicator is accompanied by **New** text so it does not depend on color
alone. A future feature can have its own indicator and explanation.

Opening a menu, selecting a topic, or closing the guide does not silently mark
everything read. **Next/Done** acknowledges the page currently displayed and
clears only that page's related New indicator. Skipping leaves other announced
topics available for later.

## Appearance and saved preferences

The guide uses the selected application theme and adapts to the display scale.
Long explanations remain scrollable; navigation does not require reading tiny
text. It uses ordinary keyboard navigation and the same simplified text-field
menu as the rest of ctSpaces.

Welcome and read-progress preferences are saved with ctSpaces' settings. If
Windows prevents that save, ctSpaces reports it instead of claiming that the
progress was stored. Client profiles and browser preferences are not changed by
guide navigation.

For full reference material, see the [User Guide](USER_GUIDE.md),
[Feature Reference](FEATURE_REFERENCE.md), and
[Data, Backups, and Privacy](DATA_BACKUP_AND_PRIVACY.md).
