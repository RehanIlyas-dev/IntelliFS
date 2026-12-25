#pragma once

#include "../file_system.h"

#include "../../core/nary_tree.h"
#include "../block_manager.h"
#include "../file_index.h"
#include "../path_resolver.h"
#include "../block.h"
#include "../directory.h"
#include "../file_node.h"

#include <string>

class FileSystem::Impl
{
public:
    BlockManager blockManager;
    NaryTree directoryTree;
    FileIndex fileIndex;

    explicit Impl(int diskCapacity) : blockManager(diskCapacity)
    {
    }

    PathResolver pathResolver;

    Directory *resolveDirectory(const std::string &path)
    {
        Directory *root = directoryTree.getRoot();

        return pathResolver.resolveDirectory(root, root, path);
    }

    bool resolveFilePath(const std::string &path, Directory *&parent, std::string &entryName)
    {
        Directory *root = directoryTree.getRoot();

        return pathResolver.resolveParent(root, root, path, parent, entryName);
    }

    std::string getDirectoryPath(Directory *directory)
    {
        return pathResolver.canonicalPath(directory);
    }

    std::string normalizeFilePath(const std::string &path)
    {
        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(path, parent, entryName))
        {
            return path;
        }

        return getDirectoryPath(parent) + "/" + entryName;
    }

    // Clean files in a directory and all its subdirectories
    void cleanupDirectory(Directory *directory)
    {
        if (directory == nullptr)
        {
            return;
        }

        // Clean child directories first
        Directory *child = directory->firstChild;

        while (child != nullptr)
        {
            cleanupDirectory(child);
            child = child->nextSibling;
        }

        // Clean files stored in this directory
        if (directory->files != nullptr)
        {
            std::string directoryPath = getDirectoryPath(directory);

            for (int i = 0; i < directory->files->size(); i++)
            {
                FileNode &file = directory->files->get(i);

                std::string filePath = directoryPath + "/" + file.name + file.extension;

                fileIndex.remove(filePath);

                blockManager.releaseBlocks(file.firstBlock, file.blockCount);
            }
        }
    }
};
