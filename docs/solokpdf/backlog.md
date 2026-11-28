# SolokPDF backlog

This is the live work scope. Completed results are in [history.md](history.md#completed-backlog).
Record new failures here with a trigger, observable outcome and acceptance
check. Add behavior changes to [features.md](features.md) or
[limitations.md](limitations.md). Next free IDs are B81, C2, D17, E159 and F4.
For code changes, select affected tests from [testing.md](testing.md).

## Open

- B80. Fix incorrect context-menu targets and add actions where users need them.
  Step 1 and the F12 bookmark highlight toggle are implemented. Next are the
  bookmark row and blank-space actions.
  Japanese labels still need verification with translation data. [Implementation plan](context-menu-plan.md)

## Not planned

- XFA editing and GoToE are unsupported in both engines.
- The owner froze `src/ng/` on 2026-11-17. SolokPDF build and test coverage
  excludes ng, including verification of shared changes on ng.
- The owner has no plans for GitHub Releases, update checks or release criteria.
- Explorer thumbnails and preview require DLL registration. Default-app
  association already works through `Applications\SolokPDF.exe`.
- Crash-recovery verification, inactive-tab allocation attribution and
  Chrome/Edge rendering comparisons.
