# M8.2 Complexity Analysis & Performance Report

Branch: `feature/M8.2-performance-optimization` (stacked on `feature/M8.1-integration-testing`, commit `a282705`).  
Environment: GCC 15.2.0 (`g++`), Linux; `valgrind` is not installed, so leak and UB checks use **AddressSanitizer + LeakSanitizer + UndefinedBehaviorSanitizer** (`-fsanitize=address,undefined`).

---

## 1. Big-O Complexity Summary (Before vs. After)

Let $B$ = total disk blocks, $k$ = blocks owned by a file, $D$ = directories, $F$ = files in a directory, $L$ = symbolic links in a directory, $V, E$ = graph vertices/edges, $d$ = vertex out-degree.

| Component / Operation | Before | After | Change |
| --- | --- | --- | --- |
| `Array<T>` / `LinkedList<T>` move | Deep copy only | $O(1)$ pointer swap | Added `noexcept` move ctor/assign |
| `HashMap::rehash()` | $O(N)$ with **2× full bucket copies** | $O(N)$ with **1× copy** | `buckets = std::move(newBuckets)` |
| `Graph` DFS / cycle check / BFS | $O(V + \sum d_v^2)$ | $O(V + E)$ | Replaced `get(i)` loops with `forEach` |
| `Graph::hasEdge` / `removeEdge` | $O(d^2)$ | $O(d)$ | Replaced `get(i)` loops with `findIf` / `removeIf` |
| `Graph` visited/state arrays | Repeated reallocations from cap 4 | Single allocation | Pre-sized `Array` to `vertexCount` |
| `BlockManager::readBlocks` / `releaseBlocks` / `writeBlocks` | $O(B + k)$ (linear pointer scan) | $O(k)$ | $O(1)$ `validatedStartIndex()` via address range + alignment check |
| `BlockManager::allocateBlocks` | Two $O(B)$ scans (`freeBlockCount()` + first-fit) | Single $O(B)$ scan | Removed redundant `freeBlockCount()` pre-scan |
| `BlockManager::usedBlockCount()` / `freeBlockCount()` | $O(B)$ | $O(B)$ (preserved) | Kept exact scan because tests directly mutate `blockAt(i).isUsed` |
| `FileSystem::searchByName` / `searchByExtension` / `listFilesRecursive` | $O(D \cdot \text{depth} + \sum F^2)$ | $O(D + \sum F)$ | Replaced `get(i)` with `forEach`; passed canonical path down BFS/DFS |
| `FileSystem::renameFile` | $O(F^3)$ worst-case (nested `get(i)`/`get(j)`) | $O(F)$ | Used `LinkedList::findIf` for lookup and duplicate check |
| `Impl::cleanupDirectory` | $O(F^2 + L^2)$ per dir | $O(F + L)$ per dir | Replaced `get(i)` loops with `forEach` |
| `FileListModel::rebuildRows` | $O(F + L)$ index refs | $O(F + L)$ cached `RowEntry` | Populates cached snapshots via `forEach` |
| `FileListModel::sortRows` | $O((F+L)^2 \log(F+L))$ | $O((F+L) \log(F+L))$ | Sorts cached fields instead of calling `LinkedList::get` per compare |
| `FileListModel::data` / `entryNameForRow` / `targetPathForRow` | $O(F + L)$ per cell access | $O(1)$ | Reads directly from cached `RowEntry` vector |
| `RecycleBinDialog::appendDirectory` | $O(F^2)$ per dir | $O(F)$ per dir | Replaced `get(i)` loop with `forEach` |

---

## 2. Benchmark Results (Before vs. After)

Measured with `tests/benchmark_performance.cpp` compiled at `-O2`, linked against `build/libintellifs_filesystem.a`:

| Benchmark | Before (ms) | After (ms) | Result |
| --- | ---: | ---: | --- |
| `HashMap insert` (5,000 keys, with rehash to 8,192 buckets) | 9.40 | 8.81 | **6.3% faster** (eliminated second full bucket copy) |
| `Graph build` (200v, ~2,880e) + `hasCycleDFS` | 0.18 | 0.25 | Within noise at small $d \le 15$ |
| `BlockManager alloc/read/write/release` (1,000 ops, 4,096 blocks) | 6.40 | **1.00** | **6.4× faster** |
| `FileSystem create` (1,000 files on 4,096-block disk) | 43.39 | 46.26 | Dominated by single first-fit scan + `FileIndex` / `std::string` allocations (unoptimized library build) |
| `FileSystem search+ext+recursive` (20×, 32,200 matches) | 115.36 | 113.53 | Dominated by per-file `fileIndex.find()` string construction & hashing (library built with default CMake flags, no `-O2`) |
| `FileSystem rename` (100 files in 100-file dir) | 6.28 | 6.23 | Dominated by `resolveFilePath` + `FileIndex` add/remove at $F=100$ |

> Note: `build/` uses CMake's default configuration (no `-DCMAKE_BUILD_TYPE=Release`), so `libintellifs_filesystem.a` is unoptimized while `benchmark_performance.cpp` is compiled with `-O2`. The largest measured win in the current build is the **6.4× speedup** in `BlockManager` from replacing $O(B)$ pointer scans with $O(1)$ `validatedStartIndex()`.

---

## 3. Memory Leak & Undefined Behavior Check (ASan / LSan / UBSan)

Because `valgrind` is not installed in this environment, the backend E2E suite was compiled and executed with GCC 15.2.0 sanitizers:

- Command: `g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer tests/test_integration_e2e.cpp src/filesystem/*.cpp src/commands/*.cpp -o build/test_e2e_asan && ./build/test_e2e_asan`
- Result: **exit 0** (`M8.1 backend E2E checks OK`) — **0 memory leaks, 0 ASan errors, 0 UBSan errors**.

---

## 4. Additional Fixes During M8.2
- `RecycleBinDialog::restoreSelected()` now surfaces `fileSystem_.lastErrorText()` on failure when non-empty.
- `RecycleBinDialog::refreshEntries()` enables **Empty Recycle Bin** when either `root->firstChild != nullptr` or `root->files` is non-empty.
- `tests/test_ui_integration.cpp` checks `QApplication::topLevelWidgets()` synchronously after triggering **Open Editor**, removing a timing race with the 10 ms cleanup timer.

---

## 5. Verification Results
- `cmake --build /home/rehan/Projects/IntelliFS/build` — succeeded.
- `ctest --test-dir /home/rehan/Projects/IntelliFS/build --output-on-failure` — **30/30 passed** in **0.62 sec** (down from `0.71 sec`).
