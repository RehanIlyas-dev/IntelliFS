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

The host filesystem is never touched. Virtual disk contents are lost when the application closes; saving to real disk is planned for milestone M7.1.

The long-term feature set includes file and folder operations, block storage, search, a text editor, undo and redo, symbolic links with cycle detection, a recycle bin, and persistence. The sections below describe what exists today, not the full plan.

## Current Status

Status is current as of 26 December 2026. `main` contains milestones through M3.1. Later work lives on `rehan`, `feature/M4.2-command-pattern` and `feature/M5.1-symbolic-links` until it is merged.

| Milestone  | Deliverable                                                                       | Status                                                                |
| ---------- | --------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| M1.1       | Qt6 and CMake setup, `.gitignore`, Git workflow                                 | Complete, merged                                                      |
| M1.2       | Array, Linked List, N-ary Tree with tests                                         | Complete, merged                                                      |
| M2.1       | All seven data structures with tests                                              | Complete, merged                                                      |
| M2.2       | `FileSystem` facade with PIMPL, block manager, file index, directory file lists | Complete, merged                                                      |
| M3.1       | Path resolution, file and directory CRUD, rename, copy, move, block storage tests | Complete, merged                                                      |
| M3.2       | BFS name and extension search, recursive listing                                  | Implemented on working branch, pending merge                          |
| M4.1       | Qt text editor for `.txt` files, UTF-8 content, block-backed read and write     | Implemented on working branch, pending merge                          |
| M4.2       | Command classes with execute and undo                                             | Partial: five commands and tests exist; undo and redo UI is not wired |
| M5.1       | Symbolic links with DFS cycle detection and link-aware operations                 | Implemented on `feature/M5.1-symbolic-links`, pending merge         |
| M5.2 to M9 | Recycle bin, full UI, persistence, integration, documentation                     | Not started                                                           |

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
    symbolic links with Graph cycle detection
                |
Commands (src/commands)
    Command interface, create / delete / rename / copy / move commands
                |
Qt UI (src/ui)
    MainWindow, TextEditorWidget
```

`FileSystem` hides its implementation behind a `std::unique_ptr<Impl>` (PIMPL). `Impl` owns a `BlockManager`, a `NaryTree`, a `FileIndex` and a `Graph` for symbolic link cycle detection. `BlockManager` is the authority for file content. `FileNode.content` is a synchronized cache refreshed on read and write.

### Implemented Components

- **Core structures:** `array.h`, `linked_list.h`, `hash_map.h` with separate chaining and rehash, `stack.h`, `queue.h`, `graph.h` with adjacency lists, BFS and DFS cycle detection, `nary_tree.h`.
- **Virtual disk:** `block_manager.h` uses 64-byte blocks. Writes reuse existing blocks when content fits, extend the contiguous run when possible, and relocate to another free run before releasing old blocks. Failed growth leaves the original file untouched.
- **Indexing and paths:** `file_index.h` maps canonical paths to `FileNode*` using `HashMap`. `path_resolver.h` handles absolute and relative paths, `.`, `..`, repeated slashes and an optional `Root` prefix.
- **FileSystem API:** create, delete, rename, copy and move for files and directories; directory listing; BFS search by name and extension; recursive listing; block-backed `readFileContent` and `writeFileContent`.
- **Symbolic links:** `symbolic_link.h` and `file_system_symbolic_link.cpp` support file links, directory links and link chains. `Graph` detects cycles before an edge is added. Reading and writing through a link operates on the target's blocks. Directory operations on subtrees containing links are rejected.
- **Command pattern:** `command.h` declares `execute()` and `undo()`. Concrete commands store the state required to reverse their own operation. Five file commands are implemented and tested.
- **Qt interface:** `MainWindow` keeps the main `IntelliFS` window with a path field and an "Open Text Editor" button. `TextEditorWidget` edits `.txt` files in UTF-8, has a Save button, and prompts Save, Discard or Cancel when closed with unsaved changes.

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

The application opens the `IntelliFS` main window. The default file path is `/Root/Documents/notes.txt`, seeded on startup with sample text. Click **Open Text Editor** to open the editor as a separate window bound to the same `FileSystem` instance.

## Testing

CMake builds two static libraries (`intellifs_filesystem` and `intellifs_commands`), the GUI target and 22 test executables. Run the full suite with:

```bash
ctest --test-dir build --output-on-failure
```

To run one test directly:

```bash
./build/test_file_system
./build/test_symbolic_links
./build/test_create_file_command
```

Each test program has its own `main()` and uses `assert`. A passing test exits with code 0.

## Project Structure

```
src/
  core/          custom data structures
  filesystem/    blocks, file nodes, directories, index, path resolver,
                 FileSystem facade, search, symbolic links, internal Impl header
  commands/      Command interface and concrete file commands
  ui/            MainWindow and TextEditorWidget
  main.cpp       application entry point
tests/           standalone unit and integration test programs
build/           generated CMake output, ignored by Git
```

## Known Limitations

- Virtual disk contents are not persisted to the host filesystem.
- Undo and redo are not connected to the UI yet. No `CommandManager`, undo stack, redo stack or keyboard shortcuts exist.
- Only file operations have command classes. Directory operations do not.
- The UI has no file chooser, file browser, context menus or Ctrl+S shortcut.
- Search is BFS over the directory tree, using `FileIndex` only to verify consistency. Name search is substring-based and case-insensitive for ASCII.
- Symbolic links exist in the backend, but the UI has no controls to create or browse them.
- Directory rename, move and copy are blocked when the subtree contains symbolic links. Deleting such a directory is supported and cleans up its link graph edges.
- Recycle bin, sorting and save/load are not implemented.
