# Client links, Manage clients and transfers

Applies to ctSpaces 6.4.0.0.

## Save a client link

1. Select an existing client in the launcher. If you search, use **Down** to fill in the complete name. A partial name cannot own a link.
2. Choose **Add link** beside **Edge**. If the client already has links, click anywhere on the colored link button and choose **Configure links**.
3. Enter a short label, paste the full web address, and choose an icon. Use **This client only** for a client record or ticket queue. Choose **All clients** for a common sign-in page.
4. Choose **Show first on the launcher** for the link whose name should appear on the button. **Test link** opens the address currently in the editor. You can use **Add link** to enter several before choosing **Save changes**. Cancel discards unsaved link edits.
5. Click anywhere on the button to choose a saved link. The chain, label and chevron open the same menu. The star marks its first item.

| Example label | Menu detail | Address to paste | Suggested scope |
| --- | --- | --- | --- |
| ITG | IT Glue | That client's organization page | This client only |
| Kaseya | KaseyaOne | Your work sign-in page | All clients |
| AT | Autotask | That client's ticket view | This client only |

These labels display familiar service names. You supply the destinations. ctSpaces has no IT Glue, Kaseya or Autotask integration. It preserves query strings, including encoded spaces and multiple parameters. The same client can override an all-client link by using its name. A client favorite takes priority over a shared favorite.

Saved links, **Test link** and links opened from **Manage clients** use the regular work browser shared with Notes. The default is the system browser. Use **Work browser → Change** or **More → Link browser** in Notes to choose another. This preference changes immediately for both features. Picking **Edge** on the launcher controls client browsing separately. If the chosen work browser is unavailable, ctSpaces reports the problem and leaves the link closed. The older action for opening a copied address in a client profile still uses that client.

If a first save says the folder is open for writing and cannot be verified, close other programs using that client folder and retry. If ctSpaces reports that the links changed while you were editing, reopen **Configure links** to see the current list.

## Manage clients

Open **Options → Manage clients**. Search and filter by open, pinned or archived state. The highlighted row controls the details on the right. Checkmarks determine the clients to back up or share. Filtering preserves checks on hidden rows. Check the selected count before continuing.

For an active client you can pin it, see its browser profiles, choose which browser the manager uses to open it, open Notes or its folder, and edit its links. Double-click a saved link to open it in your work browser. **New client** takes you to the launcher's empty client field. Storage figures populate as the manager scans ordinary files.

## Pick the right file

In **Manage clients**, check the clients and click **Share**. You can switch
formats without losing the checked rows. **Setup only** is initially selected.
For a full backup, select **Full profile backup (.7z)** and choose **Save
backup**. You can also use **Back up selected** directly.

Full profile backups include stored session files, Notes, saved links and
browser history. The browser controls whether a restored session stays signed
in. A different Windows account, a different PC or an expired sign-in can
require authentication again. Keep full backups private. They are unencrypted.

| Goal | Create | Receive | Contents |
| --- | --- | --- | --- |
| Recover your own profiles | **Share → Full profile backup** or **Back up selected** | **Restore backup** | A verified `.7z` with selected profiles, Notes, icons, browser data and saved links, including the all-client list |
| Set up a teammate | **Manage clients → Share → Setup only** | **Import setup** | A `.ctsetup` with names, icons, manager browser choices and optional saved links |

**Back up clients** starts with all clients checked. **Manage clients** starts with the active selection checked, if available. Close client browsers before backup and restore.

### Restore a backup

Open **Options → Restore backup**, choose a verified backup or a supported legacy ZIP, and wait for the preview. Check the counts and use **Review links** to inspect the addresses.

- **Merge with current clients** starts by adding missing clients and keeping existing ones. Select a row to skip a new client, replace a matching client, or keep both with a numbered name. Merge operates on entire client folders. It does not combine two browsers' profile data or merge the text of two notebooks.
- **Replace entire collection** requires its own confirmation. Clients absent from the backup leave the launcher. A successful replacement keeps displaced client data in the recovery folder shown in the completion message.
- Client-specific links travel with each restored folder. **Add missing all-client links** adds shared names that are missing on this PC. Existing shared names keep their addresses, including during full replacement. Clear this option to leave the shared list alone. Older backups without the list leave it unchanged.

Review the final message. If the app reports a retained staging or recovery folder, keep it until you have checked the result.

### Share or import a setup

In **Manage clients**, check the clients and choose **Share → Setup only**. Review the full URLs for private data or turn off **Include saved links**. A shared link becomes a per-client link for each selected client, so it cannot change the recipient's shared settings. The recipient chooses **Import setup**, reviews the proposed additions and can exclude all links before adding clients. Matching names are skipped, including names that differ only in case.

Setup files omit Notes, browser profile files, passwords, cookies, history and sessions. New clients need a fresh sign-in. A URL itself can still contain a private identifier or a temporary token. Inspect every destination before sending or opening it, and use a trusted transfer location.

## Limits

Names are limited to 48 characters and HTTP or HTTPS addresses to 2,048. Addresses with a username or password in the host portion are refused. Each client list and the shared list can contain up to 40 links. The shared list must also fit 7,900 encoded bytes. Setup files hold at most 40 effective links per client and 32 MiB overall. The app reports a limit instead of silently dropping excess links.
