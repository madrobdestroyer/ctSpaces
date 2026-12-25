# Retained builds and QA baselines

## Client links and transfers

Exercise both Share formats. Switching to a full backup must keep the
checked rows, include both link scopes and save a regular verified backup.
Switching back must restore the previous optional-link setting.

See [links and transfers](../docs/CLIENT_LINKS_AND_TRANSFERS.md) and the [6.4.0.0 test results](../docs/RELEASE_VALIDATION_6.4.0.0.md). Identify tested executables by SHA-256.

- Build `tests/ClientLinksAndSetupTests.vcxproj` with `LinksFixtureRootHeader` pointing to a private header that defines `CTSPACES_LINKS_FIXTURE_PARENT` as an absolute wide string. Pass `--headless` and an unused direct child of that directory. Use short paths to preserve the application's path budget. The suite uses generated profiles and isolated output.
- First-save regression coverage holds compatible writer handles on the client and parent. Confirm creation with an ordinary marker or browser directory, refusal with no safe child or a multiply linked marker, and refusal on a busy existing target. Recheck `StartupPreferencePublicationTests` and `ConfigPersistenceTests` for the original target-only contract.
- Check launcher navigation, backup selection, Notes link handling, clipboard bounds, guided walkthrough state and restore lifecycle tests when changing these flows. Use simulated clipboard text and browser dispatch. Never feed real credentials or customer profiles into fixtures.
- Check the chain, label and chevron all open one menu. Test empty, partial, archived and selected clients, multiple drafts, cancel, scope changes, stale writes, and exact encoded URLs. Check both themes.
- On a clean collection, round-trip a selected backup and a teammate setup separately. Compare client and shared links, check that setup omits browser and Notes data, exercise add, skip, keep both, individual replacement and full replacement, and verify recovery after an interrupted move.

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

The original workstation retention manifest is `build/retained/retention.json`. It records
one working version, one rollback, their exact symbols and review records,
the public release files and the required build library. Project review uses the verified path in `Current.Exe`. A server workspace
can keep that file alongside its matching symbols in the project.

Active application test wrappers resolve their default EXE through
`qa/Resolve-Executable.ps1`. With a local retention manifest, this verifies
the configured working EXE's actual hash and length. Explicit `-ExePath`
arguments retain priority. A checkout without a retention manifest uses
`dist/x64/Release/ctSpaces.exe`, allowing the normal local build workflow.
Native-only test selections keep their existing handling of a missing
runtime EXE. `Test-Release.ps1 -SourceOnly` continues to inspect source only.

Run these commands from the project root in a background PowerShell session.

```powershell
pwsh -NoProfile -File .\qa\Verify-Retention.ps1
pwsh -NoProfile -File .\qa\Capture-Baseline.ps1 -ArtifactDirectory (Join-Path $PWD 'build\qa-next-baseline')
pwsh -NoProfile -File .\qa\Stage-Rollback.ps1 -ArtifactDirectory (Join-Path $PWD 'build\qa-rollback-check')
```

Verification compares the selected EXE/PDB pairs, review metadata, public
files, build inputs and preserved QA inputs against the manifest. Source
paths and their parents must be ordinary paths. A changed or missing
retained payload stops verification.

Baseline capture first verifies retention, then freezes the current Git
source inventory, production source paths, build inputs and preserved QA
scripts. It writes `protected-before.json`, `production-inputs.json`,
`validation-inputs.json` and `baseline.json` under the fresh artifact folder.
Source records contain their original path, snapshot path, length and
SHA-256. These records can fence the next build and test run. Capture
imports the selected current and rollback guards from the retention
manifest. Historical delivery guard lists remain historical evidence.

When intentionally editing a preserved QA runner, use `-RefreshQaInputs`
on baseline capture. The baseline records each changed QA input and its
old and new hash. This switch permits fresh QA source capture while all
application, public release and build dependency pins still verify.

Rollback staging copies the single retained rollback EXE, PDB and review
metadata into the fresh directory and verifies their actual bytes. It
creates a `result.json` receipt. The staging directory is disposable after
its receipt is sealed by the cleanup manifest.

Use the new baseline for future work. The scripts retained under the old
`build/qa12*` paths describe their completed runs and can contain historical
binary paths. A full replay requires reproducing the inputs appropriate to
that historical run. The prior restricted archive wrapper and mutation
scopes remain subject to the handoff's recorded limits.

For the next successful delivery, the formerly working version becomes
the single rollback only after the new candidate passes qualification and
delivery verification. Update the retention manifest to the exact tested
hashes and verify it before pruning the former rollback or disposable
compiler/test outputs. Preserve the current source, useful QA scripts,
small result records and the matching symbols for the two selected builds.

The focused helper regression uses an isolated fixture and records its
cases without launching either application.

```powershell
pwsh -NoProfile -File .\qa\Test-Retention.ps1 -ArtifactDirectory (Join-Path $PWD 'build\qa-retention-helper-check')
```
