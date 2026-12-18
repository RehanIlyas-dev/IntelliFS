#pragma once

#include <memory>
#include <string>

struct Block;
struct Directory;
struct FileNode;

class FileSystem
{
private:
    class Impl;
    std::unique_ptr<Impl> impl_;

public:
    explicit FileSystem(int diskCapacity);
    ~FileSystem();

    FileSystem(const FileSystem &) = delete;
    FileSystem &operator=(const FileSystem &) = delete;

    Directory *rootDirectory();
    const Directory *rootDirectory() const;

    Block &blockAt(int blockId);
    const Block &blockAt(int blockId) const;

    int diskCapacity() const;
    int usedBlockCount() const;
    int freeBlockCount() const;

    bool indexFile(const std::string &path, FileNode *file);
    FileNode *findFile(const std::string &path);
    const FileNode *findFile(const std::string &path) const;
    bool removeFileIndex(const std::string &path);

    int indexedFileCount() const;
};
