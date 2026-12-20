#include "file_system.h"
#include "../core/linked_list.h"
#include "../core/nary_tree.h"

#include "block_manager.h"
#include "file_index.h"
#include "block.h"
#include "directory.h"
#include "file_node.h"
#include "path_resolver.h"

#include <memory>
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

FileSystem::FileSystem(int diskCapacity) : impl_(std::make_unique<Impl>(diskCapacity))
{
}

FileSystem::~FileSystem() = default;

// Root directory
Directory *FileSystem::rootDirectory()
{
    return impl_->directoryTree.getRoot();
}

const Directory *FileSystem::rootDirectory() const
{
    return impl_->directoryTree.getRoot();
}

// Directory creation
Directory *FileSystem::createDirectory(const std::string &parentPath, const std::string &directoryName)
{
    if (directoryName.empty())
    {
        return nullptr;
    }

    if (directoryName.find('/') != std::string::npos)
    {
        return nullptr;
    }

    Directory *parent = impl_->resolveDirectory(parentPath);

    if (parent == nullptr)
    {
        return nullptr;
    }

    // Prevent duplicate directory names
    Directory *current = parent->firstChild;

    while (current != nullptr)
    {
        if (current->name == directoryName)
        {
            return nullptr;
        }

        current = current->nextSibling;
    }

    return impl_->directoryTree.createDirectory(parent, directoryName);
}

// Find directory using its path
Directory *FileSystem::findDirectory(const std::string &path)
{
    return impl_->resolveDirectory(path);
}

// Delete a file
bool FileSystem::deleteFile(const std::string &filePath)
{
    Directory *directory = nullptr;
    std::string fileName;

    if (!impl_->resolveFilePath(filePath, directory, fileName))
    {
        return false;
    }

    if (directory == nullptr || directory->files == nullptr)
    {
        return false;
    }

    const std::string canonicalFilePath = impl_->getDirectoryPath(directory) + "/" + fileName;

    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension == fileName)
        {
            impl_->fileIndex.remove(canonicalFilePath);

            impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);

            directory->files->remove(i);

            return true;
        }
    }

    return false;
}

// Delete a directory and all its contents
bool FileSystem::deleteDirectory(const std::string &directoryPath)
{
    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr || directory == impl_->directoryTree.getRoot())
    {
        return false;
    }

    const std::string canonicalPath = impl_->getDirectoryPath(directory);

    impl_->cleanupDirectory(directory);

    return impl_->directoryTree.deleteDirectory(canonicalPath);
}

// Block access
Block &FileSystem::blockAt(int blockId)
{
    return impl_->blockManager.getBlock(blockId);
}

const Block &FileSystem::blockAt(int blockId) const
{
    return impl_->blockManager.getBlock(blockId);
}

// Disk information
int FileSystem::diskCapacity() const
{
    return impl_->blockManager.capacity();
}

int FileSystem::usedBlockCount() const
{
    return impl_->blockManager.usedBlockCount();
}

int FileSystem::freeBlockCount() const
{
    return impl_->blockManager.freeBlockCount();
}

// File indexing
bool FileSystem::indexFile(const std::string &path, FileNode *file)
{
    return impl_->fileIndex.add(impl_->normalizeFilePath(path), file);
}

FileNode *FileSystem::findFile(const std::string &path)
{
    return impl_->fileIndex.find(impl_->normalizeFilePath(path));
}

const FileNode *FileSystem::findFile(const std::string &path) const
{
    return impl_->fileIndex.find(impl_->normalizeFilePath(path));
}

bool FileSystem::removeFileIndex(const std::string &path)
{
    return impl_->fileIndex.remove(impl_->normalizeFilePath(path));
}
int FileSystem::indexedFileCount() const
{
    return impl_->fileIndex.size();
}

// Create a file
FileNode *FileSystem::createFile(
    const std::string &directoryPath,
    const std::string &fileName,
    const std::string &extension,
    const std::string &content)
{
    if (fileName.empty() || fileName.find('/') != std::string::npos || extension.find('/') != std::string::npos)
    {
        return nullptr;
    }

    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr)
    {
        return nullptr;
    }

    // Build the path without the extension, then add it for the index key
    const std::string canonicalFilePath =
        impl_->getDirectoryPath(directory) + "/" + fileName;

    const std::string filePath = canonicalFilePath + extension;

    if (impl_->fileIndex.contains(filePath))
    {
        return nullptr;
    }

    if (directory->files == nullptr)
    {
        directory->files = new LinkedList<FileNode>();
    }

    FileNode newFile;

    newFile.name = fileName;
    newFile.extension = extension;
    newFile.content = content;
    newFile.size = static_cast<int>(content.length());

    // Allocate disk blocks
    if (!impl_->blockManager.allocateBlocks(content, newFile.firstBlock, newFile.blockCount))
    {
        return nullptr;
    }

    directory->files->append(newFile);

    FileNode *storedFile =
        &directory->files->get(directory->files->size() - 1);

    // Add the stored file to the index
    if (!impl_->fileIndex.add(filePath, storedFile))
    {
        impl_->blockManager.releaseBlocks(storedFile->firstBlock, storedFile->blockCount);

        directory->files->remove(directory->files->size() - 1);

        return nullptr;
    }

    return storedFile;
}

// List files in a directory
const LinkedList<FileNode> *FileSystem::listFiles(
    const std::string &directoryPath) const
{
    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr)
    {
        return nullptr;
    }

    if (directory->files == nullptr)
    {
        static const LinkedList<FileNode> emptyFiles;
        return &emptyFiles;
    }

    return directory->files;
}