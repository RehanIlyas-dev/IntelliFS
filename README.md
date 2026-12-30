# IntelliFS

A virtual file system simulator built from scratch in C++17 and Qt 6 to demonstrate data structures and algorithms.

## Project Information

| Field           | Detail                                                                 |
| --------------- | ---------------------------------------------------------------------- |
| Course          | Data Structures and Algorithms, 3rd semester                           |
| Instructor      | Sir Nazeef                                                             |
| Team            | Rehan Ilyas (2025-CS-65), Azlan Farooq (2025-CS-102)                   |
| Duration        | 18-day development plan, 9 milestones                                  |
| Language        | C++17, no third-party container or storage library for core structures |
| GUI             | Qt 6 Widgets                                                           |
| Build           | CMake, Ninja                                                           |
| Version control | Git, GitHub                                                            |

## Overview

IntelliFS simulates a file system entirely in memory. It stores directories, files and fixed-size disk blocks using custom data structures written for this course. It does not modify the host operating system's filesystem.

The host filesystem is never touched. M7.1 persists directory/file metadata, symbolic links, recycle-bin mappings and virtual disk block contents in versioned binary save files. Startup rebuilds metadata before restoring block bytes; checksums and paired backups provide corruption recovery.

The application provides a Qt main window with a directory tree, file table, toolbar and context menus, a UTF-8 text editor for any text or source file with syntax highlighting, undo and redo for file commands, symbolic links with cycle detection, and a recycle bin.

## Current Status

Status is current as of 29 December 2026. `main` contains all milestones through M7.2 (PR #22 merged). M8.1 is on `feature/M8.1-integration-testing` (PR #23 open). M8.2 is implemented on `feature/M8.2-performance-optimization` (stacked on M8.1).

| Milestone  | Deliverable                                                                       | Status                                                                |
| ---------- | --------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| M1.1       | Qt6 and CMake setup, `.gitignore`, Git workflow                                 | Complete, merged                                                      |
| M1.2       | Array, Linked List, N-ary Tree with tests                                         | Complete, merged                                                      |
| M2.1       | All seven data structures with tests                                              | Complete, merged                                                      |
| M2.2       | `FileSystem` facade with PIMPL, block manager, file index, directory file lists | Complete, merged                                                      |
| M3.1       | Path resolution, file and directory CRUD, rename, copy, move, block storage tests | Complete, merged                                                      |
| M3.2       | BFS name and extension search, recursive listing                                  | Complete in main and azlan                                             |
| M4.1       | Qt text editor, UTF-8 content, block-backed read and write, syntax highlighting | Complete in main and azlan                                             |
| M4.2       | Command classes with execute and undo, plus undo/redo UI                          | Complete in main and azlan                                             |
| M5.1       | Symbolic links with DFS cycle detection and link-aware operations                 | Complete in main and azlan                                             |
| M5.2       | Recycle bin backend, move-to-bin UI, listing, restore, empty-bin and block freeing | Complete in azlan; backend also in main                                |
| M6.1       | Main window, file browser UI, context menus, dialogs, icons, status bar            | Complete in main and azlan                                             |
| M6.2       | Properties, sorting, extension/category filtering and advanced search             | Complete in main and azlan                                             |
| M7.1       | Save/load system: metadata, blocks, startup restore and corruption recovery                | Complete, merged (PR #21)                                                  |
| M7.2       | Error handling, custom exceptions, permission simulation and boundary tests                | Complete, merged (PR #22)                                                  |
| M8.1       | Integration testing (backend E2E, offscreen Qt UI harness), code review and bug fixes      | Complete on `feature/M8.1-integration-testing`, PR #23 open                |
| M8.2       | Performance & optimization (Big-O, allocations, UI caching, ASan/LSan checks)              | Complete on `feature/M8.2-performance-optimization`, pending PR            |

## Architecture

```
Custom data structures (src/core)
    Array, LinkedList, HashMap, Stack, Queue, Graph, NaryTree
                |
Filesystem components (src/filesystem)
    BlockManager, FileIndex, PathResolver, FileSearchResult, SymbolicLink
                |
FileSystem facade (src/filesystem/file_system*.cpp)
    PIMPL, CRUD, search, path resolution, block-backed content access,
    symbolic links with Graph cycle detection, recycle bin
                |
Commands (src/commands)
    Command interface, CommandHistory, create / delete / rename / copy / move commands
                |
Qt UI (src/ui)
    MainWindow, DirectoryTreeModel, FileListModel, Entry dialogs,
    FilePropertiesDialog, RecycleBinDialog, style icons, TextEditorWidget
```

`FileSystem` hides its implementation behind a `std::unique_ptr<Impl>` (PIMPL). `Impl` owns a `BlockManager`, a `NaryTree`, a `FileIndex` and a `Graph` for symbolic link cycle detection. `BlockManager` is the authority for file content. `FileNode.content` is a synchronized cache refreshed on read and write.

### Implemented Components

- **Core structures:** `array.h`, `linked_list.h`, `hash_map.h` with separate chaining and rehash, `stack.h`, `queue.h`, `graph.h` with adjacency lists, BFS and DFS cycle detection, `nary_tree.h`.
- **Virtual disk:** `block_manager.h` uses 64-byte blocks. Writes reuse existing blocks when content fits, extend the contiguous run when possible, and relocate to another free run before releasing old blocks. Failed growth leaves the original file untouched.
- **M7.1 persistence (Rehan + Azlan):** `saveMetadata()` / `loadMetadata()` serialize and rebuild directory/file metadata, timestamps, read-only flags, symbolic links, Recycle Bin origin maps and block references in a versioned `IFSMETA1` binary file (version 2 loads version 1 saves with flags defaulting to false). `saveDiskContents()` / `loadDiskContents()` persist the virtual disk's 64-byte blocks in a versioned `IFSBLOCK` snapshot. `saveState()` writes the block snapshot then metadata; `loadState()` reconstructs metadata first, validates the block snapshot against it, and swaps the restored filesystem into place only after the full state loads. Both files use CRC32 and `.bak` recovery. The GUI loads on startup and saves on close.
- **M7.2 error handling (Rehan + Azlan):** `file_system_errors.h` defines `ErrorKind` and `FileSystemException` derived from `std::runtime_error` (`DiskFullException`, `DuplicateNameException`, `InvalidPathException`, `PermissionDeniedException`). `FileSystem` records `lastErrorKind()` / `lastErrorText()` and converts failures into typed exceptions through `throwLastError()`. `setReadOnly()` / `isReadOnly()` simulate permissions on files and directories; read-only entries reject writes, renames, moves and deletes while reads remain allowed. `input_validation.cpp` shares name and path checks across dialogs, `DuplicateNameDialog` proposes a unique name, `ErrorReporter` maps exception kinds to `QMessageBox` messages, and `MainWindow::runCommand()` catches exceptions so history stays consistent.
- **Indexing and paths:** `file_index.h` maps canonical paths to `FileNode*` using `HashMap`. `path_resolver.h` handles absolute and relative paths, `.`, `..`, repeated slashes and an optional `Root` prefix.
- **FileSystem API:** create, delete, rename, copy and move for files and directories; directory listing; BFS search by name and extension; recursive listing; block-backed `readFileContent` and `writeFileContent`; symbolic links; recycle bin.
- **Command pattern:** `command.h` declares `execute()` and `undo()`. `CommandHistory` manages undo/redo stacks. Five file commands are implemented and tested; `MainWindow` wires them to toolbar actions and Ctrl+Z / Ctrl+Y shortcuts.
- **Qt interface:**
  - `MainWindow` with a path field, status bar, directory tree (`QTreeView`), file table (`QTableView`), toolbar and right-click context menus on both views.
  - `DirectoryTreeModel` and `FileListModel` show directory, file and symbolic-link icons from `style_icons.h` using `QStyle::standardIcon`.
  - Dedicated dialogs for creating directories/files (`CreateEntryDialog`, any valid file extension), renaming files (`RenameEntryDialog`), confirming deletion (`DeleteConfirmDialog`), and browsing/restoring/emptying the Recycle Bin (`RecycleBinDialog`).
  - Recycle Bin UI includes visible move-selected and open-bin controls, directory move-to-bin actions, original-path listings, restore, and permanent empty-bin confirmation.
  - `TextEditorWidget` opens and saves any file as UTF-8 text, highlights C/C++, Python, Java, JavaScript/TypeScript, C#, JSON, HTML/XML, SQL and Bash using `CodeSyntaxHighlighter`, falls back to Plain Text for other extensions, has a Save button, and prompts Save, Discard or Cancel when closed with unsaved changes.
  - Status bar shows transient operation messages plus real disk usage and current directory entry count.

## Building and Running

Requirements: a C++17 compiler, CMake, Ninja and the Qt6 Widgets development package (`qt6-base-dev` on Ubuntu).

```bash
cmake -S . -B build
cmake --build build
./build/IntelliFS
```

If CMake cannot find Qt6, pass its config directory explicitly:

```bash
cmake -S . -B build -DQt6_DIR=/usr/lib/x86_64-linux-gnu/cmake/Qt6
```

In VS Code, use the CMake Tools extension to configure and build. Do not run `main.cpp` with Code Runner, because Code Runner does not pass Qt include paths or link the project libraries.

The application opens the `IntelliFS` main window. The default file path is `/Root/Documents/notes.txt`, seeded on startup with sample text. Select **Documents** in the left tree to see its files in the right table. Right-click the tree or file table for context menus. Click **Open Editor** or double-click a file to open the text editor as a separate window bound to the same `FileSystem` instance.

## Testing

CMake builds three static libraries (`intellifs_filesystem`, `intellifs_commands`, and `intellifs_ui`), the GUI target and 30 test executables. Run the full suite with:

```bash
ctest --test-dir build --output-on-failure
```

The `disk_content_persistence` test covers block snapshots; `filesystem_persistence` covers complete restart recovery for folders, files, links, recycle-bin state, corrupt-save backups and capacity mismatches. The `error_handling` test covers full-disk allocation, duplicate names, invalid paths, permission denial and persistence, exception types, and copy/index consistency after a rejected operation.

To run one test directly:

```bash
./build/test_file_system
./build/test_symbolic_links
./build/test_create_file_command
```

Each test program has its own `main()` and uses `assert`. A passing test exits with code 0.

### M6.1 verification

- Build: `cmake --build build` succeeded.
- Tests: `ctest --test-dir build` passed 25/25.
- Offscreen launch: `timeout 3s env QT_QPA_PLATFORM=offscreen ./build/IntelliFS` ran until timeout (exit 124).
- Focused offscreen checks passed for: all 17 icon roles and 11 toolbar action icons being non-null, decoration roles on both models, `CreateEntryDialog`, `RenameEntryDialog` and `DeleteConfirmDialog` validation, context menu contents on file rows, link rows, empty table area and directory tree rows, status bar disk/entry/sort labels matching `FileSystem`, sorting with decoration icons, and editor open/save plus syntax highlighting for `.cpp` and `.py`.

### M7.2 verification

- Build: `cmake --build build` succeeded.
- Tests: `ctest --test-dir build --output-on-failure` passed 28/28, including `error_handling`.
- Focused offscreen checks passed for: typed exception throwing (`DiskFullException`, `DuplicateNameException`, `InvalidPathException`, `PermissionDeniedException`), read-only enforcement and persistence round-trip, legacy version-1 metadata load, `input_validation` helpers, `DuplicateNameDialog` suggestion and validation, `ErrorReporter` messages, and no duplicate Recycle Bin controls in the central area.

### M8.1 verification

- Build: `cmake --build /home/rehan/Projects/IntelliFS/build` succeeded.
- Tests: `ctest --test-dir /home/rehan/Projects/IntelliFS/build --output-on-failure` passed **30/30** in `0.71 sec`.
- New tests:
  - `integration_e2e` (`tests/test_integration_e2e.cpp`): end-to-end workflow across `FileSystem`, commands, `CommandHistory`, search, symbolic links, Recycle Bin, read-only typed errors, and `saveState()` / `loadState()` round-trip in isolated `/tmp/opencode` paths.
  - `ui_integration` (`tests/test_ui_integration.cpp`, `QT_QPA_PLATFORM=offscreen`): drives `MainWindow` through directory selection, size sorting with symlink ordering, extension/category filters, search/clear, Properties dialog, context menu, Move to Bin, Recycle Bin dialog, and Open Editor.
- Fixes & review:
  - `MainWindow::applySort()` now clears proxy sorting in directory mode so `FileListModel::sort()` preserves symbolic link ordering (size 0).
  - `MainWindow::failureText()` surfaces `fileSystem_.lastErrorText()` for directory creation and Recycle Bin moves.
  - Code review checklist and non-blocking findings recorded in `docs/CODE_REVIEW.md`.

### M8.2 verification

- Build: `cmake --build /home/rehan/Projects/IntelliFS/build` succeeded.
- Tests: `ctest --test-dir /home/rehan/Projects/IntelliFS/build --output-on-failure` passed **30/30** in `0.62 sec` (down from `0.71 sec`).
- Benchmark (`tests/benchmark_performance.cpp`, `-O2` driver vs. default `libintellifs_filesystem.a`):
  - `BlockManager alloc/read/write/release` (1,000 ops, 4,096 blocks): `6.40 ms` → `1.00 ms` (**6.4× faster**).
  - `HashMap insert` (5,000 keys, with rehash): `9.40 ms` → `8.81 ms` (`Array`/`LinkedList` move semantics).
- Sanitizers (replacing `valgrind`, which is not installed): `g++ -fsanitize=address,undefined` build of `test_integration_e2e` exited `0` (`M8.1 backend E2E checks OK`) with zero leaks or UB reported.
- Complexity table, before/after timings, and UI/backend optimization notes are recorded in `docs/COMPLEXITY_AND_PERFORMANCE.md`.

## Project Structure

```
src/
  core/          custom data structures
  filesystem/    blocks, file nodes, directories, index, path resolver,
                 FileSystem facade, search, symbolic links, recycle bin,
                 internal/ for private Impl header
  commands/      Command interface and concrete file commands
  ui/            MainWindow, models, dialogs, style icons, text editor
  main.cpp       application entry point
tests/           standalone unit and integration test programs
build/           generated CMake output, ignored by Git
```

## Known Limitations

- Virtual disk contents and metadata are saved under the application's Qt AppDataLocation. These files belong to the IntelliFS simulator and do not represent real user files.
- Only file operations have command classes and undo/redo support. Directory operations do not.
- Category and advanced-filter views group files into Code, Text, Data, Web and Other. Symbolic links remain available in the directory view and through link-specific actions; they are not represented as file-category search results.
- Search is BFS over the directory tree, using `FileIndex` only to verify consistency. Name search is substring-based and case-insensitive for ASCII.
- Symbolic links exist in the backend and have link creation/deletion UI actions, but the directory tree does not display links as separate nodes.
- Directory rename, move and copy are blocked when the subtree contains symbolic links. Deleting such a directory is supported and cleans up its link graph edges.
- Icon roles use the closest `QStyle::standardIcon` pixmap available in the active Qt style; a few roles such as Rename and Copy reuse general-purpose icons.
- Syntax highlighting is keyword, string, number and comment based; unrecognised extensions open as Plain Text.
- Read-only flags apply to files and directories, not symbolic links. Existing version-1 save files load without read-only flags.
