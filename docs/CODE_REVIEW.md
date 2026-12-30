# M8.1 Code Review

Checklist applied to both Rehan's and Azlan's components on branch `feature/M8.1-integration-testing` (base `9be0e77`, PR #22 merged):

- Ownership & scope
- Invariants & state consistency
- Exception safety & rollback
- UI / model synchronization
- Persistence compatibility & recovery
- Duplicate controls
- Error messages & validation
- Performance & iteration patterns

---

## Fixes Applied in M8.1

### 1. `MainWindow::applySort()` overwrote `FileListModel::sort()` order (Rehan)
- **File:** `src/ui/main_window.cpp`
- **Issue:** In directory mode, `applySort()` called `fileModel_->sort(sortColumn_, sortOrder_)` and then unconditionally ran `proxyModel_->sort(sortColumn_, sortOrder_)`. The proxy sort did not treat symbolic links as size `0`, overriding `FileListModel`'s intended ordering.
- **Fix:** Run `proxyModel_->sort(sortColumn_, sortOrder_)` only when `isSearchMode()` is true; in directory mode, clear proxy sorting with `proxyModel_->sort(-1, Qt::AscendingOrder)` so `FileListModel::sort()` order is preserved.
- **Test coverage:** Verified in `tests/test_ui_integration.cpp` (sorting by Size with symlink `shortcut` first/last after toggling Ascending).

### 2. Generic failure messages hid `FileSystem::lastErrorText()` (Rehan)
- **Files:** `src/ui/main_window.h`, `src/ui/main_window.cpp`
- **Issue:** `createDirectory()`, `moveSelectedToRecycleBin()`, and `moveCurrentDirectoryToRecycleBin()` displayed hardcoded fallback strings instead of the typed backend error recorded in `lastErrorText()`.
- **Fix:** Added `MainWindow::failureText(const QString &fallback)` helper and wired those three paths to surface `fileSystem_.lastErrorText()` when non-empty.

---

## Azlan's Components Review

Reviewed: `src/filesystem/file_system_metadata.cpp`, `src/filesystem/file_system_persistence.cpp`, `src/ui/recycle_bin_dialog.cpp`, `src/main.cpp`.

### Strengths
- **Metadata & persistence safety:** Both `IFSMETA1` (v2, backward-compatible with v1) and `IFSBLOCK` (v1) enforce magic bytes, version checks, capacity checks, bounded payload/record/string limits, CRC32 checksums, FNV-64 manifest pairing, atomic `.tmp` write + rename, and `.bak` preservation only when the previous file is structurally valid.
- **Startup recovery (`main.cpp`):** Loads saved state before showing `MainWindow`, refuses to overwrite corrupt save files on unrecoverable failure, notifies on backup recovery, and seeds `/Root/Documents/notes.txt` only on first launch.
- **Recycle Bin UI (`recycle_bin_dialog.cpp`):** Displays original paths, file sizes, block counts, and empty directory nodes; requires confirmation before permanently emptying the bin.

### Findings (non-blocking, tracked for M8.2 / cleanup)
1. **`RecycleBinDialog::restoreSelected()` generic error message:** Displays a hardcoded warning on failure instead of surfacing `fileSystem_.lastErrorText()` (same pattern fixed in `MainWindow`).
2. **`RecycleBinDialog::refreshEntries()` / `emptyBin()` empty check:** Checks `root->firstChild != nullptr`. Currently safe because `moveToRecycleBin()` mirrors `/Root/...` under `/RecycleBin`, but it would not enable Empty if a file were ever placed directly in `root->files`.
3. **Duplicated serialization helpers:** `file_system_metadata.cpp` and `file_system_persistence.cpp` each define their own CRC32 and little-endian encoding helpers instead of sharing an internal header.
4. **Linear scans in serialization & UI:**
   - `collectTree()` / `collectFiles()` and `RecycleBinDialog::appendDirectory()` index `LinkedList` with `get(i)` in loops ($O(F^2)$ per directory instead of $O(F)$ via `forEach`).
   - `blockIdForPointer()` / `findBlockId()` scan `diskCapacity()` blocks linearly ($O(B)$ per file) instead of checking `block->blockId`.

---

## Rehan's Components Review

Reviewed: `src/ui/main_window.{h,cpp}`, `src/ui/file_list_model.{h,cpp}`, `src/ui/directory_tree_model.{h,cpp}`, `src/ui/file_filter_proxy_model.cpp`, `src/ui/search_results_model.cpp`, `CMakeLists.txt`.

### Strengths
- **Command integration:** `MainWindow::runCommand()` isolates command failures and exceptions so `CommandHistory` stacks stay consistent.
- **Model separation:** `DirectoryTreeModel`, `FileListModel`, `SearchResultsModel`, and `FileFilterProxyModel` cleanly separate tree navigation, directory listing, search results, and extension filtering.
- **Reusable UI library:** Extracting `intellifs_ui` as a static library in `CMakeLists.txt` allows both `IntelliFS` and `test_ui_integration` to share exact production UI code without duplication.

### Findings (non-blocking, tracked for M8.2 / cleanup)
1. **`FileListModel::sort()` comparator complexity:** Calls `directory_->files->get(index)` / `symbolicLinks->get(index)` inside `std::stable_sort`, making sort $O(F^2 \log F)$ instead of $O(F \log F)$.
2. **Nested model reset in `FileListModel`:** `setDirectory()` and `refresh()` call `beginResetModel()`, then call `rebuildRows()` -> `sort()`, which emits a nested `beginResetModel()` / `endResetModel()`.
3. **`Graph` and search `LinkedList::get(i)` loops:** Same quadratic iteration pattern noted in the architecture review (`src/core/graph.h`, `src/filesystem/file_system_search.cpp`, `src/filesystem/file_system_file.cpp`, `src/filesystem/internal/file_system_impl.h`).
4. **Test coverage scope:** `test_integration_e2e.cpp` exercises `moveToRecycleBin`, `restoreFromRecycleBin`, and `emptyRecycleBin`, and `test_ui_integration.cpp` drives directory selection, sorting, extension/category filters, search/clear, Properties, context menu, Move to Bin, Recycle Bin dialog, and Open Editor. Additional coverage for `permanentlyDeleteFromRecycleBin`, Editor Save, Toggle Read-only click, and DuplicateNameDialog can be added in M8.2.

---

## Verification Results

- `cmake --build /home/rehan/Projects/IntelliFS/build` — succeeded (`libintellifs_ui.a`, `IntelliFS`, `test_ui_integration`).
- `ctest --test-dir /home/rehan/Projects/IntelliFS/build --output-on-failure` — **30/30 passed** in `0.71 sec` (including `integration_e2e` and offscreen `ui_integration`).
