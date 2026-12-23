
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

    std::cout << "All BlockManager tests passed."
              << std::endl;

    return 0;
}
