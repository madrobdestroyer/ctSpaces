# ctSpaces 6.3.6.0 validation

The [Windows x64 ZIP](https://github.com/madrobdestroyer/ctSpaces/releases/download/v6.3.6.0/ctSpaces6.3.6.0.zip)
contains one file, `ctSpaces.exe`. Its Windows file version is **6.3.6.0**.
The launcher’s short label remains **6.3**.
See the [release notes](../RELEASE_NOTES_6.3.6.0.md) for update steps.

## Opening a filtered client

In the previous launcher, pressing **Down** after typing `cme` could
highlight `Acme` while leaving `cme` in the edit field. The default action
could then create a profile named `cme`. A Windows control trace reproduced
the difference between the selected row and the text submitted by Enter.

The [launcher input tests](../tests/LauncherInputValidationTests.cpp)
reproduced 13 failed checks in a set of 186 on the earlier implementation.
The corrected launcher passed all 186 checks across 25 scenarios. Arrow
selection now fills the full name before Enter. Tests covered selection by
mouse, multiple matches, repeated Enter, cancellation, editing after a
selection and failure to copy the selected name.

A separate test ran the production selection handlers with a native
Windows dropdown and a hidden owner on an isolated desktop. It passed
331 checks over 50 sequences, including ten choices sent directly to
the native list by mouse messages. The test supplied the focus target
and intercepted Open. It sent no device input.

The ten rounds each added 30 search cases. Across the 300 cases, ten
queries included mixed case, punctuation, spaces, accented text, Japanese,
Cyrillic and emoji. Each query was tested with one through five matching
clients across six input sequences. Each case verified the full name,
the **Open** button and one intercepted request for the intended client.
The test checked that the partial search had no client directory.

## Profile startup on Windows

The earlier directory check reproduced **Cannot Open Profile** with
**Windows error 32**. Both 6.3.5.0 release revisions and the source before
this repair used the same directory check. A program holding write access
to a folder could prevent a startup edit even when the browser’s
`Preferences` file was free. Profiles that needed no edit could still open.

The new code first tries the original protection. On a sharing violation,
it can accept an existing directory writer on NTFS after checking the path
and binding a direct child. It keeps the directory handles open without
delete sharing through publication and recovery. A file lock or an
unverifiable path still stops the launch.

The following checks used disposable profiles.

| Check | Observed result |
|---|---|
| [Preferences JSON](../tests/BrowserPreferencesJsonTests.cpp) | 3,575 checks passed, including concurrent folder writers, a locked file, a retry after release and unchanged settings. |
| [Startup publication](../tests/StartupPreferencePublicationTests.cpp) | 215 checks passed across 40 adapter scenarios. The tests also refused missing and multiply linked targets when the parent required a file to keep it bound. |
| [Launcher](../tests/BrowserTabLayoutUiTests.cpp) | 77 checks passed in 41 scenarios. All 42 process requests were intercepted. |
| Shared folders | Edge, Chrome and Brave each made one launch request in each of three folder positions. The test inspected the edited startup and layout settings before accepting the request. The comparison client, Notes, cookies and saved session stayed byte-identical. |
| Busy preferences | The launcher stopped before writing client data or requesting a browser process. |
| Independent process | In 12 runs a second process held three folders open at once, including paths with spaces and Japanese text. The old open mode returned error 32 in each run. The repaired tests passed while the handles remained open. |

## Build and package

The Release x64 application build completed with zero warnings and zero errors.
The executable matched its debug symbols. The embedded starter archive and
bundled 7-Zip 26.02 passed the release checks. Extraction of the final ZIP
produced exactly the tested executable. The executable's import table lists
only Windows libraries. The application is unsigned.

| File | Bytes | SHA-256 |
|---|---:|---|
| `ctSpaces6.3.6.0.zip` | 2,902,659 | `5F06572979802EF207EEA77F8885CC77ABBAF79D5C7F66662FF27CB624172FB4` |
| `ctSpaces.exe` | 6,959,104 | `0C9F237BB45D8FC3A393C6BF2AFA1F11DF46145669117F95772207073A912CCC` |

## Background test results

The initial 89 suites reported 18,747 checks. Ten full rounds passed on
the same build. The first four completed before an interruption. A later
attempt stopped during test setup because the Python command pointed to a
Windows shortcut. Neither partial attempt counted. After verifying the test
tools and inputs, we reran the fifth round in full, including its supporting
checks. Each round checked the executable, symbols and source inputs before
and after the run. The 89 suites cover the launcher,
browser settings, profiles, client isolation, Notes, Undo, save recovery,
installation decisions, backup and restore. Each round repeated the
earlier launcher, address, Notes and recovery cases alongside the new
client selection cases.

The core column counts the results reported by the suites, focused tests
and new cases together. Those programs report a mix of assertions and
scenario groups. The focused and new columns count cases within that total.
The final three columns report additional checks.

| Round | Core results | Focused tests | New cases | Generated checks | Recovery checks | Filesystem checks |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 25,128 | 173 | 30 | 12,336 | 154 | 504 |
| 2 | 25,131 | 174 | 30 | 12,336 | 154 | 504 |
| 3 | 25,143 | 175 | 30 | 12,336 | 154 | 504 |
| 4 | 25,192 | 177 | 30 | 12,336 | 154 | 504 |
| 5 | 25,188 | 178 | 30 | 12,336 | 154 | 504 |
| 6 | 25,201 | 179 | 30 | 12,336 | 154 | 504 |
| 7 | 25,312 | 181 | 30 | 12,336 | 154 | 504 |
| 8 | 25,311 | 181 | 30 | 12,336 | 154 | 504 |
| 9 | 25,200 | 180 | 30 | 12,336 | 154 | 504 |
| 10 | 25,221 | 181 | 30 | 12,336 | 154 | 504 |

Each round also passed four companion tests covering shortcut transactions,
Chromium session fixtures and both starter-profile sanitizers. The recovery
tests exercised folder selection, restore and file hashing. The filesystem
tests covered 49 modes per round.

### Test maintenance

A temporary-profile test previously stopped waiting after ten seconds.
One successful setup took more than eleven seconds on the test machine.
The test now waits for the worker and checks its busy flag before teardown.
The browser launcher test script checks all nine folder-sharing combinations
and the busy-file refusal. At warning level 4, the input and browser test
builds emitted 27 and 32 warnings respectively. Their codes, messages and
surrounding source matched the earlier test builds. A second build with
the standalone test scripts produced the same results.

## Limits

Browser launches were intercepted. No live browser session, real client
profile, user clipboard or visible desktop was used for these checks.
The tests do not identify the program that held a folder open on a reported
machine. They do not establish compatibility with every filesystem or
organization’s application policies. Live upgrades, cross-machine recovery,
cloud storage, device interaction and the separate archive corpus and
interruption tests were outside this run.
