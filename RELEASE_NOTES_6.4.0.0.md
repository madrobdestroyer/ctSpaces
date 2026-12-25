# ctSpaces 6.4.0.0

Select a client and choose **Add link** beside the browser selector. Save a
client’s IT Glue page or Autotask queue, or add a sign-in page for all clients.
Click the button to see the full list. Saved links and **Test link** open in
the regular work browser you choose in Notes, outside the client profile.

## Update on Windows

1. Save your work, close your client browser windows and exit ctSpaces. If it
   is in the tray, choose **Exit ctSpaces and Notes**.
2. Download [ctSpaces6.4.0.0.zip](https://github.com/madrobdestroyer/ctSpaces/releases/download/v6.4.0.0/ctSpaces6.4.0.0.zip)
   and extract the single `ctSpaces.exe`.
3. Run it and choose **Yes** in **Update ctSpaces**. Your existing clients
   stay in place. The launcher shows **6.4**. Windows file properties show
   **6.4.0.0**. This build is unsigned.

## Manage clients

Open **Options → Manage clients** to search clients, filter by status, review
storage and browser profiles, edit links or open Notes. Highlight a client to
see details. Use the checkboxes to select the clients to back up or share.

## Restore a backup or set up a teammate

In **Manage clients → Share**, choose **Full profile backup (.7z)** to
keep the selected clients’ browser files, including stored sessions. Use
**Restore backup** to open the archive. You may need to sign in again
after changing computers or Windows accounts. For a teammate starting
with their own sign-in, leave **Setup only** selected.

- **Back up clients** saves selected client folders, Notes, browser data,
  client links and the shared link list in a verified `.7z` file. Store it
  securely. ctSpaces does not encrypt the backup.
- **Restore backup** starts with **Merge with current clients**. Missing clients
  are added. For a matching client, keep the current copy, replace it or keep
  both under separate names. **Replace entire collection** requires confirmation
  and removes clients missing from the backup from the active list. Record the
  recovery folder shown after a replacement.
- **Share → Setup only** creates a `.ctsetup` file with names, icons, browser choices
  and optional links. **Import setup** skips existing clients. Teammates sign in
  themselves. Setup files leave out Notes, passwords, cookies and browser
  profiles. Review URLs for private information before sharing them.

The earlier fixes for Windows error 32 and opening a partial match with
**Down → Enter** are included.

See the [client links and transfers guide](docs/CLIENT_LINKS_AND_TRANSFERS.md)
and the [validation report](docs/RELEASE_VALIDATION_6.4.0.0.md).

## SHA-256

| File | SHA-256 |
|---|---|
| `ctSpaces6.4.0.0.zip` | `5089481F4F1A7855E7826F7DF27C2238D5ADED44F1B65E1DFB466382548D0225` |
| `ctSpaces.exe` | `B5C200557C7D6509F318022DE26A7BF6AFC31A3197E9782F5FD1886600CD6BFA` |
