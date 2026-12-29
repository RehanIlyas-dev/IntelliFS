#pragma once // Represents a file including its name content and size
#include <ctime>
#include <string>
#include "block.h"

struct FileNode
{
    std::string name;
    std::string extension;
    std::string content;

    int size;
    int blockCount;
    std::time_t createdAt;
    std::time_t modifiedAt;

    Block *firstBlock;
    bool readOnly;

    FileNode()
    {
        name = "";
        extension = "";
        content = "";
        size = 0;
        blockCount = 0;
        createdAt = 0;
        modifiedAt = 0;
        firstBlock = nullptr;
        readOnly = false;
    }
};
