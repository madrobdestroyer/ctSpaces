# Retained builds and QA baselines

## Opening clients and importing setups

- Use a fresh compile-bound fixture for `ClientLinksAndSetupTests`.
  Cover all 31 nonempty action combinations, link identity and scope,
  stale URLs, corrupted records, guarded saves, sealed staging and the
  three setup file versions. Remove an earlier link during review and
  confirm the surviving suggestion still points at the approved URL.
- Exercise **Import setup → Links only** against existing and mixed names.
  Compare file hashes for the whole synthetic collection before and after.
  Only selected client link files and approved startup records may change.
  Check same-address reuse, automatic choices without new links, numbered
  names, archived clients, changed targets, locked files, paging, Back,
  repeated import and the 40-link limit. Confirm that no link opens until
  the matching client launches in a later session.
- Exercise **Add + update** with new, matching, archived and unchecked
  clients in one setup. Confirm **Add new clients** remains the default.
  Review bookmarks for new clients only. Approve a different subset of
  automatic links for each group. Switch modes, cancel, retry, restart and
  verify link destinations. Compare all existing files, including activity
  markers. Test locked and changed targets, newly occupied names, duplicate
  links and a multi-page review. Run a mixed import through the Windows
  file picker on the optimized executable in a private test directory.
- Run `LauncherSessionMenuTests.exe --workspace` from a private build
  directory. It intercepts browser actions and checks running sessions,
  busy state and tab placement from 96 to 240 DPI.
- In an isolated launcher, test Open, partial name → Down → Enter, pins
  and Manage clients → Open now. Keep checked clients independent of the
  highlighted client's startup choices. Exercise empty selections, discard,
  cancel, client changes, restart, 80 visible links and the narrow layout.
- Verify a hands-off setup import writes no startup record. Accept two
  different documentation pages on two synthetic clients. Import launches no
  URLs. On client open, check the intercepted regular-browser request
  has exactly one approved address and no profile arguments.
- Review favorites by client and browser, including duplicate folders
  and Unicode names. Check that added cache data leaves setup unchanged.
  Confirm native browser seeding in new synthetic slots only.

## Client links and transfers

Exercise both Share formats. Switching to a full backup must keep the
checked rows, include both link scopes and save a regular verified backup.
Switching back must restore the previous optional-link setting.

See [links and transfers](../docs/CLIENT_LINKS_AND_TRANSFERS.md). Identify tested executables by SHA-256.

- Build `tests/ClientLinksAndSetupTests.vcxproj` with `LinksFixtureRootHeader` pointing to a private header that defines `CTSPACES_LINKS_FIXTURE_PARENT` as an absolute wide string. Pass `--headless` and an unused direct child of that directory. Use short paths to preserve the application's path budget. The suite uses generated profiles and isolated output.
- First-save regression coverage holds compatible writer handles on the client and parent. Confirm creation with an ordinary marker or browser directory, refusal with no safe child or a multiply linked marker, and refusal on a busy existing target. Recheck `StartupPreferencePublicationTests` and `ConfigPersistenceTests` for the original target-only contract.
- Check launcher navigation, backup selection, Notes link handling, clipboard bounds, guided walkthrough state and restore lifecycle tests when changing these flows. Use simulated clipboard text and browser dispatch. Never feed real credentials or customer profiles into fixtures.
- Check the chain, label and chevron all open one menu. Test empty, partial, archived and selected clients, multiple drafts, cancel, scope changes, stale writes, and exact encoded URLs. Check both themes.
- On a clean collection, round-trip a selected backup and a teammate setup separately. Compare client and shared links, check that setup includes only the selected web bookmarks and approved link choices while excluding Notes, credentials and session files, exercise add, skip, keep both, individual replacement and full replacement, and verify recovery after an interrupted move.

- Check the exact Windows path limit and the longer numbered copy created by **Keep both**. An unsupported destination must be caught before saving Notes. Verify the commit refuses it independently.

## Selecting the test executable

An explicit `-ExePath` takes priority. On an initialized server workspace,
the default is `build/server/retention.json`. Other retained workspaces use
`build/retained/retention.json`. A checkout without either manifest uses
`dist/x64/Release/ctSpaces.exe`. A malformed or mismatched active manifest
stops verification so a different EXE cannot silently take its place.

For a release candidate, verify its exact file with
`tests/Test-Release.ps1 -ExePath <candidate>`. Run
`qa/Verify-Retention.ps1` independently to check the retained files.
Use new artifact directories for `qa/Test-ExecutableResolution.ps1` and
`qa/Test-Retention.ps1` when modifying this selection logic.

Keep retention manifests, test results, browser data and recovery copies local.
Check that test directories are disposable before running a fixture.

Run the [offline release and updater tests](../docs/UPDATES.md) before approving an update.
