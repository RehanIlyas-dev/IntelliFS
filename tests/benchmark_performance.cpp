#include "../src/core/graph.h"
#include "../src/core/hash_map.h"
#include "../src/filesystem/block_manager.h"
#include "../src/filesystem/file_system.h"

#include <chrono>
#include <iostream>
#include <string>

namespace
{
    using Clock = std::chrono::steady_clock;

    double elapsedMs(Clock::time_point start, Clock::time_point end)
    {
        return std::chrono::duration<double, std::milli>(end - start).count();
    }

    void benchmarkHashMapRehash()
    {
        const int count = 5000;
        const auto start = Clock::now();
        HashMap<std::string, int> map;
        for (int i = 0; i < count; ++i)
        {
            map.insert("/Root/dir_" + std::to_string(i % 50) + "/file_" + std::to_string(i) + ".txt", i);
        }
        const auto end = Clock::now();
        std::cout << "HashMap insert (" << count << " keys, with rehash): "
                  << elapsedMs(start, end) << " ms (buckets=" << map.bucketCount() << ")\n";
    }

    void benchmarkGraph()
    {
        const int vertices = 200;
        Graph g(true);
        for (int i = 0; i < vertices; ++i)
        {
            g.addVertex();
        }
        const auto start = Clock::now();
        for (int i = 0; i < vertices; ++i)
        {
            for (int d = 1; d <= 15 && i + d < vertices; ++d)
            {
                g.addEdge(i, i + d);
            }
        }
        const bool cyclic = g.hasCycleDFS();
        const auto end = Clock::now();
        std::cout << "Graph build (200v, ~2880e) + hasCycleDFS (cyclic=" << cyclic << "): "
                  << elapsedMs(start, end) << " ms\n";
    }

    void benchmarkBlockManager()
    {
        const int totalBlocks = 4096;
        const int ops = 1000;
        BlockManager bm(totalBlocks);
        std::string payload(180, 'x'); // 3 blocks
        std::string out;

        const auto start = Clock::now();
        for (int i = 0; i < ops; ++i)
        {
            Block *first = nullptr;
            int count = 0;
            bm.allocateBlocks(payload, first, count);
            bm.readBlocks(first, count, out);
            bm.writeBlocks(first, count, payload);
            bm.releaseBlocks(first, count);
        }
        const auto end = Clock::now();
        std::cout << "BlockManager alloc/read/write/release (" << ops << " ops, "
                  << totalBlocks << " blocks): " << elapsedMs(start, end) << " ms\n";
    }

    void benchmarkFileSystem()
    {
        const int dirs = 10;
        const int filesPerDir = 100;
        FileSystem fs(4096);
        const std::string content = "Benchmark payload for IntelliFS M8.2.";

        const auto createStart = Clock::now();
        for (int d = 0; d < dirs; ++d)
        {
            const std::string dirName = "dir_" + std::to_string(d);
            fs.createDirectory("/Root", dirName);
            const std::string dirPath = "/Root/" + dirName;
            for (int f = 0; f < filesPerDir; ++f)
            {
                fs.createFile(dirPath, "file_" + std::to_string(f),
                              (f % 2 == 0) ? ".txt" : ".cpp", content);
            }
        }
        const auto createEnd = Clock::now();

        const auto searchStart = Clock::now();
        int totalMatches = 0;
        for (int i = 0; i < 20; ++i)
        {
            totalMatches += static_cast<int>(fs.searchByName("file_5").size());
            totalMatches += static_cast<int>(fs.searchByExtension(".cpp").size());
            totalMatches += static_cast<int>(fs.listFilesRecursive("/Root").size());
        }
        const auto searchEnd = Clock::now();

        const auto renameStart = Clock::now();
        for (int f = 0; f < filesPerDir; ++f)
        {
            fs.renameFile("/Root/dir_0/file_" + std::to_string(f) +
                              ((f % 2 == 0) ? ".txt" : ".cpp"),
                          "renamed_" + std::to_string(f),
                          (f % 2 == 0) ? ".txt" : ".cpp");
        }
        const auto renameEnd = Clock::now();

        std::cout << "FileSystem create (" << dirs * filesPerDir << " files): "
                  << elapsedMs(createStart, createEnd) << " ms\n";
        std::cout << "FileSystem search+ext+recursive (20x, matches=" << totalMatches << "): "
                  << elapsedMs(searchStart, searchEnd) << " ms\n";
        std::cout << "FileSystem rename (" << filesPerDir << " files in dir_0): "
                  << elapsedMs(renameStart, renameEnd) << " ms\n";
    }
}

int main()
{
    benchmarkHashMapRehash();
    benchmarkGraph();
    benchmarkBlockManager();
    benchmarkFileSystem();
    return 0;
}
