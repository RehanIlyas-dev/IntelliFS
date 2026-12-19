
#include "file_system.h"
#include "../core/linked_list.h"
#include "../core/nary_tree.h"

#include "block_manager.h"
#include "file_index.h"
#include "block.h"
#include "directory.h"
#include "file_node.h"

#include <memory>
#include <string>

class FileSystem::Impl
{
public:
    BlockManager blockManager;
    NaryTree directoryTree;
    FileIndex fileIndex;

    explicit Impl(int diskCapacity)
        : blockManager(diskCapacity)
    {
    }

    // Build the full path of a directory
    std::string getDirectoryPath(const Directory *directory) const
    {
        if (directory == nullptr)
        {
            return "";
        }

        if (directory->parent == nullptr)
        {
            return "/" + directory->name;
        }

        return getDirectoryPath(directory->parent)
               + "/" + directory->name;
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
            std::string directoryPath =
                getDirectoryPath(directory);

            for (int i = 0; i < directory->files->size(); i++)
            {
                FileNode &file = directory->files->get(i);

                std::string filePath =
                    directoryPath + "/" +
                    file.name + file.extension;

                fileIndex.remove(filePath);

                blockManager.releaseBlocks(
                    file.firstBlock,
                    file.blockCount
                );
            }
        }
    }
};

FileSystem::FileSystem(int diskCapacity)
    : impl_(std::make_unique<Impl>(diskCapacity))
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
Directory *FileSystem::createDirectory(
    const std::string &parentPath,
    const std::string &directoryName)
{
    if (directoryName.empty())
    {
        return nullptr;
    }

    if (directoryName.find('/') != std::string::npos)
    {
        return nullptr;
    }

    Directory *parent =
        impl_->directoryTree.findPath(parentPath);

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

    return impl_->directoryTree.createDirectory(
        parent,
        directoryName
    );
}

// Find directory using its path
Directory *FileSystem::findDirectory(const std::string &path)
{
    return impl_->directoryTree.findPath(path);
}

// Delete a file
bool FileSystem::deleteFile(const std::string &filePath)
{
    if (filePath.empty() || filePath.back() == '/')
    {
        return false;
    }

    // Find the last slash
    std::size_t slashPosition = filePath.find_last_of('/');

    if (slashPosition == std::string::npos)
    {
        return false;
    }

    std::string directoryPath =
        filePath.substr(0, slashPosition);

    std::string fileName =
        filePath.substr(slashPosition + 1);

    if (directoryPath.empty())
    {
        directoryPath = "/";
    }

    if (fileName.empty())
    {
        return false;
    }

    Directory *directory =
        impl_->directoryTree.findPath(directoryPath);

    if (directory == nullptr || directory->files == nullptr)
    {
        return false;
    }

    // Find the file inside the directory's linked list
    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension == fileName)
        {
            // Remove the index entry first
            impl_->fileIndex.remove(filePath);

            // Release the file's disk blocks
            impl_->blockManager.releaseBlocks(
                file.firstBlock,
                file.blockCount
            );

            // Remove the file from the linked list
            directory->files->remove(i);

            return true;
        }
    }

    return false;
}

// Delete a directory and all its contents
bool FileSystem::deleteDirectory(
    const std::string &directoryPath)
{
    Directory *directory =
        impl_->directoryTree.findPath(directoryPath);

    // Cannot delete a missing directory or the root
    if (directory == nullptr ||
        directory == impl_->directoryTree.getRoot())
    {
        return false;
    }

    // Clean files and blocks before deleting the tree nodes
    impl_->cleanupDirectory(directory);

    // Now remove the directory from the N-ary tree
    impl_->directoryTree.deleteDirectory(directoryPath);

    return true;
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
bool FileSystem::indexFile(
    const std::string &path,
    FileNode *file)
{
    return impl_->fileIndex.add(path, file);
}

FileNode *FileSystem::findFile(const std::string &path)
{
    return impl_->fileIndex.find(path);
}

const FileNode *FileSystem::findFile(
    const std::string &path) const
{
    return impl_->fileIndex.find(path);
}

bool FileSystem::removeFileIndex(const std::string &path)
{
    return impl_->fileIndex.remove(path);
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
    if (fileName.empty() ||
        fileName.find('/') != std::string::npos ||
        extension.find('/') != std::string::npos)
    {
        return nullptr;
    }

    Directory *directory =
        impl_->directoryTree.findPath(directoryPath);

    if (directory == nullptr)
    {
        return nullptr;
    }

    // Build the complete file path
    std::string filePath = directoryPath;

    while (filePath.length() > 1 && filePath.back() == '/')
    {
        filePath.pop_back();
    }

    if (filePath.empty())
    {
        filePath = "/";
    }

    if (filePath.back() != '/')
    {
        filePath += "/";
    }

    filePath += fileName + extension;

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
    if (!impl_->blockManager.allocateBlocks(
            content,
            newFile.firstBlock,
            newFile.blockCount))
    {
        return nullptr;
    }

    directory->files->append(newFile);

    FileNode *storedFile =
        &directory->files->get(directory->files->size() - 1);

    // Add the stored file to the index
    if (!impl_->fileIndex.add(filePath, storedFile))
    {
        impl_->blockManager.releaseBlocks(
            storedFile->firstBlock,
            storedFile->blockCount
        );

        directory->files->remove(
            directory->files->size() - 1
        );

        return nullptr;
    }

    return storedFile;
}

// List files in a directory
const LinkedList<FileNode> *FileSystem::listFiles(
    const std::string &directoryPath) const
{
    const Directory *directory =
        impl_->directoryTree.findPath(directoryPath);

    if (directory == nullptr)
    {
        return nullptr;
    }

    return directory->files;
}
