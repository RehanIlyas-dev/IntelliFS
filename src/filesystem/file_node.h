#pragma once         // Represents a file including its name content and size
#include <string>
#include "block.h"

struct FileNode
{
    std::string name;
    std::string extension;
    std::string content;

    int size;
    int blockCount;

    Block* firstBlock;

    FileNode()
    {
        name = "";
        extension = "";
        content = "";
        size = 0;
        blockCount = 0;
        firstBlock = nullptr;
    }
};
