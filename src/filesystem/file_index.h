#pragma once

#include "../core/hash_map.h"
#include "file_node.h"

#include <stdexcept>
#include <string>

class FileIndex
{
private:
    HashMap<std::string, FileNode *> filesByPath;

public:
    bool add(const std::string &path, FileNode *file)
    {
        if (path.empty())
        {
            throw std::invalid_argument("File path cannot be empty");
        }

        if (file == nullptr)
        {
            throw std::invalid_argument("Cannot index a null FileNode");
        }

        if (filesByPath.contains(path))
        {
            return false;
        }

        return filesByPath.insert(path, file);
    }

    FileNode *find(const std::string &path)
    {
        FileNode **storedFile = filesByPath.find(path); // Double pointer to retrieve the stored FileNode pointer

        if (storedFile == nullptr)
        {
            return nullptr;
        }

        return *storedFile;
    }

    const FileNode *find(const std::string &path) const
    {
        FileNode *const *storedFile = filesByPath.find(path);

        if (storedFile == nullptr)
        {
            return nullptr;
        }

        return *storedFile;
    }

    bool remove(const std::string &path)
    {
        return filesByPath.remove(path);
    }

    bool contains(const std::string &path) const
    {
        return filesByPath.contains(path);
    }

    int size() const
    {
        return filesByPath.size();
    }

    bool isEmpty() const
    {
        return filesByPath.isEmpty();
    }

    void clear()
    {
        filesByPath.clear();
    }
};
