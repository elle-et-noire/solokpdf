# SolokPDF backlog

This is the live work scope.
Record new failures here with a trigger, observable outcome and acceptance
check. Add behavior changes to [features.md](features.md) or
[limitations.md](limitations.md). Next free IDs are B83, C2, D17, E159 and F4.
For code changes, select affected tests from [testing.md](testing.md).

## Open

### B82. Make reader controls easier to find

Review the proposed decisions before implementing the steps below in order.
[ADR-013](adr/013-group-controls-by-task.md#決定) · [ADR-014](adr/014-show-solokpdf-capabilities.md#決定)

1. **Settings and Help (done).** Remove the update-check row and its value from
   Settings and palette results. Verify that old preferences with
   `CheckForUpdates = true` still load. Put Keyboard Shortcuts and SolokPDF
   help in the Help menu. Let F1 open the in-app shortcuts dialog. Keep the
   clearly attributed upstream links in About.
2. **Home (done).** Give the labeled Open action priority when there is no history.
   Show file search and the view switch when there are file entries to browse.
   Verify first launch, both populated views and a search with no matches.
   A search that filters every entry must keep its field and query.
3. **Reader layout (done).** Group the page field, total and page arrows. Put history
   navigation in Go To in the default layout. Keep essential reading controls
   in a single toolbar row at the reference width of 430 pixels by moving
   secondary actions to existing menus. Group Bookmarks and Thumbnails directly
   under View. Keep the sidebar close control visible and use the existing title
   wrapping support for the narrow outline. Verify that page arrows move one
   page and that page, zoom, search and print controls are reachable at both widths.
4. **Search and annotations (done).** Group the query, match count, match navigation
   and results-window action in the find bar. Verify switching views keeps the
   query and matches. Group frequently used markup and comment actions together,
   move less used shapes to a menu, and separate saving from editing tools.
   Verify that users can identify the output and save to the intended file.
5. **Review.** In hidden-desktop Debug runs, compare default layouts at 960 and
   430 pixels. Check mouse and keyboard access, named controls, and focus when
   resizing. Review initial routes for opening, finding, jumping to a page and
   highlighting without instructions. Check tab switching, Windows print
   dialog entry, and label fit with different DPI and UI languages.

Reuse `ad-hoc-b70-settings`, `ad-hoc-home-empty-search`, `ad-hoc-toc-context-menu`,
`solok-menu-layout`, `find-float-switch-results`, `pdf-edit-toolbar-interaction`,
and `print-dialog-multi-file`. Update the default-width expectation in
`toolbar-wrap` and retain coverage for user-configured toolbars. Record the
observed results and any additional checks with each change.

## Not planned

- XFA editing and GoToE are unsupported in both engines.
- The owner froze `src/ng/` on 2026-11-17. SolokPDF build and test coverage
  excludes ng, including verification of shared changes on ng.
- The owner has no plans for GitHub Releases, update checks or release criteria.
- Explorer thumbnails and preview require DLL registration. Default-app
  association already works through `Applications\SolokPDF.exe`.
- Crash-recovery verification, inactive-tab allocation attribution and
  Chrome/Edge rendering comparisons.
