# SolokPDF backlog

This is the live work scope. Completed results are in [history.md](history.md#completed-backlog).
Record new failures here with a trigger, observable outcome and acceptance
check. Add behavior changes to [features.md](features.md) or
[limitations.md](limitations.md). Next free IDs are B82, C2, D17, E159 and F4.
For code changes, select affected tests from [testing.md](testing.md).

## Open

- B80. Fix incorrect context-menu targets and add actions where users need them.
  Step 1, the F12 bookmark menus and thumbnail menus are implemented.
  Favorites and sidebar headers are next.
  Japanese labels still need verification with translation data. [Implementation plan](context-menu-plan.md)
- B81. Render bookmark page numbers and wrapped titles in the virtual tree.
  With `ShowTocPageNumbers` or `TocWrapText` enabled, open a PDF with long,
  nested bookmarks and varied page labels. Verify that the tree renders the
  enabled options and that scrolling, hit testing and keyboard navigation
  still land on the correct rows. Expose each option in the F12 menu once its
  display works. [Current tree behavior](features.md#virtual-sidebar-trees)

## Not planned

- XFA editing and GoToE are unsupported in both engines.
- The owner froze `src/ng/` on 2026-11-17. SolokPDF build and test coverage
  excludes ng, including verification of shared changes on ng.
- The owner has no plans for GitHub Releases, update checks or release criteria.
- Explorer thumbnails and preview require DLL registration. Default-app
  association already works through `Applications\SolokPDF.exe`.
- Crash-recovery verification, inactive-tab allocation attribution and
  Chrome/Edge rendering comparisons.
