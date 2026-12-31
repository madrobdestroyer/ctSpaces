# ctSpaces development overview

The [version header](../version.h) sets the build version. Use the
[developer guide](DEVELOPER_GUIDE.md) for the source layout and the
[test guide](../qa/README.md) for regression coverage.

## Release 6.6.1.0

About shows the full installed version. The launcher title keeps the short
major and minor version. Installed 6.6.0.0 copies can update in the app.

## Release 6.6.0.0

This is the first release with the signed in-app updater. Install it once
from the one-EXE ZIP. Preserve the existing Windows data directory, the
trusted verification key, and the release naming format for later upgrades.
See [Installation and updates](INSTALLATION_AND_UPDATES.md).

## Behavior to preserve

- **Manage clients** owns startup choices, profile actions, setup import,
  sharing, backup, and restore.
- Client profiles keep separate browser storage. Work links, including links
  selected at startup and links in Notes, open in the regular browser.
- Setup import can add missing clients and update links for matching clients.
  Review automatic links before enabling them. Existing clients keep their
  profiles, bookmarks and notes. Full restore defaults to merge.
- Exercise partial name selection, busy startup files, stale destinations,
  mixed imports, interrupted saves, and recovery with isolated test data.

Keep private handoffs, build evidence, and client data in the local workspace.
Follow the [publication checks](../CONTRIBUTING.md#check-a-public-snapshot)
before pushing a snapshot. A source commit does not authorize a release.

For publishing and recovery, see [Updates](UPDATES.md). Keep the local release identity private.
