#pragma once

#include <string>

struct FileNode;

struct FileSearchResult
{
    std::string fullPath;
    FileNode *file;
};