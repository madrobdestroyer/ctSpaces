# Client links, Manage clients and transfers

For **ctSpaces 6.6.1.0**. Use 6.5 or later on both PCs to share favorites, bookmarks
and suggested links to open with a client. The recipient can also use
**Links only** and **Add + update** with saved links from older setup files.

## Save a client link

1. Select an existing client in the launcher. If you search, use **Down** to fill in the complete name. A partial name cannot own a link.
2. Choose **Add link** beside **Edge**. If the client already has links, click anywhere on the colored link button and choose **Configure links**.
3. Enter a short label, paste the full web address, and choose an icon. Use **This client only** for a client record or ticket queue. Choose **All clients** for a common sign-in page.
4. Choose **Show first on the launcher** for the link whose name should appear on the button. **Test link** opens the address currently in the editor. You can use **Add link** to enter several before choosing **Save changes**. Cancel discards unsaved link edits.
5. Click anywhere on the button to choose a saved link. The chain, label and chevron open the same menu. The star marks its first item.

| Example label | Menu detail | Address to paste | Suggested scope |
| --- | --- | --- | --- |
| Docs | Documentation | That client's documentation page | This client only |
| Portal | Sign-in page | Your work sign-in page | All clients |
| Tickets | Ticket queue | That client's ticket view | This client only |

These example labels have menu descriptions. You can choose any label and supply your own link. ctSpaces opens the address without connecting to a service API. It preserves query strings, including encoded spaces and multiple parameters. The same client can override an all-client link by using its name. A client favorite takes priority over a shared favorite.

Saved links, **Test link** and links opened from **Manage clients** always open in your regular browser. This starts with the system default. Use **Change** in **Configure links** or **More → Link browser** in Notes to select another browser. The setting applies immediately to all saved links and Notes. If the chosen browser is unavailable, ctSpaces reports the problem and leaves the link closed.

The launcher browser selector controls the separate client profile. **Open copied link** sends a copied address to that client profile.

If a first save says the folder is open for writing and cannot be verified, close other programs using that client folder and retry. If ctSpaces reports that the links changed while you were editing, reopen **Configure links** to see the current list.

## Choose what opens with a client

1. Choose **Gear → Manage clients**. Highlight a client by clicking its name.
   In a narrow window, choose **Client settings**.
2. Under **When I open this client**, check the client browser profile,
   Notes, or both. **Change** chooses the profile browser.
3. Under **Saved links**, check the addresses to open with this client.
   Leave at least one action selected. Choose **Save changes**.
4. Use **Open**, press **Enter** in the client field, or click a pinned
   client. **Open now** in Manage clients uses the same choices.
   **Save + open** saves your edits first.

For example, set **Docs** to the client's documentation URL using **This
client only**. Check **Edge profile** and **Docs**. Opening that client
launches the customer admin profile and opens the documentation in your regular
browser, where you sign in with your work account. The two browsers
can both be Edge. Double-click a saved link for a one-time visit.

In **Manage clients**, you can change your choices at any time.
If a chosen address disappears, changes scope or changes URL, review
the list and save again before opening. A client without saved choices
opens its browser profile. Direct browser shortcuts still target their
specific browser.

## Find a command

- **Gear → Manage clients** opens search and filters for open, pinned or
  archived clients. **Storage** estimates the profile data on disk. The
  size of a compressed backup can differ.
- Highlight a client to edit links, view Notes, pin it or open its folder.
  **…** by the name contains rename, profile icon, shortcut, tab layout,
  quick note, cache, archive and deletion commands. Some require closed browsers.
- Check names in the left table to choose clients for sharing or backup.
  **Select shown** and **Clear shown** affect the filtered rows. Other
  checks persist. Confirm the total below the list. Archived clients can
  still be included in a backup.
- **Maintenance** contains archived client recovery, inactive cleanup
  and multi-client deletion. **New client** clears the launcher field.
- The gear also contains **Preferences**, **Help** and **About ctSpaces**.
  Look in **Help** for Quick tour, Guided walkthrough and What's new.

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
| Set up a teammate | **Manage clients → Share → Setup only** | **Import setup → Add new clients** | A `.ctsetup` with names, icons, browser choices, optional web bookmarks, saved links and suggested automatic links |
| Set up a teammate who already has some clients | **Manage clients → Share → Setup only** | **Import setup → Add + update** | New clients get the selected setup. Existing ones get the selected links and approved automatic links. |
| Give a teammate documentation pages for clients they already have | **Manage clients → Share → Setup only** | **Import setup → Links only** | Selected work links and approved automatic links for matching clients |

**Manage clients** starts with the current client checked when available.
Choose **All clients**, clear the search and click **Select all** to back up
everyone. Close the selected browsers before backup and all client browsers
before restoring.

### Restore a backup

Open **Manage clients → Restore backup**, choose a verified backup or a supported legacy ZIP, and wait for the preview. Check the counts and use **Review links** to inspect the addresses.

- **Merge with current clients** starts by adding missing clients and keeping existing ones. Select a row to skip a new client, replace a matching client, or keep both with a numbered name. Merge operates on entire client folders. It does not combine two browsers' profile data or merge the text of two notebooks.
- **Replace entire collection** requires its own confirmation. Clients absent from the backup leave the launcher. A successful replacement keeps displaced client data in the recovery folder shown in the completion message.
- Client-specific links travel with each restored folder. **Add missing all-client links** adds shared names that are missing on this PC. Existing shared names keep their addresses, including during full replacement. Clear this option to leave the shared list alone. Older backups without the list leave it unchanged.

Review the final message. If the app reports a retained staging or recovery folder, keep it until you have checked the result.

### Share or import a setup

1. In **Manage clients**, check names and choose **Share → Setup only**.
   **Favorites & bookmarks** and **ctSpaces links** start checked. Choose
   **Review** beside either to remove individual addresses. Check URLs
   for private identifiers or temporary tokens. Close client browsers and
   retry if any bookmarks could not be read.
2. **Open with client → Review** lets you suggest which saved links should
   launch with each client. The sender's valid startup links are selected
   initially. You can suggest each client's documentation page even if you
   usually open it manually. This leaves your own startup choices intact.
   Uncheck **Open with client** to send the links without suggestions.
3. Choose **Save setup** and send the single `.ctsetup` file through an
   approved channel. Your teammate chooses **Manage clients → Import setup**,
   selects **Add new clients** if offered and checks the clients to add.
   This option skips existing names, even if capitalization differs.
4. On import, **Open with client** starts off. To accept suggestions, open
   its review, inspect the full addresses and choose **Use checked links**.
   A link left unchecked here stays available in the links menu. Removing
   it under **ctSpaces links** also removes its suggestion.
5. Choose **Add**. No websites open during import. On first use the new
   tech signs in. Accepted links open in the regular browser alongside the
   client profile. Adjust them later in **Manage clients**.

Setup keeps supported HTTP and HTTPS favorites and bookmarks with their
folders and order. Each set appears in the corresponding browser when
that client first uses it. Edge favorites stay in Edge, Chrome bookmarks
stay in Chrome, and likewise for Brave and Firefox. A common work link
becomes a client-specific link on the receiving PC. The import leaves
the recipient's shared list and regular browser preference alone.

Setup leaves out Notes, the sender's profile and notebook startup switches,
browser profiles, saved passwords, cookies, history, open sessions, site
storage and cache. A full backup includes the selected clients' profile files,
which can total many gigabytes even for clients without Notes. The **Storage**
column can help identify which clients account for the most space.

### Add clients and update links together

For example, a teammate already has Acme East and needs Colorado Dental.
Send both in **one** `.ctsetup`. Include the documentation links for both clients.

1. Open **Gear → Manage clients → Import setup** and choose the file.
   When it contains missing names and links for existing names, the preview
   starts on **Add new clients**. Choose **Add + update** to include both.
2. Check the **Action** column and the two counts in **Import summary**.
   Colorado Dental gets **Add new**. Acme East gets **Add links** if
   there are new addresses. Uncheck any client you want to skip.
3. Use **Review** beside **ctSpaces links** to check the addresses.
   **Favorites & bookmarks** applies only to new clients. To open a
   suggested page automatically, choose **Open with client → Review**,
   check the pages for either group and choose **Use checked links**.
   **Auto-open** can appear on its own when the address is already saved.
4. Confirm **Add + update** once. The result shows how many clients were
   added and how many existing clients were updated. Sign in to Colorado
   Dental on first use. Acme East keeps its browser data, bookmarks, Notes,
   icon and existing startup choices. The same link rules below apply.

Nothing opens during import. Approved pages open in your regular browser
the next time you open the corresponding client. If you leave **Open with
client** off, the new links are available in the links menu.

### Import links for existing clients

For a teammate who already has the clients, send the same `.ctsetup` file.
As the sender, you can clear **Favorites & bookmarks** if nobody needs them.

1. Open **Gear → Manage clients → Import setup** and select the file.
   Choose **Links only**. The preview selects it for you when every name
   matches and the file includes links.
2. Check the clients to update. Use **Review** beside **ctSpaces links**
   to inspect addresses and leave out any unwanted links. ctSpaces matches
   active clients by name, ignoring capitalization. It skips archived
   clients and never creates a client in this mode.
3. To open documentation with a client, select **Open with client → Review**.
   Check the suggested organization pages you want and choose **Use checked
   links**. You can enable a link even if you already have it saved.
4. Choose **Update links**. Nothing opens during import. When you next
   open the client, the approved pages open in your regular browser.

The update keeps your existing links, automatic choices, browser profile,
sign-ins, bookmarks, Notes, icon and browser selection. It also keeps your
choices about opening the client profile and Notes. If an incoming URL is
already available, ctSpaces reuses it. If your **Docs** points somewhere
else, the new address gets a separate name such as **Docs (2)**. New links
belong only to that client. Your **All clients** list stays unchanged.

Older setup files can supply saved links but may have no suggestions.
You can always select links to open later in **Manage clients**.

If a client changes during review, reopen the setup and check the addresses
again. If saving stops partway through, check the result before retrying.
New clients already added stay in place. Reopening the same file recognizes
them as existing clients and reuses saved addresses.

## Limits

Names are limited to 48 characters and HTTP or HTTPS addresses to 2,048. Addresses with a username or password in the host portion are refused. Each client list and the shared list can contain up to 40 links. The shared list must also fit 7,900 encoded bytes. Setup files hold at most 40 effective links per client and 32 MiB overall. The app reports a limit instead of silently dropping excess links.
