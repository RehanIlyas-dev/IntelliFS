#include "file_system.h"
#include "internal/file_system_impl.h"

#include "block_manager.h"

#include <memory>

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
    std::string canonicalPath = impl_->normalizeFilePath(path);

    // Follow a final symbolic-link entry.
    if (impl_->symbolicLinkTargets.contains(canonicalPath))
    {
        std::string resolvedPath;

        if (!impl_->resolveSymbolicLinkTarget(canonicalPath, resolvedPath))
        {
            return nullptr;
        }

        canonicalPath = resolvedPath;
    }

    return impl_->fileIndex.find(canonicalPath);
}

const FileNode *FileSystem::findFile(const std::string &path) const
{
    std::string canonicalPath = impl_->normalizeFilePath(path);

    if (impl_->symbolicLinkTargets.contains(canonicalPath))
    {
        std::string resolvedPath;

        if (!impl_->resolveSymbolicLinkTarget(
                canonicalPath,
                resolvedPath))
        {
            return nullptr;
        }

        canonicalPath = resolvedPath;
    }

    return impl_->fileIndex.find(canonicalPath);
}
bool FileSystem::removeFileIndex(const std::string &path)
{
    return impl_->fileIndex.remove(impl_->normalizeFilePath(path));
}
int FileSystem::indexedFileCount() const
{
    return impl_->fileIndex.size();
}

int FileSystem::requiredBlocksFor(std::size_t contentBytes) const
{
    return static_cast<int>(
        (contentBytes + static_cast<std::size_t>(BlockManager::BLOCK_SIZE) - 1) /
        static_cast<std::size_t>(BlockManager::BLOCK_SIZE));
}

ErrorKind FileSystem::lastErrorKind() const
{
    return impl_->lastErrorKind;
}

std::string FileSystem::lastErrorText() const
{
    return impl_->lastErrorText;
}

void FileSystem::throwLastError() const
{
    switch (impl_->lastErrorKind)
    {
    case ErrorKind::DiskFull:
        throw DiskFullException(impl_->lastErrorText);
    case ErrorKind::DuplicateName:
        throw DuplicateNameException(impl_->lastErrorText);
    case ErrorKind::InvalidPath:
        throw InvalidPathException(impl_->lastErrorText);
    case ErrorKind::PermissionDenied:
        throw PermissionDeniedException(impl_->lastErrorText);
    case ErrorKind::None:
        return;
    default:
        throw FileSystemException(impl_->lastErrorKind, impl_->lastErrorText);
    }
}
