# ctSpaces

ctSpaces is a native Windows launcher for working with multiple clients.
Give each client a separate set of browser profiles, notes, and startup
choices. A saved work link opens in your regular browser, where you can use
your work account without opening that page inside a client profile.

## Install ctSpaces 6.6 for Windows x64

[Download the 6.6.1.0 ZIP](https://github.com/madrobdestroyer/ctSpaces/releases/download/v6.6.1.0/ctSpaces6.6.1.0.zip).
Already on 6.6? Choose **Update** when prompted. For a manual install,
close client windows, Notes and the launcher. Extract the ZIP, run
`ctSpaces.exe` and choose **Yes**. Existing clients and settings stay in place.
Earlier versions need this manual install once to receive future update prompts.

## Open a client

1. Search for the client, press **Down** to select the match, then press
   **Enter** to open it. You can also select a pinned client.
2. In **Manage clients**, choose what to open with the client. You can launch
   its browser profile, its notebook, and selected work links.
3. To save a work link, select a client and use **Add link** or **Configure
   links**. Choose whether the link belongs to this client or all clients.

Browser storage is separate for each client and browser. Windows or browser
policies can still sign in a work account automatically. Check the active
account and tenant before making administrative changes.

## Share setup or back up data

**Setup only** shares the clients you select. Review bookmarks, link addresses,
icons, browser choices, and suggested startup links before sending the file.
The recipient chooses which automatic links to enable. **Links only** updates
existing clients. **Add + update** also creates missing clients in one import.

Use a **full backup** for recovery. It can contain private browser data and
notes. Moving a profile between computers does not guarantee a working login.
Keep exports and backups in an approved location outside this source tree.

## Stay up to date

When a new release is available, choose **Update** to close the launcher,
verify and install the new app, then reopen it. **Later** leaves your work
alone. Use **Help → Check for updates** for a manual check.
Read [Updates and recovery](docs/UPDATES.md) for release instructions.

## Build and verify

The version in [version.h](version.h) identifies the source. Use the ZIP above
for installation or build from source with the steps below.

On Windows, install Visual Studio with the C++ desktop workload, the v145
toolset, and a Windows SDK. Run these commands in a Visual Studio developer
shell from the repository root.

```powershell
git submodule update --init --recursive
msbuild .\ctSpaces.sln /m:1 /p:Configuration=Release /p:Platform=x64
.\tests\Test-Release.ps1 -ExePath .\dist\x64\Release\ctSpaces.exe
```

Read [Contributing](CONTRIBUTING.md) for source checks and
[QA](qa/README.md) for isolated test guidelines. Use synthetic profiles for
testing. Keep live client files and credentials out of source control.

## Documentation

- [Quick start](docs/COLLEAGUE_QUICK_START.md) and [User guide](docs/USER_GUIDE.md)
- [Manage clients, links and transfers](docs/CLIENT_LINKS_AND_TRANSFERS.md)
- [Data, backup and privacy](docs/DATA_BACKUP_AND_PRIVACY.md)
- [Installation and updates](docs/INSTALLATION_AND_UPDATES.md)
- [Developer guide](docs/DEVELOPER_GUIDE.md) and [documentation index](docs/README.md)

## License

ctSpaces is licensed under the [Mozilla Public License 2.0](LICENSE).
See [Bundled 7-Zip library](7zip/README.md) for the compression dependency.
