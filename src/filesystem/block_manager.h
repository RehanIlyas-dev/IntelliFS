#pragma once

#include "../core/array.h"
#include "block.h"

#include <stdexcept>

class BlockManager
{
private:
    Array<Block> blocks;
    int totalBlocks;

public:
    explicit BlockManager(int blockCount) : blocks(blockCount > 0 ? blockCount : 1), totalBlocks(blockCount)
    {
        if (blockCount <= 0)
        {
            throw std::invalid_argument("Disk must contain at least one block");
        }

        for (int i = 0; i < totalBlocks; i++)
        {
            Block block;
            block.blockId = i;

            blocks.insert(block);
        }
    }

    Block &getBlock(int blockId)
    {
        if (blockId < 0 || blockId >= totalBlocks)
        {
            throw std::out_of_range("Invalid block ID");
        }

        return blocks.get(blockId);
    }

    const Block &getBlock(int blockId) const
    {
        if (blockId < 0 || blockId >= totalBlocks)
        {
            throw std::out_of_range("Invalid block ID");
        }

        return blocks.get(blockId);
    }

    int capacity() const
    {
        return totalBlocks;
    }

    int usedBlockCount() const
    {
        int used = 0;

        for (int i = 0; i < totalBlocks; i++)
        {
            if (blocks.get(i).isUsed)
            {
                used++;
            }
        }

        return used;
    }

    int freeBlockCount() const
    {
        return totalBlocks - usedBlockCount();
    }
};
