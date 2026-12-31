# Updating ctSpaces

## For people using ctSpaces

If you use 6.5 or earlier, install 6.6.1.0 from the ZIP once. From then on,
the installed launcher looks for a newer public release when you use it.
Choose **Update** to close ctSpaces, download and verify the app, install it
and reopen it. Choose **Later** to leave your session alone. You can always
check from **Settings → Help → Check for updates**. This asks GitHub for
a fresh result even if ctSpaces checked today or you chose **Later**.

The update prompt waits until the launcher is in front and client sessions,
Notes and other work are closed. Save your work and close those windows
before updating. No client browser is closed automatically by the updater.

A successful check or a dismissed prompt normally delays the next automatic
check for a day. A failed check stays quiet and can be retried from Help.
Checks run only from the installed launcher. Portable copies, isolated test
instances and one-time runs do not update the installed app.

**A private repository cannot serve this anonymous update channel.** Until
there is a public release, distribute an approved ZIP directly and use the
[manual update instructions](INSTALLATION_AND_UPDATES.md). An existing build
without the updater cannot be notified by a change to the repository.

## For the person publishing a release

Keep the signing key on a trusted build machine. Users only need the app.
The update signature lets ctSpaces recognize a release you approve. It is
separate from Windows publisher signing. Windows may still show a warning
on a manually downloaded EXE.

### Before retiring a build PC

1. Open **tools\UpdateKey.cmd** on the working PC. The tool uses PowerShell
   7.2 or newer. Select **1** and enter a long, unique passphrase twice.
2. The tool tests recovery before it creates **ctSpaces-release-key.p8**
   beside **version.h**. Save the encrypted file somewhere secure outside
   the PC or VM. Keep the passphrase separately in an approved password
   manager. Keep both out of source control, chat, ZIPs and releases.
3. On the new PC, use a clean checkout containing the same **UpdateTrust.h**.
   Copy the encrypted file beside **version.h**. Choose **2** to verify it,
   then **3** to restore it. Choose **4** to confirm this PC can sign releases.
4. Confirm the new PC works before deleting the previous VM. Keep the
   original encrypted recovery file safe. Remove temporary transfer copies.

Moving the project directory on the same Windows installation and account
normally preserves signing if the hidden private folder travels with it.
The local signing file uses Windows current-user protection. A source checkout
or a copy of that file alone is insufficient for recovery on a different PC.

The public key in **UpdateTrust.h** is safe to distribute. Never replace it
to fix a missing private key. If every working signer and recovery copy is
lost, existing installations keep working. They will need a manually
distributed build to trust a different key.

### Prepare a stable release

1. Set a strictly newer four-part numeric version in **version.h**. Build
   Release x64. Complete the application tests, inspect the release contents
   and run the privacy check on the proposed Git snapshot.
2. Run the following from the project root in PowerShell 7.2 or newer.

~~~powershell
.\tools\New-UpdateSignature.ps1 -CheckKey
$release = .\tools\New-ReleasePackages.ps1 -SignUpdate
$release | Select-Object Version, Archive, ExecutableSHA256, ArchiveSHA256
$release.UpdateMarker
~~~

3. Create a draft GitHub release with a tag of **v** followed by the exact
   four-part version. Upload only the generated **ctSpaces{version}.zip**.
   The ZIP must contain one root file named **ctSpaces.exe**.
4. Add the complete line printed by **$release.UpdateMarker** to the end
   of the release notes. Keep the opening and closing HTML comment markers.
   Readers see the release notes. The app reads the signature in the raw text.
5. Check the tag, note, ZIP, digest and target commit. Publish the approved
   stable release as latest when ready. Do not reuse an old version number.
   Verify the upgrade from a previous update-enabled installation.

The package command refuses to overwrite an existing ZIP. For an already
reviewed package in this project, use the following to generate its marker
without repackaging.

~~~powershell
.\tools\New-UpdateSignature.ps1 -Archive $release.Archive
~~~

Use the actual archive path in place of **$release.Archive** in a new shell.
This operation compares the contents with the release EXE. Signing a ZIP
does not publish anything.

## What the app verifies

The app asks GitHub for the latest public stable release without an account
or token. It checks the version, signature, asset name, size, digest and exact
project URL. Downloads are restricted to HTTPS and approved GitHub asset
hosts. The signed data covers the version, byte counts and SHA-256 digests of
both the ZIP and the EXE. The app verifies the ZIP before decoding it in
memory and checks the executable again before starting it. It rejects
unsigned releases, changed files, multiple entries and downgrades.

The verified new EXE waits for the launcher to exit, uses the existing
per-user installer to replace the executable and restarts ctSpaces. No
service, update password or second installed program is required. A failed
download leaves the installed file intact. If Windows blocks the restart,
use the usual launcher shortcut.

## Test the updater without publishing

Build the x64 release of the bundled 7-Zip library first. Run the following
from the repository root in a Visual Studio developer shell with PowerShell 7.

~~~powershell
msbuild .\tests\UpdateServiceTests.vcxproj /m:1 /p:Configuration=Release /p:Platform=x64
.\tests\Test-Updates.ps1
msbuild .\tests\UpdateFlowTests.vcxproj /m:1 /p:Configuration=Release /p:Platform=x64
.\build\tests\UpdateFlow\x64\Release\UpdateFlowTests.exe
msbuild .\tests\UpdateProtocolTests.vcxproj /m:1 /p:Configuration=Release /p:Platform=x64
.\build\tests\UpdateProtocol\x64\Release\UpdateProtocolTests.exe
~~~

The tests generate a temporary identity. They exercise transfer, validation,
the release packager, update metadata and archive decoding offline.
The flow suite exercises the real launcher controller with simulated
notifications, downloads, installation and restart. The protocol suite
models the parent and child processes, file identities and failure paths
in memory. Run a real upgrade on a disposable PC before public release.
These tests never require or use a production signing key.
