# ctSpaces: Quick Start for Colleagues

See [Installation and updates](INSTALLATION_AND_UPDATES.md) for setup instructions.
Choose a matching client with **Down**, then press **Enter** to open it.

ctSpaces opens separate browser spaces for each client. It is designed for
ordinary per-user Windows use; no administrator installation is required.

New to the app? The optional welcome starts a read-only walkthrough. You can
skip it and return with **F1** or **Gear → Help → Guided walkthrough**.
Use **What's new** for announced feature guidance. Reading Help never launches
a browser or changes a client. See [guide help](GUIDED_WALKTHROUGH.md).

## Start ctSpaces

Run `ctSpaces.exe`. On first run, answer **Yes** to **Set up ctSpaces for this
Windows account?** to copy the app to your current user's Local AppData. Setup
then separately asks whether to create Start Menu and Desktop shortcuts and
whether to start ctSpaces automatically when you sign in. You can answer **No**
to decline setup, then confirm the follow-up offer to run once. Client data is kept in the same
per-user location either way:

`%LOCALAPPDATA%\InfinitySys\ctSpaces`

Do not move, rename, or manually edit the `Sites` folder while ctSpaces or one
of its client browsers is open.

## Create or open a client

1. On the **New** tab, type a client name in the **CLIENT** field.
2. Select the browser you want: Microsoft Edge, Google Chrome, Brave, or
   Mozilla Firefox.
3. Choose **Create** (or press Enter). Creating immediately opens the new
   client in the selected browser.

To return to an existing client, type part of the name and press **Down**.
Use **Down** or **Up** to find the right match, or click its name. Check
that the full name and **Open** appear before pressing **Enter**. If the
button says **Create**, pressing **Enter** can create a new client.

A client has a separate profile for each browser. For example, `Acme` in Edge and
`Acme` in Chrome have independent cookies, sign-ins, bookmarks, history,
extensions, and tabs; they can be open at the same time. Changing the browser
selector chooses another slot—it does not merge or convert the current one.

New Edge, Chrome, and Brave slots start from ctSpaces' sanitized starter
profile. The starter contains no client sign-ins, cookies, saved passwords,
history, or private session state. Firefox slots are created cleanly and do not
use the Chromium starter. Do not sign in to a real client while editing the
starter profile.

## Restore tabs

For an existing client, choose the client and browser, then use the **Restore
tabs** switch. On means ctSpaces asks that browser slot to reopen its previous
session the next time it starts; off means it requests a normal new tab. The
setting is saved independently for each client/browser pair. Turning it off
does not erase cookies, sign-ins, bookmarks, history, or other browser data.

New clients, temporary profiles, and the starter-profile editor always begin
fresh, so the switch is unavailable for them.

## Shortcuts

Use **Manage clients → … → Create desktop shortcut** or a pinned client. The managed
shortcut is named exactly after the client, such as `Acme.lnk`, and opens that
client in the browser selected when it was created. Recreate it after choosing
another browser to update the same shortcut. ctSpaces leaves unrelated
shortcuts alone.

Pin a client to make it easy to open. A pinned client can also open a copied
`http://` or `https://` link in the selected client/browser slot.

Copy the address alone. If **Open copied link**
is unavailable, check the host name and port and remove surrounding quotes
or line breaks.

## Keep work links outside the client session

Select a client, choose **Add link** and paste its work URL. Pick **This
client only** or **All clients** and save. Click the button to open the
menu. Saved links always open in your regular browser, just like links in Notes.
Choose **Gear → Manage clients**, click the client name
and check the profile, Notes and links you want. **Save changes** sets what
opens from **Open**, **Enter** or a pinned client.

## Set up a new teammate

1. Use 6.5 or later on both PCs for bookmarks and automatic links.
   Give each client's **Docs** link its own documentation URL.
2. In **Manage clients**, check the names on the left. Choose **Share →
   Setup only**. Review bookmarks, folders and saved links for private
   addresses. **Open with client → Review** lets you suggest each documentation page.
3. Send one `.ctsetup` file through an approved channel. The recipient
   selects **Manage clients → Import setup** and chooses **Add new clients**
   if offered. Review **Open with client** and choose **Use checked links**
   to enable automatic links.
4. Choose **Add**. Existing names are skipped. Sign in with your own account
   when you first open each new client. The file leaves out Notes, passwords,
   cookies, browser sessions and caches.

### Already have some clients?

Open **Manage clients → Import setup**, select the `.ctsetup` and choose
[**Add + update**](CLIENT_LINKS_AND_TRANSFERS.md#add-clients-and-update-links-together).
Check the clients to add and the clients to update. Review the addresses.
To accept suggested pages for either group, choose **Open with client →
Review → Use checked links**. Confirm **Add + update** once. Only the new
clients get browser settings and bookmarks. Existing profiles stay in place.

### Already have the clients?

Use **Manage clients → Import setup → Links only**. Check
the matching clients and review the saved links. To open each documentation page
automatically, choose **Open with client → Review → Use checked links**.
Choose **Update links**. Your profiles, bookmarks, Notes and existing
startup choices stay in place. Approved pages open in your regular browser
the next time you open the client. Nothing opens during import.

## Back up and restore

For a full profile, select **Manage clients → Share → Full profile backup**
and use **Restore backup** to read the `.7z`. Stored session files travel
with the profile. The browser or website may ask you to sign in again.

- **Back up selected** saves selected clients, Notes, links and browser data
  in a verified `.7z` file. Close the selected clients' browsers. Protect
  the backup because it may contain private information.
- **Restore backup** accepts `.7z` and supported older `.zip` files. Close
  all client browsers, then review the list. Merge adds missing clients
  and keeps current ones. Replacing the entire collection removes clients
  absent from the backup from the active list. Save the recovery path
  shown after a replacement.

See [links and transfers](CLIENT_LINKS_AND_TRANSFERS.md) for the available choices.

Keep important backups and recovery copies until the restored data has been
checked. Backups are not encrypted by ctSpaces.

## Cleanup and deletion

Open **Gear → Manage clients**. Click **…** by a name for one client or
**Maintenance** for cleanup and multi-client deletion.

**Clear cache** removes cache-related data while keeping cookies,
history, and saved logins. **Archive Client** hides a client without deleting
it; it can be restored from the archived-client menu.

**Clean Up Inactive Clients...** previews clients that have not been opened in
three calendar months, including archived clients. Clients with no activity
history receive a fresh three-month tracking baseline; folder dates are not
used to guess prior activity. Open clients are skipped. Review the preview,
select the clients to remove, check its acknowledgement box, and confirm the
deletion. The operation is not scheduled.

**Delete Multiple Clients...** is the immediate manual multi-select action. It
does not wait three months, includes archived clients, and skips open clients.
Review the selection and acknowledge before confirming.

**Delete Profile** and the cleanup commands are irreversible whole-client
operations. They remove the live client root, every browser slot, the shared
icon, activity record, and only Desktop shortcuts that ctSpaces can verify as
managed. They do not delete unrelated shortcuts, user-created backups, or
pre-restore recovery copies. Export a backup first if the client may be needed
later, and close every browser slot before deleting.

Do not substitute manual folder deletion for these commands: deleting a folder
outside ctSpaces does not clean its managed shortcuts or saved settings.

If Windows or your organization's IT controls warn that an internal build is
unsigned, use only the approved internal distribution and support process. Do
not bypass security policy or disable protections.

For more detail, see the [User Guide](USER_GUIDE.md), [Installation and
Updates](INSTALLATION_AND_UPDATES.md), and [Data, Backups, and Privacy](DATA_BACKUP_AND_PRIVACY.md).
