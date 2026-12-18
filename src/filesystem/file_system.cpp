#include "file_system.h"

#include "block_manager.h"
#include "file_index.h"

#include "../core/nary_tree.h"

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

    explicit Impl(int diskCapacity) : blockManager(diskCapacity)
    {
    }
};

FileSystem::FileSystem(int diskCapacity) : impl_(std::make_unique<Impl>(diskCapacity))
{
}

FileSystem::~FileSystem() = default;

Directory *FileSystem::rootDirectory()
{
    return impl_->directoryTree.getRoot();
}

const Directory *FileSystem::rootDirectory() const
{
    return impl_->directoryTree.getRoot();
}

Block &FileSystem::blockAt(int blockId)
{
    return impl_->blockManager.getBlock(blockId);
}

const Block &FileSystem::blockAt(int blockId) const
{
    return impl_->blockManager.getBlock(blockId);
}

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

bool FileSystem::indexFile(const std::string &path, FileNode *file)
{
    return impl_->fileIndex.add(path, file);
}

FileNode *FileSystem::findFile(const std::string &path)
{
    return impl_->fileIndex.find(path);
}

const FileNode *FileSystem::findFile(const std::string &path) const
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
