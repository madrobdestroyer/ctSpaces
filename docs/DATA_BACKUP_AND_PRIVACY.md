# Data, Backups, and Privacy

Applies to ctSpaces 6.6.1.0.

## What goes into a transfer

Use ctSpaces 6.5 or later on both PCs for **Setup only** with web bookmarks and
suggested work links. The recipient needs 6.5 or later for **Links only** or
**Add + update**. Both can read saved links from older setups.

| Contents | Setup only | Full profile backup |
| --- | --- | --- |
| Selected client names, icons, saved browser choices | Yes | Yes |
| Web favorites, bookmarks and their folders | Optional, checked initially | Inside the browser data |
| Saved work links | Optional, copied per client | Both client and shared lists |
| Links that launch with the client | Suggested by the sender, off until reviewed and accepted | Existing startup choices |
| Notes and notebook startup preference | Omitted | Included when present |
| Browser files, history, session data, cache and local site storage | Omitted | Included when present |
| Sign-in after transfer | New clients sign in, existing profiles retain their own sessions | May still require sign-in |

If a backup reaches tens of gigabytes, look at **Manage clients → Storage**.
Every browser used by each selected client has its own files. Large caches
or stored site data can dominate a backup, even with no Notes. Compare the
largest client estimates first. Storage figures measure the data on disk.
Identifying a particular archive's contents requires its own inventory.

**Add new clients** skips existing names. **Links only** adds selected
work links and approved startup suggestions to matching clients.
**Add + update** does both in one import. Only new clients receive setup
bookmarks, icons and browser choices. Existing clients keep their browser
files, sign-ins, bookmarks, icons, Notes and preferences. Setup never
imports the sender's profile or Notes startup switches.
The recipient keeps all existing startup choices.

New links from a setup are client-specific. The recipient's shared links
and regular browser preference stay on that PC. Selecting **Use checked
links** authorizes reviewed addresses to open in that browser when their
client opens. No links open on import.

Full backups are unencrypted. Protect them as private data. A full backup
preserves each selected client's `ctSpaces-workspace` and
`ctSpaces-client-links` files when present. The former stores link names,
scope and address fingerprints. The URLs live in the link lists.
A different saved address requires review.

Check every link and bookmark before sending either file. Even a web
address alone can contain a tenant identifier or temporary token.
See [links and transfers](CLIENT_LINKS_AND_TRANSFERS.md).

## Startup and restore checks

### When a profile cannot open

The launcher can share a settings folder with a writer when it can verify
the path and protect the file replacement. If a browser still has the
settings file open for writing, close that browser normally and retry.
Leave the client's existing browser data in place.

### Before a restore

Check that the backup is readable and that the destination can accommodate
the incoming paths. ctSpaces checks these conditions before committing the
restore. If it reports a recovery folder, keep that folder until you have
confirmed your data is present.

## What Profile Separation Means

ctSpaces gives each client independent Edge, Chrome, Brave, and Firefox browser profiles. A client can remain signed in to its own accounts without sharing cookies, history, bookmarks, extensions, site storage, or sessions with another client or with another browser slot for that same client.

This is browser-profile separation. It is not Incognito mode, encryption, an operating-system security sandbox, or protection from an unsafe website, extension, process, or Windows user. Anyone who can access the Windows account and its files may be able to access the profile data.

## Data Root

ctSpaces stores its installed app, shared settings, templates, and profile data under:

```text
%LOCALAPPDATA%\InfinitySys\ctSpaces
```

The important items are:

| Item | Purpose | Lifetime |
|---|---|---|
| `ctSpaces.exe` | Installed per-user application | Until manually removed or updated |
| `config.ini` | Default browser/theme, pin order, per-client/browser Restore tabs exceptions, archive list, and title preference | Retained across updates; mutations are staged and atomically committed |
| `Sites\<ClientName>` | Persistent client container holding every browser slot | Until whole-client Delete or full removal |
| `Sites\<ClientName>\Browsers\<browser>\Profile` | Independent Edge, Chrome, Brave, or Firefox profile in the v2 layout | Retained with that client |
| `Sites\<ClientName>\client.ico` | Optional custom client icon | Retained with that client |
| `Sites\<ClientName>\ctSpaces-client-notes.ctn` | Local formatted ticket notebook: up to 10,000 notes including closed, archived and deleted notes, 32 MiB text and 64 MiB RTF per tab, 256 MiB total | Autosaved; retained through rename, archive, and full backup; removed with whole client deletion |
| `Sites\<ClientName>\ctSpaces-client-notes.txt` or `.rtf` | Older notes loaded into the initial Notes tab when no notebook exists | Preserved during the first notebook save; a malformed notebook is reported instead of falling back to older data |
| `Sites\<ClientName>\ctSpaces-notes-draft-<process>.ctn` | Atomic recovery snapshots for unsaved notes | Recovered as separate copies after an abandoned session; removed after successful save/recovery |
| `Default.7z` | Sanitized Chromium starter copied into new Edge, Chrome, and Brave profiles | Retained and revisioned |
| `default-template-revision.txt` | Installed starter-template revision | Retained across launches |
| `Default` | Temporary working folder for the Chromium Default editor | Recreated for one singleton Edge, Chrome, or Brave editing session; Firefox selection is not accepted |
| `Temp` | Disposable browser profile | One singleton across all browsers; removed before and after use |
| `_DefBak` | Sanitizer-produced and integrity-tested starter recovery archives | Retained for recovery |
| `Restore_Temp_<timestamp>` | Restore extraction staging area | Normally removed after restore |
| `R0000` through `RFFFF` | Clients displaced by a restore, or the previous `Sites` folder for full replacement | Keep the exact recovery path shown after restore. |

Existing legacy Chromium clients are not moved into the v2 tree. Their original client root is durably bound to the first selected Chromium browser and keeps all private data in place. If Firefox is selected first, it receives a clean nested slot and the legacy root remains unbound until a Chromium browser is selected. Additional browsers always receive separate clean nested slots.

## What A Client Profile Contains

A normal client profile may contain sensitive browser data, including:

- Cookies and active website sessions.
- Saved sign-in information and browser-protected credentials.
- Browsing and download history.
- Bookmarks and favicon databases.
- Extensions and extension settings.
- Local storage, IndexedDB, service-worker data, and cached files.
- Session files used to reopen browser tabs.
- The optional `client.ico` identity icon.
- Optional local formatted client notes and ticket tabs. These files are not encrypted or synced. Avoid storing passwords or secrets in them.

Normal updates replace the app executable and may revise the new-client starter. They do not rewrite existing folders under `Sites`.

## Rename, Archive, And Shortcuts

Renaming is available only while every browser slot for that client is closed. It moves the complete client container and all browser slots to the new client name and updates ctSpaces references; it does not rebuild or sanitize any browser profile. The custom icon moves with the folder.

Archiving changes only ctSpaces organization data. The client remains under `Sites`, including all browser slots, its shared icon, and browser-specific Restore tabs choices, but is omitted from the normal client list until restored from Settings. `Delete Profile` is the separate destructive action.

Delete is a whole-client action. After an explicit warning, ctSpaces freshly revalidates the exact client path and recognized v2/hybrid layout, rejects Default/Temp and reparse points, checks every browser slot again, and removes the entire client container. It reports success only after proving the path is absent. Cleanup removes only Desktop shortcuts verified as ctSpaces-managed; unrelated shortcuts are left untouched. Reset is separately scoped to a selected browser and remains disabled/fail-closed pending separate authorization.

A client Desktop shortcut has the exact visible client label (`Client.lnk`) and contains the ctSpaces executable path, client and selected-browser arguments, description, and client icon path. There is one managed Desktop link per client; recreating it after selecting another browser updates that link. This does not merge or limit the client's isolated browser slots or simultaneous different-browser sessions inside ctSpaces. The shortcut does not contain cookies, credentials, history, or bookmark contents.

## Default Profile

`Default.7z` is copied only when ctSpaces creates a new Edge, Chrome, or Brave slot, the Chromium Default editor, or a Chromium temporary profile. New Firefox slots and Firefox temporary profiles are created cleanly through Firefox's own profile path and do not receive Chromium starter bookmarks, extensions, or preferences. Editing Default affects future Chromium profiles only. Only one Default editor may run at a time, and ctSpaces asks for Edge, Chrome, or Brave when Firefox is selected.

Before saving a changed Default profile, ctSpaces keeps only Bookmarks, a sanitized `Favicons` main database, narrowly allowlisted Preferences/Secure Preferences fields, and intended extension packages/install metadata. The closed favicon database is checked with Windows SQLite, reduced to page URLs that exactly occur in the sanitized Bookmarks file, stripped of orphan icon records and timestamps, vacuumed, and integrity-checked. SQLite journal/WAL/SHM files are never packaged. If that proof cannot be completed, saving fails. `Bookmarks.bak`, cookies, logins, account/sign-in state, history, sessions, network data, site storage, IndexedDB, WebStorage, caches, and extension runtime/site settings remain excluded. Existing `Sites` clients keep their own browser-created databases; starter sanitization never repairs, injects, or rewrites their favicons.

Do not sign in to a client account while editing Default. Never distribute an old or locally captured `Default.7z` unless it has passed the release safety test.

Revision 4 and later place only sanitizer-produced, integrity-tested archives in `_DefBak`. Older `_DefBak` files are inactive and are never launched or extracted automatically, but they may contain local starter/browser data from an earlier version. Keep them private and inspect or sanitize them manually before recovery use.

The starter archive wrapper rejects traversal and absolute/device paths, case-insensitive duplicate entries, reserved Windows names, archive links, extracted reparse points, non-file entries, and excessive declared entry/total sizes. It sanitizes in a sibling staging area and atomically commits only the verified result, so a failed in-place update leaves the prior archive unchanged.

## Temporary Profile

The temporary profile is removed before each launch and again after the browser closes. Chromium temporary profiles start from the sanitized Chromium starter; Firefox temporary profiles start as clean Firefox profiles. Neither restores a previous session, and only one temporary profile may run at a time across all browsers.

Temporary browsing is not guaranteed secure deletion. Browser processes, antivirus tools, Windows indexing, crash files, or storage behavior can delay deletion or leave recoverable disk traces. Use it for convenience, not for handling data that requires forensic-grade removal.

## Back up clients

**Manage clients → Back up selected** creates a validated 7-Zip archive containing the selected clients below `Sites` and a ctSpaces manifest.

- Every supported browser process using a selected client's profile must be closed first, including one started manually with that ctSpaces profile path. Excluded clients may remain open. An unreadable or indeterminate relevant process blocks export, and ctSpaces repeats the selected-client check immediately before archive creation. Restore checks the whole `Sites` collection instead.
- The searchable client selection includes archived clients. Select all clients for a complete backup, or uncheck clients to exclude them.
- Hidden profile files and files larger than 2 GB are supported by the built-in archive engine.
- ctSpaces rejects skipped or unsafe source items, verifies the completed archive's paths, item types, sizes, and CRCs, and atomically installs the finished destination file.
- The backup is not encrypted by ctSpaces.
- The backup may contain active sessions, history, bookmarks, saved credentials, and client-identifying information.
- The suggested filename includes a timestamp.

Store backup files in an approved protected location. Do not send them through ordinary chat or email unless your organization explicitly permits that handling.

A valid Notes-only client can be included even if its `Browsers` folder is
empty. If ctSpaces reports a file in use, close the program using that file
and retry. If cleanup leaves a temporary archive or manifest, keep the path
shown in the message until you have checked the saved backup.

## Restore Data

`Restore backup` accepts current manifested `.7z` backups. It also accepts older `.zip` backups through a backward-compatible legacy path.

ctSpaces checks the following before and during restore.

1. Requires every supported browser process using a profile below `Sites` to be closed; an unreadable or indeterminate relevant process blocks restore.
2. Inspects a current backup for traversal/absolute/device paths, duplicates, unsafe item types, unreasonable item counts and declared sizes, and available staging space.
3. Extracts into a fresh `Restore_Temp_<unique-token>` directory while checking archive integrity. Temporary extraction and verification support longer paths without raising the final client-folder limits.
4. Verifies the ctSpaces manifest and profile count.
5. Shows the clients and saved links in a preview. Merge keeps matching clients and adds missing ones by default. Replace a match to move only that client to recovery, or choose **Keep both** for a numbered copy. Full replacement moves the previous collection to a separate folder such as `R7A2F`.
6. Installs the selected folders and attempts to reverse earlier moves if a move fails. The optional shared-link update adds missing names only. A problem saving shared links is reported separately from the restore result.

When a restore displaces data, ctSpaces retains the recovery folder. After the restored clients have been checked, a maintainer can archive or remove old pre-restore folders according to the organization's retention policy.

Extraction failures report their actual cause and archive item when available.
A file-creation error does not establish archive corruption. A genuinely
oversized final destination is refused before current client data is replaced.

## Moving To Another Computer

A backup preserves browser files, but Chromium and Windows can protect credentials with keys tied to a Windows account or computer. After moving a backup:

- Bookmarks, icons, extensions, and much profile state should copy normally.
- Some cookies, passwords, or sign-ins may no longer decrypt.
- A user may need to sign in again.
- Browser-version or policy differences can affect restored extensions and settings.

Keep the original backup until the moved profiles have been checked.

## What ctSpaces Sends Over The Network

The installed launcher [checks for public updates](UPDATES.md) over HTTPS
and records the last completed check locally. The check sends no client
names, links, notes, cookies or account tokens. GitHub receives a normal web
request including the IP address. Choosing **Update** requests a specific
release ZIP and may use a GitHub download host.

ctSpaces does not contain an analytics or telemetry client. Normal website traffic, including a copied link opened for a pinned client, belongs to the selected browser.

The `Auto-fetch Icon` command sends the domain entered by the user to Google's S2 favicon service and downloads the returned image. Opening the project link in About launches that link in the normal Windows browser.

## Recovery Order

When data appears missing, stop making destructive changes and check in this order:

1. The current `Sites\<ClientName>` folder.
2. The exact pre-restore folder shown by ctSpaces, such as `R7A2F`. Its name does not indicate its age. Older versions used `Sites_PreRestore_<timestamp>`.
3. A user-created ctSpaces `.7z` backup or an older backup ZIP.
4. `_DefBak` only when recovering the new-client starter, not a client profile.

Reset is disabled and is not a recovery tool. Delete Profile and manual folder deletion are irreversible; make a copy or export first when the data may still be needed.

## Configuration Safety

Config-file inspection distinguishes Regular, Missing, and Unavailable results. An unreadable, unsafe, directory, or reparse-point destination is Unavailable and is not treated as an empty configuration. Client-directory probes separately distinguish Present, Missing/invalid, and Indeterminate. Pin, archive, and Restore-tabs pruning aborts as an all-or-nothing operation on an unavailable/indeterminate state. Every settings mutation is written to a unique sibling stage and committed atomically, so a staged-write failure preserves the original bytes.

Client Notes 6.3 saves notebook format version 2, which includes lifecycle, ticket/link metadata, view state and bounded revision history. Older releases safely reject this format. Notebook export preserves all metadata; individual TXT/RTF exports preserve text/formatting only. Full client backups include archived/deleted notes and any recovery snapshots.
