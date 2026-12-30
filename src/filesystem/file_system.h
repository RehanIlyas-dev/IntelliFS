#pragma once

#include <memory>
#include <string>
#include <vector>

#include "file_search_result.h"
#include "file_system_errors.h"

struct Block;
struct Directory;
struct FileNode;
struct SymbolicLink;

template <typename T>
class LinkedList;

class FileSystem
{
private:
    class Impl;
    std::unique_ptr<Impl> impl_;

public:
    // Lifecycle
    explicit FileSystem(int diskCapacity);
    ~FileSystem();

    FileSystem(const FileSystem &) = delete;
    FileSystem &operator=(const FileSystem &) = delete;

    // Root and directory structure
    Directory *rootDirectory();
    const Directory *rootDirectory() const;
    Directory *createDirectory(const std::string &parentPath, const std::string &directoryName);
    Directory *findDirectory(const std::string &path);
    bool deleteDirectory(const std::string &directoryPath);
    bool renameDirectory(const std::string &directoryPath, const std::string &newName);
    Directory *copyDirectory(const std::string &sourceDirectoryPath, const std::string &destinationParentPath, const std::string &newName);
    bool moveDirectory(const std::string &sourceDirectoryPath, const std::string &destinationParentPath);

    // File operations
    FileNode *createFile(const std::string &directoryPath, const std::string &fileName, const std::string &extension, const std::string &content);
    bool deleteFile(const std::string &filePath);
    bool renameFile(const std::string &filePath, const std::string &newName, const std::string &newExtension);
    FileNode *copyFile(const std::string &sourceFilePath, const std::string &destinationDirectoryPath, const std::string &newName = "");
    bool moveFile(const std::string &sourceFilePath, const std::string &destinationDirectoryPath);
    const LinkedList<FileNode> *listFiles(const std::string &directoryPath) const;

    // Search and traversal
    std::vector<FileSearchResult> searchByName(const std::string &query);
    std::vector<FileSearchResult> searchByExtension(const std::string &extension);
    std::vector<FileSearchResult> listFilesRecursive(const std::string &directoryPath);

    // Disk and block access
    Block &blockAt(int blockId);
    const Block &blockAt(int blockId) const;
    int diskCapacity() const;
    int usedBlockCount() const;
    int freeBlockCount() const;

    // File index
    bool indexFile(const std::string &path, FileNode *file);
    FileNode *findFile(const std::string &path);
    const FileNode *findFile(const std::string &path) const;
    bool removeFileIndex(const std::string &path);
    int indexedFileCount() const;

    // M7.1: Persist virtual disk block contents separately from filesystem metadata.
    // Load only after metadata has rebuilt each FileNode's firstBlock/blockCount fields.
    bool saveDiskContents(const std::string &filePath,
                          std::string *errorMessage = nullptr) const;
    bool loadDiskContents(const std::string &filePath,
                          bool *recoveredFromBackup = nullptr,
                          std::string *errorMessage = nullptr);

    // M7.1 Rehan part: directory/file/link metadata serialization.
    bool saveMetadata(const std::string &filePath,
                      std::string *errorMessage = nullptr) const;
    bool loadMetadata(const std::string &filePath,
                      std::string *errorMessage = nullptr);

    // M7.1 integrated startup/shutdown save and restore.
    bool saveState(const std::string &metadataPath,
                   const std::string &blockContentsPath,
                   std::string *errorMessage = nullptr) const;
    bool loadState(const std::string &metadataPath,
                   const std::string &blockContentsPath,
                   bool *recoveredFromBackup = nullptr,
                   std::string *errorMessage = nullptr);

    // Permission simulation
    bool setReadOnly(const std::string &path, bool readOnly);
    bool isReadOnly(const std::string &path) const;

    // Typed error reporting for the last filesystem operation.
    ErrorKind lastErrorKind() const;
    std::string lastErrorText() const;
    void throwLastError() const;
    int requiredBlocksFor(std::size_t contentBytes) const;

    // File content access
    bool readFileContent(const std::string &filePath, std::string &content) const;
    bool writeFileContent(const std::string &filePath, const std::string &content);

    // Symbolic links
    bool createSymbolicLink(const std::string &linkDirectoryPath, const std::string &linkName, const std::string &targetPath);
    bool deleteSymbolicLink(const std::string &linkPath);
    bool isSymbolicLink(const std::string &linkPath) const;
    bool resolveSymbolicLink(const std::string &linkPath, std::string &resolvedTargetPath) const;
    const LinkedList<SymbolicLink> *listSymbolicLinks(const std::string &directoryPath) const;

    // Recycle bin
    bool moveToRecycleBin(const std::string &path);
    bool restoreFromRecycleBin(const std::string &binPath);
    bool permanentlyDeleteFromRecycleBin(const std::string &binPath);
    bool emptyRecycleBin();
    const Directory *recycleBinRoot() const;
    int recycleBinEntryCount() const;
};
