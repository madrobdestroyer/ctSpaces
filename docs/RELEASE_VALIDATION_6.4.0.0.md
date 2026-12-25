# ctSpaces 6.4.0.0 validation

The Windows x64 release shows **6.4** on the launcher. The unsigned ZIP
contains one file at the archive root. The extracted executable and the
installed executable matched the release image byte for byte.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `ctSpaces6.4.0.0.zip` | 2,937,215 | `5089481F4F1A7855E7826F7DF27C2238D5ADED44F1B65E1DFB466382548D0225` |
| `ctSpaces.exe` | 7,135,232 | `B5C200557C7D6509F318022DE26A7BF6AFC31A3197E9782F5FD1886600CD6BFA` |

## Release executable

The optimized build completed with zero warnings and zero errors. Checks
covered the version resources, bundled 7-Zip 26.02, embedded starter archive,
Windows imports, matching debug symbols and the single-file ZIP. Both
existing Windows shortcuts resolved to the updated installation.

Ten scenarios on a private Windows desktop exercised the extracted EXE.
They covered the launcher and link menu, input and selection, busy profile
folders, link editing, cancel and save, the manager and backup picker,
setup review, resizing, and light and dark layouts.

- Typing part of an existing name and using **Down**, **Escape**, **Down**
  and **Enter** targeted the correct client. No partial client appeared.
- Compatible folder handles allowed normal operations. A deliberate lock on
  the actual Chromium Preferences file stopped startup without changing it.
  An initial test runner error while enumerating a closing dialog was
  corrected. The complete ten-scenario run then passed.
- An extra release session selected **Full profile backup** ten times.
  Switching formats preserved selected clients and the setup link preference.
  The dialog showed the privacy warning, reviewed all three links, disabled
  saving without a selection, and allowed cancellation.

## Backup and transfer exercises

A separate test build used controlled file dialogs, clipboard input and
browser requests. Its SHA-256 was
`9122F3BE746727E8C2E54A5002851F21A953724484CD088E5A662CA2215987C9`.
Fourteen scenarios passed across 23 app sessions. They included work-browser
routing, encoded query strings, new-client setup, repeat imports, merge,
keeping both copies, replacement and rejecting a stale restore preview.

In four additional sessions, **Share → Full profile backup** created a
verified archive. **Restore backup** recovered all 23 synthetic client files
byte for byte. These included Notes and sample Edge and Chrome files for
cookies, sessions, history, preferences, bookmarks and saved logins. The
test also checked client and all-client links and preserved an unrelated
client. **Setup only** excluded the browser and Notes fixtures. Importing a
setup without links left the new client without saved links.

These checks establish file preservation. They cannot establish whether a
browser or website will accept an existing sign-in after a move. No live
accounts, real sign-in information, external browser navigation or second
computer were used. Store full backups privately because they are unencrypted.

## Regression tests

All 12 native suites passed. The final Share dialog revision was followed
by fresh runs of launcher input, backup selection, Notes link context and
guided walkthrough tests. The other eight suites and the installer tests
ran earlier in the same 6.4 cycle. Comparing the 587 production inputs
identified changes only in the two transfer and selection views, the
dialog resource and the guided walkthrough after those runs.

| Area | Verified coverage |
| --- | --- |
| Launcher input and selection | 186 checks, then 300 additional cases with 2,500 checks and exactly one launch request per case |
| Links, setup and restore planning | 90 checks, including the exact path limit and rejection of overlong **Keep both** destinations during preview and at commit |
| Restore lifecycle and failed moves | 78 and 52 checks across the two suites |
| Backup selection | 74 checks |
| Notes link context and clipboard URL handling | 872 and 125 checks |
| Startup publication, Chromium JSON and Firefox preferences | 215, 3,575 and 129 checks |
| Configuration persistence and walkthrough | Conflict, staging, publication, first-run and revision tests |
| Installer | 20 simulated runtime scenarios and two version metadata scenarios |

This was a targeted regression pass. The full historical stress and
large-archive matrices were outside its scope. See the
[transfer guide](CLIENT_LINKS_AND_TRANSFERS.md) for restore behavior and
the [release notes](../RELEASE_NOTES_6.4.0.0.md) for installation.
