#pragma once         // Represents a fixed size section of our virtual disk where file content will be stored.
#include <string>

struct Block
{
    int blockId;
    bool isUsed;
    std::string data;

    Block()
    {
        blockId = -1;
        isUsed = false;
        data = "";
    }
};
