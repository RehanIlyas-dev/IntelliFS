# IntelliFS

A virtual file system built with C++17 and Qt 6 to demonstrate data structures and algorithms.

## Project Information

- Course: Data Structures and Algorithms, 3rd semester
- Instructor: Sir Nazeef
- Team: Rehan Ilyas (2025-CS-65), Azlan Farooq (2025-CS-102)
- Duration: 18 days, 9 milestones
- Language: C++17
- Framework: Qt 6 Widgets
- Build system: CMake and Ninja
- Version control: Git and GitHub

## Project Overview

IntelliFS is a simulator. It stores files, folders and disk blocks in its own data structures. It does not change the host operating system's filesystem.

The finished application is planned to support file and folder operations, block storage, search, a text editor, undo and redo, symbolic links with cycle detection, a recycle bin, and save and load. At present the data structure layer is the working part. The Qt window is still a placeholder.

Progress is measured against the 18-day milestone plan. The notes below are current as of 18 December 2026.

## Current Progress

| Milestone | Scope                                                    | Status                                      |
| --------- | -------------------------------------------------------- | ------------------------------------------- |
| M1.1      | Project setup, Qt6 and CMake, Git workflow               | Complete, merged to main in pull request #1 |
| M1.2      | Array, Linked List, N-ary Tree, test programs            | Complete                                    |
| M2.1      | HashMap with separate chaining, Stack                    | Complete, merged in pull request #2         |
| M2.2      | FileSystem class joining the structures                  | In progress: block manager and file index   |
| M3 to M9  | File operations, UI, persistence, testing, documentation | Not started                                 |

## Implemented Components

- **Setup:** `CMakeLists.txt`, `src/main.cpp` with an empty Qt window, and `.gitignore`. Merged in pull request #1.
- **M1.2:** `array.h`, `linked_list.h` and `nary_tree.h` in `src/core`. Block, file and directory structs in `src/filesystem` are definitions only.
- **M2.1:** `hash_map.h` with separate chaining and rehash, and `stack.h` backed by `Array`. Merged in pull request #2.
- **M2.2 parts:** `block_manager.h` tracks disk blocks with `Array<Block>`. `file_index.h` maps paths to `FileNode*` with `HashMap`. Merged in pull request #3.
- **Tests:** eight standalone programs in `tests/`, one per component. All pass.

## Testing

Each test program has its own `main()` and uses `assert`. Compile and run one like this:

```
g++ -std=c++17 -Wall -Wextra tests/test_stack.cpp -o /tmp/test_stack
/tmp/test_stack
```

Replace the source file name to run the other seven tests. A passing test prints nothing and exits with code 0.

To run all eight tests at once, configure and build the project first, then run:

```
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Project Structure

- `src/core`: custom data structures, array, linked list, hash map, stack and N-ary tree
- `src/filesystem`: block, file and directory structs, block manager and file index
- `src/ui`: Qt interface, empty for now
- `tests`: standalone test programs
- `build`: generated CMake output, ignored by Git
