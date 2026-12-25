
#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/block_manager.h"
#include "../src/filesystem/block.h"

int main()
{
    BlockManager manager(10);

    // Initial disk state
    assert(manager.capacity() == 10);
    assert(manager.usedBlockCount() == 0);
    assert(manager.freeBlockCount() == 10);

    // Allocate content that requires multiple blocks
    std::string content(150, 'A');

    Block *firstBlock = nullptr;
    int blockCount = 0;

    bool allocated = manager.allocateBlocks(
        content, firstBlock, blockCount
    );

    assert(allocated);
    assert(firstBlock != nullptr);
    assert(blockCount == 3);

    assert(manager.usedBlockCount() == 3);
    assert(manager.freeBlockCount() == 7);

    // Check the stored content in each block
    assert(firstBlock[0].data == std::string(64, 'A'));
    assert(firstBlock[1].data == std::string(64, 'A'));
    assert(firstBlock[2].data == std::string(22, 'A'));

    // Release allocated blocks
    manager.releaseBlocks(firstBlock, blockCount);

    assert(manager.usedBlockCount() == 0);
    assert(manager.freeBlockCount() == 10);

    assert(!firstBlock[0].isUsed);
    assert(!firstBlock[1].isUsed);
    assert(!firstBlock[2].isUsed);

    assert(firstBlock[0].data.empty());
    assert(firstBlock[1].data.empty());
    assert(firstBlock[2].data.empty());

    // Reuse released blocks
    std::string newContent = "IntelliFS block reuse";

    Block *newFirstBlock = nullptr;
    int newBlockCount = 0;

    assert(manager.allocateBlocks(
        newContent, newFirstBlock, newBlockCount
    ));

    assert(newBlockCount == 1);
    assert(newFirstBlock != nullptr);
    assert(newFirstBlock->data == newContent);

    assert(manager.usedBlockCount() == 1);
    assert(manager.freeBlockCount() == 9);

    manager.releaseBlocks(newFirstBlock, newBlockCount);

    assert(manager.usedBlockCount() == 0);
    assert(manager.freeBlockCount() == 10);

    // Empty content requires no blocks
    Block *emptyFirstBlock = nullptr;
    int emptyBlockCount = -1;

    assert(manager.allocateBlocks(
        "", emptyFirstBlock, emptyBlockCount
    ));

    assert(emptyFirstBlock == nullptr);
    assert(emptyBlockCount == 0);

    assert(manager.usedBlockCount() == 0);

    // One-block in-place overwrite and shrink
    BlockManager singleDisk(1);

    Block *singleBlock = nullptr;
    int singleCount = 0;

    assert(singleDisk.allocateBlocks("hello", singleBlock, singleCount));
    assert(singleCount == 1);
    assert(singleDisk.freeBlockCount() == 0);

    assert(singleDisk.writeBlocks(singleBlock, singleCount, "WORLD"));
    assert(singleCount == 1);
    assert(singleDisk.usedBlockCount() == 1);

    std::string reconstructed;

    assert(singleDisk.readBlocks(singleBlock, singleCount, reconstructed));
    assert(reconstructed == "WORLD");

    assert(singleDisk.writeBlocks(singleBlock, singleCount, ""));
    assert(singleBlock == nullptr);
    assert(singleCount == 0);
    assert(singleDisk.usedBlockCount() == 0);

    // Growth by extending the existing contiguous run
    BlockManager growDisk(3);

    Block *growBlock = nullptr;
    int growCount = 0;

    assert(growDisk.allocateBlocks("abc", growBlock, growCount));
    assert(growCount == 1);

    const std::string longText(130, 'Z');

    assert(growDisk.writeBlocks(growBlock, growCount, longText));
    assert(growCount == 3);
    assert(growDisk.readBlocks(growBlock, growCount, reconstructed));
    assert(reconstructed == longText);

    // Failed growth must preserve the original data
    BlockManager smallDisk(2);

    Block *smallBlock = nullptr;
    int smallCount = 0;

    assert(smallDisk.allocateBlocks("abc", smallBlock, smallCount));
    assert(!smallDisk.writeBlocks(smallBlock, smallCount, longText));
    assert(smallCount == 1);
    assert(smallDisk.usedBlockCount() == 1);
    assert(smallDisk.readBlocks(smallBlock, smallCount, reconstructed));
    assert(reconstructed == "abc");

    // Invalid block pointer must be rejected
    assert(!smallDisk.readBlocks(singleBlock, 1, reconstructed));

    std::cout << "All BlockManager tests passed."
              << std::endl;

    return 0;
}
