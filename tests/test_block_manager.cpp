#include <cassert>
#include <iostream>
#include <stdexcept>

#include "../src/filesystem/block_manager.h"

int main()
{
    BlockManager disk(10);

    // Initial disk state
    assert(disk.capacity() == 10);
    assert(disk.usedBlockCount() == 0);
    assert(disk.freeBlockCount() == 10);

    // Check block IDs and initial state
    for (int i = 0; i < disk.capacity(); i++)
    {
        assert(disk.getBlock(i).blockId == i);
        assert(!disk.getBlock(i).isUsed);
    }

    // Modify a block
    Block &block = disk.getBlock(3);

    block.isUsed = true;
    block.data = "Hello IntelliFS";

    assert(disk.getBlock(3).isUsed);
    assert(disk.getBlock(3).data == "Hello IntelliFS");

    // Check usage statistics
    assert(disk.usedBlockCount() == 1);
    assert(disk.freeBlockCount() == 9);

    // Test const access
    const BlockManager &constDisk = disk;

    assert(constDisk.getBlock(3).data == "Hello IntelliFS");

    // Test invalid block IDs
    bool invalidBlockThrew = false;

    try
    {
        disk.getBlock(10);
    }
    catch (const std::out_of_range &)
    {
        invalidBlockThrew = true;
    }

    assert(invalidBlockThrew);

    // Test invalid disk size
    bool invalidSizeThrew = false;

    try
    {
        BlockManager invalidDisk(0);
    }
    catch (const std::invalid_argument &)
    {
        invalidSizeThrew = true;
    }

    assert(invalidSizeThrew);

    // Test automatic block allocation
    Block *firstBlock = nullptr;
    int allocatedCount = 0;

    std::string content(130, 'A');

    assert(
        disk.allocateBlocks(
            content,
            firstBlock,
            allocatedCount));

    assert(firstBlock != nullptr);
    assert(allocatedCount == 3);
    assert(firstBlock->isUsed);
    assert(firstBlock[1].isUsed);
    assert(firstBlock[2].isUsed);

    assert(firstBlock[0].data.length() == 64);
    assert(firstBlock[1].data.length() == 64);
    assert(firstBlock[2].data.length() == 2);

    assert(disk.usedBlockCount() == 4);

    // Test releasing allocated blocks
    disk.releaseBlocks(firstBlock, allocatedCount);

    assert(!firstBlock[0].isUsed);
    assert(!firstBlock[1].isUsed);
    assert(!firstBlock[2].isUsed);

    assert(firstBlock[0].data.empty());
    assert(disk.usedBlockCount() == 1);

    // Test that a foreign Block pointer cannot release disk blocks
    Block foreignBlock;
    foreignBlock.blockId = 3;

    disk.releaseBlocks(&foreignBlock, 1);

    assert(disk.getBlock(3).isUsed);
    assert(disk.usedBlockCount() == 1);

    std::cout << "All BlockManager tests passed successfully.\n";

    return 0;
}
