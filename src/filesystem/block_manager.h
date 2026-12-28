#pragma once

#include "../core/array.h"
#include "block.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class BlockManager
{
private:
    Array<Block> blocks;
    int totalBlocks;

public:
    static const int BLOCK_SIZE = 64;

    explicit BlockManager(int blockCount)
        : blocks(blockCount > 0 ? blockCount : 1),
          totalBlocks(blockCount)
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

    // Find consecutive free blocks for a file
    bool allocateBlocks(
        const std::string &content,
        Block *&firstBlock,
        int &blockCount)
    {
        firstBlock = nullptr;
        blockCount = 0;

        if (content.empty())
        {
            return true;
        }

        int requiredBlocks =
            (static_cast<int>(content.length()) + BLOCK_SIZE - 1) / BLOCK_SIZE;

        if (requiredBlocks > freeBlockCount())
        {
            return false;
        }

        int start = -1;
        int freeCount = 0;

        for (int i = 0; i < totalBlocks; i++)
        {
            if (!blocks.get(i).isUsed)
            {
                if (freeCount == 0)
                {
                    start = i;
                }

                freeCount++;

                if (freeCount == requiredBlocks)
                {
                    break;
                }
            }
            else
            {
                start = -1;
                freeCount = 0;
            }
        }

        if (freeCount < requiredBlocks)
        {
            return false;
        }

        for (int i = 0; i < requiredBlocks; i++)
        {
            Block &block = blocks.get(start + i);

            block.isUsed = true;

            int contentStart = i * BLOCK_SIZE;
            block.data = content.substr(contentStart, BLOCK_SIZE);
        }

        firstBlock = &blocks.get(start);
        blockCount = requiredBlocks;

        return true;
    }

    // Release all blocks used by a file
    void releaseBlocks(Block *firstBlock, int blockCount)
    {
        if (firstBlock == nullptr || blockCount <= 0)
        {
            return;
        }

        int start = -1;

        // Verify that the pointer belongs to this BlockManager
        for (int i = 0; i < totalBlocks; i++)
        {
            if (&blocks.get(i) == firstBlock)
            {
                start = i;
                break;
            }
        }

        if (start == -1 || blockCount > totalBlocks - start)
        {
            return;
        }

        // Validate the entire range before releasing anything
        for (int i = 0; i < blockCount; i++)
        {
            const Block &block = blocks.get(start + i);

            if (block.blockId != start + i || !block.isUsed)
            {
                return;
            }
        }

        // Release the validated blocks
        for (int i = 0; i < blockCount; i++)
        {
            Block &block = blocks.get(start + i);

            block.isUsed = false;
            block.data.clear();
        }
    }

    // Reconstruct content from the blocks owned by a file
    bool readBlocks(const Block *firstBlock, int blockCount, std::string &content) const
    {
        content.clear();

        if (firstBlock == nullptr)
        {
            return blockCount == 0;
        }

        if (blockCount <= 0)
        {
            return false;
        }

        int start = -1;

        for (int i = 0; i < totalBlocks; i++)
        {
            if (&blocks.get(i) == firstBlock)
            {
                start = i;
                break;
            }
        }

        if (start == -1 || start + blockCount > totalBlocks)
        {
            return false;
        }

        std::string reconstructed;

        for (int i = 0; i < blockCount; i++)
        {
            const Block &block = blocks.get(start + i);

            if (block.blockId != start + i || !block.isUsed)
            {
                return false;
            }

            reconstructed += block.data;
        }

        content = reconstructed;
        return true;
    }

    // Write content in place, extend the run, or relocate before releasing old blocks
    bool writeBlocks(Block *&firstBlock, int &blockCount, const std::string &content)
    {
        int requiredBlocks =
            (static_cast<int>(content.length()) + BLOCK_SIZE - 1) / BLOCK_SIZE;

        if (firstBlock == nullptr)
        {
            if (requiredBlocks == 0)
            {
                blockCount = 0;
                return true;
            }

            return allocateBlocks(content, firstBlock, blockCount);
        }

        int start = -1;

        for (int i = 0; i < totalBlocks; i++)
        {
            if (&blocks.get(i) == firstBlock)
            {
                start = i;
                break;
            }
        }

        if (start == -1 || start + blockCount > totalBlocks)
        {
            return false;
        }

        for (int i = 0; i < blockCount; i++)
        {
            const Block &block = blocks.get(start + i);

            if (block.blockId != start + i || !block.isUsed)
            {
                return false;
            }
        }

        // In-place update or shrink
        if (requiredBlocks <= blockCount)
        {
            for (int i = 0; i < requiredBlocks; i++)
            {
                Block &block = blocks.get(start + i);
                block.isUsed = true;
                block.data = content.substr(i * BLOCK_SIZE, BLOCK_SIZE);
            }

            for (int i = requiredBlocks; i < blockCount; i++)
            {
                Block &block = blocks.get(start + i);
                block.isUsed = false;
                block.data.clear();
            }

            blockCount = requiredBlocks;

            if (requiredBlocks == 0)
            {
                firstBlock = nullptr;
            }

            return true;
        }

        // Growth: try extending the existing contiguous run first
        bool canExtend = start + requiredBlocks <= totalBlocks;

        if (canExtend)
        {
            for (int i = blockCount; i < requiredBlocks; i++)
            {
                const Block &block = blocks.get(start + i);

                if (block.blockId != start + i || block.isUsed)
                {
                    canExtend = false;
                    break;
                }
            }
        }

        if (canExtend)
        {
            for (int i = 0; i < requiredBlocks; i++)
            {
                Block &block = blocks.get(start + i);
                block.isUsed = true;
                block.data = content.substr(i * BLOCK_SIZE, BLOCK_SIZE);
            }

            blockCount = requiredBlocks;
            return true;
        }

        // Growth: relocate into another free contiguous region before releasing old blocks
        Block *replacementFirst = nullptr;
        int replacementCount = 0;

        if (!allocateBlocks(content, replacementFirst, replacementCount))
        {
            return false;
        }

        releaseBlocks(firstBlock, blockCount);

        firstBlock = replacementFirst;
        blockCount = replacementCount;

        return true;
    }

    // Replace all block states after a persistence snapshot has been fully validated.
    // Validation happens before any live block is changed.
    bool restoreSnapshot(std::vector<Block> snapshot)
    {
        if (snapshot.size() != static_cast<std::size_t>(totalBlocks))
        {
            return false;
        }

        for (int i = 0; i < totalBlocks; ++i)
        {
            const Block &candidate = snapshot[static_cast<std::size_t>(i)];

            if (candidate.blockId != i ||
                candidate.data.size() > static_cast<std::size_t>(BLOCK_SIZE) ||
                (!candidate.isUsed && !candidate.data.empty()) ||
                (candidate.isUsed && candidate.data.empty()))
            {
                return false;
            }
        }

        for (int i = 0; i < totalBlocks; ++i)
        {
            Block &live = blocks.get(i);
            Block &candidate = snapshot[static_cast<std::size_t>(i)];

            live.isUsed = candidate.isUsed;
            live.data.swap(candidate.data);
        }

        return true;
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
