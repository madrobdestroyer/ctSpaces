# ctSpaces 6.3.6.0

If one Edge, Chrome or Brave client stopped opening with **Cannot Open Profile**
and Windows error 32, update ctSpaces and try that client again. You can keep
its existing profile.

This update also fixes a shortcut for opening clients. Type part of a name,
press **Down** to fill in the first match, then press **Enter** to open it.
Previously, Enter could create a new client named after the partial search.

## Updating from 6.3.5.0

1. Save your work and close your ctSpaces browser windows. Exit ctSpaces from
   the tray with **Exit ctSpaces and Notes** if it is still running.
2. Download [ctSpaces6.3.6.0.zip](https://github.com/madrobdestroyer/ctSpaces/releases/download/v6.3.6.0/ctSpaces6.3.6.0.zip)
   and extract the single `ctSpaces.exe` file.
3. Run `ctSpaces.exe` and choose **Yes** in the **Update ctSpaces** prompt.
   This works from either 6.3.5.0 download.
4. Select the same client and browser and open the profile. The short label
   still reads **6.3**. Windows file properties show **6.3.6.0**.

If you tried an earlier copy of 6.3.6.0, run the new download and choose
**Yes** in **Replace Installed Copy** to install this build.

## Finding a client

Use **Down** and **Up** to move through the original matches. The full name
appears as you move. You can also click a name. Check that the button says
**Open** before pressing **Enter**. **Escape** restores your search.
Typing a new name and choosing **Create** still works.

## Why one client could fail

ctSpaces sometimes needs to update a browser's startup settings before it can
open the profile. An unrelated program could have the client folder open for
writing while the settings file itself was available. Older builds could then
refuse the launch. A client whose settings were already current could open
normally.

On NTFS, ctSpaces now verifies the folder and its direct child before allowing
that kind of shared access. It keeps the folders protected against renaming
throughout the save. If the preferences file is busy or the path cannot be
verified, ctSpaces still stops. Close the browser for that client, wait a few
seconds and retry. Leave the profile folder and `Preferences` in place. If the
error persists, report the exact message, browser and full ctSpaces version.

## Other changes

- **Notes** keeps adjacent links separate and preserves formatting within a
  link through edits, Undo and export. Markdown import warns about empty or
  invisible link captions.
- **Launcher** checks pasted web addresses and keeps pinned buttons and the
  overflow menu inside the available space.
- **Backups and restores** check destination paths and access earlier. When
  a restore cannot proceed, ctSpaces protects pending Notes edits and gives
  more specific information about read and recovery failures. Record the
  recovery path shown after a restore. New folders have short names such
  as `R7A2F` to keep long paths within the Windows limit.

The [validation report](docs/RELEASE_VALIDATION_6.3.6.0.md) lists the tested
conditions and the remaining limits.

## SHA-256

| File | SHA-256 |
|---|---|
| `ctSpaces6.3.6.0.zip` | `5F06572979802EF207EEA77F8885CC77ABBAF79D5C7F66662FF27CB624172FB4` |
| `ctSpaces.exe` | `0C9F237BB45D8FC3A393C6BF2AFA1F11DF46145669117F95772207073A912CCC` |
