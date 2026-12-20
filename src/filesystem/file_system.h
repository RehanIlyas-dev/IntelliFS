#pragma once

#include <memory>
#include <string>

struct Block;
struct Directory;
struct FileNode;

template <typename T>
class LinkedList;

class FileSystem
{
private:
    class Impl;
    std::unique_ptr<Impl> impl_;

public:
    // File management
FileNode *createFile(
    const std::string &directoryPath,
    const std::string &fileName,
    const std::string &extension,
    const std::string &content
);

bool deleteFile(const std::string &filePath);
bool deleteDirectory(const std::string &directoryPath);
const LinkedList<FileNode> *listFiles(
    const std::string &directoryPath
) const;
    explicit FileSystem(int diskCapacity);
    ~FileSystem();

    FileSystem(const FileSystem &) = delete;
    FileSystem &operator=(const FileSystem &) = delete;

    Directory *rootDirectory();
    const Directory *rootDirectory() const;
    // Directory management
Directory *createDirectory(
    const std::string &parentPath,
    const std::string &directoryName
);

Directory *findDirectory(const std::string &path);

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
