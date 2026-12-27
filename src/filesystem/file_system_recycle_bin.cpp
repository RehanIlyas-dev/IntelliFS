#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
    const std::string kBinRootName = "/RecycleBin";

    std::string trimTrailingSlashes(std::string path)
    {
        while (path.size() > 1 && path.back() == '/')
        {
            path.pop_back();
        }

        return path;
    }

    std::string joinPath(const std::string &directory, const std::string &entry)
    {
        return directory.empty() || directory == "/" ? "/" + entry : directory + "/" + entry;
    }

    std::string splitParentPath(const std::string &path)
    {
        const std::size_t slash = path.find_last_of('/');

        return slash == std::string::npos || slash == 0 ? "/" : path.substr(0, slash);
    }

    std::string splitEntryName(const std::string &path)
    {
        const std::size_t slash = path.find_last_of('/');

        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    bool stripBinPrefix(const std::string &binPath, std::string &originalPath)
    {
        if (binPath.compare(0, kBinRootName.size(), kBinRootName) != 0)
        {
            return false;
        }

        originalPath = binPath.substr(kBinRootName.size());

        return !originalPath.empty() && originalPath.front() == '/';
    }

    int findFileNodeIndex(const LinkedList<FileNode> *files, const std::string &fullName)
    {
        if (files == nullptr)
        {
            return -1;
        }

        for (int i = 0; i < files->size(); i++)
        {
            const FileNode &file = files->get(i);

            if (file.name + file.extension == fullName)
            {
                return i;
            }
        }

        return -1;
    }

    Directory *ensureBinDirectory(NaryTree &binTree, Directory *binParent, const std::string &path)
    {
        std::string rest = path;

        while (!rest.empty() && rest.front() == '/')
        {
            rest.erase(0, 1);
        }

        if (rest.empty())
        {
            return binParent;
        }

        const std::size_t slash = rest.find('/');
        const std::string component = slash == std::string::npos ? rest : rest.substr(0, slash);
        const std::string remaining = slash == std::string::npos ? "" : rest.substr(slash + 1);

        Directory *child = nullptr;

        for (Directory *candidate = binParent->firstChild;
             candidate != nullptr;
             candidate = candidate->nextSibling)
        {
            if (candidate->name == component)
            {
                child = candidate;
                break;
            }
        }

        if (child == nullptr)
        {
            child = binTree.createDirectory(binParent, component);
        }

        return child == nullptr ? nullptr : ensureBinDirectory(binTree, child, remaining);
    }

    template <typename Function>
    void forEachBinFile(const PathResolver &resolver, Directory *directory, Function function)
    {
        if (directory == nullptr)
        {
            return;
        }

        if (directory->files != nullptr)
        {
            const std::string directoryPath = resolver.canonicalPath(directory);

            // Reverse order makes removal during iteration safe.
            for (int i = directory->files->size() - 1; i >= 0; --i)
            {
                FileNode &file = directory->files->get(i);
                function(directoryPath + "/" + file.name + file.extension, file, directory, i);
            }
        }

        for (Directory *child = directory->firstChild; child != nullptr; child = child->nextSibling)
        {
            forEachBinFile(resolver, child, function);
        }
    }

    int countBinFiles(const Directory *directory)
    {
        if (directory == nullptr)
        {
            return 0;
        }

        int count = directory->files == nullptr ? 0 : directory->files->size();

        for (const Directory *child = directory->firstChild; child != nullptr; child = child->nextSibling)
        {
            count += countBinFiles(child);
        }

        return count;
    }
}

Directory *FileSystem::Impl::resolveBinDirectory(const std::string &path)
{
    Directory *root = recycleBinTree.getRoot();

    return pathResolver.resolveDirectory(root, root, path);
}

bool FileSystem::Impl::resolveBinEntry(
    const std::string &path,
    Directory *&parent,
    std::string &entryName)
{
    parent = nullptr;
    entryName.clear();

    Directory *root = recycleBinTree.getRoot();

    if (!pathResolver.resolveParent(root, root, path, parent, entryName) ||
        parent == nullptr ||
        entryName.empty())
    {
        return false;
    }

    return getDirectoryPath(parent) + "/" + entryName != kBinRootName;
}

bool FileSystem::Impl::binPathOccupied(const std::string &canonicalBinPath)
{
    return binOriginalPaths.contains(canonicalBinPath) ||
           resolveBinDirectory(canonicalBinPath) != nullptr;
}

void FileSystem::Impl::incrementBlockReference(const FileNode &file)
{
    if (file.firstBlock == nullptr)
    {
        return;
    }

    const int key = file.firstBlock->blockId;
    int *count = blockReferenceCounts.find(key);

    if (count != nullptr)
    {
        *count += 1;
    }
    else
    {
        blockReferenceCounts.insert(key, 1);
    }
}

// Returns true when the caller should release the blocks.
bool FileSystem::Impl::decrementBlockReference(const FileNode &file)
{
    if (file.firstBlock == nullptr)
    {
        return true;
    }

    const int key = file.firstBlock->blockId;
    int *count = blockReferenceCounts.find(key);

    if (count == nullptr)
    {
        return true;
    }

    if (*count > 1)
    {
        *count -= 1;
        return false;
    }

    blockReferenceCounts.remove(key);

    return true;
}

bool FileSystem::Impl::moveFileToBinDirectory(
    Directory *sourceDirectory,
    int sourceIndex,
    Directory *targetBinDirectory)
{
    if (sourceDirectory == nullptr ||
        sourceDirectory->files == nullptr ||
        targetBinDirectory == nullptr ||
        sourceIndex < 0 ||
        sourceIndex >= sourceDirectory->files->size())
    {
        return false;
    }

    FileNode &file = sourceDirectory->files->get(sourceIndex);
    const std::string entryName = file.name + file.extension;
    const std::string originalPath = getDirectoryPath(sourceDirectory) + "/" + entryName;
    const std::string targetBinPath = joinPath(getDirectoryPath(targetBinDirectory), entryName);

    if (binPathOccupied(targetBinPath))
    {
        return false;
    }

    std::unique_ptr<LinkedList<FileNode>> newBinFiles;
    LinkedList<FileNode> *binFiles = targetBinDirectory->files;

    if (binFiles == nullptr)
    {
        newBinFiles = std::make_unique<LinkedList<FileNode>>();
        binFiles = newBinFiles.get();
    }

    incrementBlockReference(file);

    if (!fileIndex.remove(originalPath))
    {
        decrementBlockReference(file);
        return false;
    }

    if (!binOriginalPaths.insert(targetBinPath, originalPath))
    {
        fileIndex.add(originalPath, &file);
        decrementBlockReference(file);
        return false;
    }

    if (!sourceDirectory->files->transferTo(*binFiles, sourceIndex))
    {
        binOriginalPaths.remove(targetBinPath);
        fileIndex.add(originalPath, &file);
        decrementBlockReference(file);
        return false;
    }

    if (newBinFiles != nullptr)
    {
        targetBinDirectory->files = newBinFiles.release();
    }

    return true;
}

bool FileSystem::Impl::restoreSingleFileFromBin(const std::string &canonicalBinPath)
{
    Directory *binParent = nullptr;
    std::string entryName;

    if (!resolveBinEntry(canonicalBinPath, binParent, entryName) ||
        binParent == nullptr ||
        binParent->files == nullptr)
    {
        return false;
    }

    const int binIndex = findFileNodeIndex(binParent->files, entryName);
    const std::string *storedOriginalPath = binOriginalPaths.find(canonicalBinPath);

    if (binIndex == -1 ||
        storedOriginalPath == nullptr ||
        splitEntryName(*storedOriginalPath) != entryName)
    {
        return false;
    }

    const std::string originalPath = *storedOriginalPath;
    Directory *originalParent = resolveDirectory(splitParentPath(originalPath));

    if (originalParent == nullptr ||
        findFileNodeIndex(originalParent->files, entryName) != -1 ||
        fileIndex.contains(originalPath) ||
        isSymbolicLinkPath(originalPath))
    {
        return false;
    }

    std::unique_ptr<LinkedList<FileNode>> newOriginalFiles;
    LinkedList<FileNode> *originalFiles = originalParent->files;

    if (originalFiles == nullptr)
    {
        newOriginalFiles = std::make_unique<LinkedList<FileNode>>();
        originalFiles = newOriginalFiles.get();
    }

    if (!binParent->files->transferTo(*originalFiles, binIndex))
    {
        return false;
    }

    FileNode *movedFile = &originalFiles->get(originalFiles->size() - 1);

    if (!fileIndex.add(originalPath, movedFile))
    {
        originalFiles->transferTo(*binParent->files, originalFiles->size() - 1);
        return false;
    }

    if (!binOriginalPaths.remove(canonicalBinPath))
    {
        fileIndex.remove(originalPath);
        originalFiles->transferTo(*binParent->files, originalFiles->size() - 1);
        return false;
    }

    // Ownership moves back to the active tree; blocks are not released.
    decrementBlockReference(*movedFile);

    if (newOriginalFiles != nullptr)
    {
        originalParent->files = newOriginalFiles.release();
    }

    return true;
}

bool FileSystem::moveToRecycleBin(const std::string &path)
{
    const std::string cleanPath = trimTrailingSlashes(path);

    if (cleanPath.empty() || cleanPath == "/" || impl_->isSymbolicLinkPath(cleanPath))
    {
        return false;
    }

    if (Directory *source = impl_->resolveDirectory(cleanPath))
    {
        if (source == impl_->directoryTree.getRoot() || impl_->hasSymbolicLinksInSubtree(source))
        {
            return false;
        }

        std::vector<std::string> movedBinPaths;

        auto rollback = [&]()
        {
            for (const std::string &binPath : movedBinPaths)
            {
                impl_->restoreSingleFileFromBin(binPath);
            }
        };

        auto moveSubtree = [&](auto &&self, Directory *active) -> bool
        {
            while (active->files != nullptr && !active->files->isEmpty())
            {
                const FileNode &first = active->files->get(0);
                const std::string entryName = first.name + first.extension;
                Directory *binDirectory = ensureBinDirectory(
                    impl_->recycleBinTree,
                    impl_->recycleBinTree.getRoot(),
                    impl_->getDirectoryPath(active));

                if (binDirectory == nullptr)
                {
                    rollback();
                    return false;
                }

                const std::string targetBinPath = joinPath(impl_->getDirectoryPath(binDirectory), entryName);

                if (!impl_->moveFileToBinDirectory(active, 0, binDirectory))
                {
                    rollback();
                    return false;
                }

                movedBinPaths.push_back(targetBinPath);
            }

            for (Directory *child = active->firstChild; child != nullptr; child = child->nextSibling)
            {
                if (!self(self, child))
                {
                    return false;
                }
            }

            return true;
        };

        if (!moveSubtree(moveSubtree, source))
        {
            return false;
        }

        if (!impl_->directoryTree.deleteDirectory(impl_->getDirectoryPath(source)))
        {
            rollback();
            return false;
        }

        return true;
    }

    Directory *fileParent = nullptr;
    std::string entryName;

    if (!impl_->resolveFilePath(cleanPath, fileParent, entryName) ||
        fileParent == nullptr ||
        fileParent->files == nullptr)
    {
        return false;
    }

    const int index = findFileNodeIndex(fileParent->files, entryName);
    Directory *binDirectory = ensureBinDirectory(
        impl_->recycleBinTree,
        impl_->recycleBinTree.getRoot(),
        impl_->getDirectoryPath(fileParent));

    return index != -1 &&
           binDirectory != nullptr &&
           impl_->moveFileToBinDirectory(fileParent, index, binDirectory);
}

bool FileSystem::restoreFromRecycleBin(const std::string &binPath)
{
    const std::string cleanPath = trimTrailingSlashes(binPath);

    if (cleanPath.empty() || cleanPath == "/" || cleanPath == kBinRootName)
    {
        return false;
    }

    Directory *binParent = nullptr;
    std::string entryName;

    if (impl_->resolveBinEntry(cleanPath, binParent, entryName) &&
        impl_->binOriginalPaths.contains(cleanPath))
    {
        return impl_->restoreSingleFileFromBin(cleanPath);
    }

    Directory *binDirectory = impl_->resolveBinDirectory(cleanPath);

    if (binDirectory == nullptr || binDirectory == impl_->recycleBinTree.getRoot())
    {
        return false;
    }

    const std::string canonicalBinDirectory = impl_->getDirectoryPath(binDirectory);
    std::string originalDirectory;

    if (!stripBinPrefix(canonicalBinDirectory, originalDirectory) ||
        impl_->resolveDirectory(originalDirectory) != nullptr)
    {
        return false;
    }

    std::vector<std::string> binFiles;
    forEachBinFile(impl_->pathResolver, binDirectory,
                   [&](const std::string &fileBinPath, FileNode &, Directory *, int)
                   {
                       binFiles.push_back(fileBinPath);
                   });

    if (binFiles.empty())
    {
        return false;
    }

    std::vector<std::string> restoredPaths;
    std::vector<std::string> createdDirectories;

    auto rollback = [&]()
    {
        for (const std::string &originalPath : restoredPaths)
        {
            Directory *activeParent = nullptr;
            std::string name;

            if (impl_->resolveFilePath(originalPath, activeParent, name))
            {
                const int index = findFileNodeIndex(activeParent->files, name);
                Directory *targetBinDir = ensureBinDirectory(
                    impl_->recycleBinTree,
                    impl_->recycleBinTree.getRoot(),
                    splitParentPath(originalPath));

                if (index != -1 && targetBinDir != nullptr)
                {
                    impl_->moveFileToBinDirectory(activeParent, index, targetBinDir);
                }
            }
        }

        for (auto it = createdDirectories.rbegin(); it != createdDirectories.rend(); ++it)
        {
            impl_->directoryTree.deleteDirectory(*it);
        }
    };

    for (const std::string &fileBinPath : binFiles)
    {
        const std::string *originalPath = impl_->binOriginalPaths.find(fileBinPath);

        if (originalPath == nullptr ||
            impl_->fileIndex.contains(*originalPath) ||
            impl_->isSymbolicLinkPath(*originalPath))
        {
            rollback();
            return false;
        }
    }

    std::vector<std::string> parents;

    for (const std::string &fileBinPath : binFiles)
    {
        std::string current = splitParentPath(*impl_->binOriginalPaths.find(fileBinPath));

        while (current.size() > 1 && current != "/")
        {
            parents.push_back(current);

            if (current == originalDirectory)
            {
                break;
            }

            current = splitParentPath(current);
        }
    }

    std::sort(parents.begin(), parents.end());
    parents.erase(std::unique(parents.begin(), parents.end()), parents.end());
    std::sort(parents.begin(), parents.end(),
              [](const std::string &a, const std::string &b)
              {
                  return a.size() < b.size();
              });

    for (const std::string &directoryPath : parents)
    {
        Directory *parent = impl_->resolveDirectory(splitParentPath(directoryPath));

        if (parent != nullptr &&
            impl_->resolveDirectory(directoryPath) == nullptr &&
            impl_->directoryTree.createDirectory(parent, splitEntryName(directoryPath)) != nullptr)
        {
            createdDirectories.push_back(directoryPath);
        }
    }

    for (const std::string &fileBinPath : binFiles)
    {
        if (!impl_->restoreSingleFileFromBin(fileBinPath))
        {
            rollback();
            return false;
        }

        std::string originalPath;

        if (stripBinPrefix(fileBinPath, originalPath))
        {
            restoredPaths.push_back(originalPath);
        }
    }

    return impl_->recycleBinTree.deleteDirectory(canonicalBinDirectory);
}

bool FileSystem::permanentlyDeleteFromRecycleBin(const std::string &binPath)
{
    const std::string cleanPath = trimTrailingSlashes(binPath);

    if (cleanPath.empty() || cleanPath == "/" || cleanPath == kBinRootName)
    {
        return false;
    }

    Directory *binParent = nullptr;
    std::string entryName;

    if (impl_->resolveBinEntry(cleanPath, binParent, entryName) &&
        impl_->binOriginalPaths.contains(cleanPath))
    {
        if (binParent == nullptr || binParent->files == nullptr)
        {
            return false;
        }

        const int index = findFileNodeIndex(binParent->files, entryName);

        if (index == -1)
        {
            return false;
        }

        FileNode &file = binParent->files->get(index);
        impl_->binOriginalPaths.remove(cleanPath);

        if (impl_->decrementBlockReference(file))
        {
            impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);
        }

        return binParent->files->remove(index);
    }

    Directory *binDirectory = impl_->resolveBinDirectory(cleanPath);

    if (binDirectory == nullptr || binDirectory == impl_->recycleBinTree.getRoot())
    {
        return false;
    }

    forEachBinFile(impl_->pathResolver, binDirectory,
                   [&](const std::string &fileBinPath, FileNode &file, Directory *parent, int index)
                   {
                       impl_->binOriginalPaths.remove(fileBinPath);

                       if (impl_->decrementBlockReference(file))
                       {
                           impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);
                       }

                       parent->files->remove(index);
                   });

    return impl_->recycleBinTree.deleteDirectory(impl_->getDirectoryPath(binDirectory));
}

bool FileSystem::emptyRecycleBin()
{
    Directory *root = impl_->recycleBinTree.getRoot();

    while (root->firstChild != nullptr)
    {
        const std::string childPath = joinPath(kBinRootName, root->firstChild->name);

        if (!permanentlyDeleteFromRecycleBin(childPath))
        {
            return false;
        }
    }

    impl_->binOriginalPaths.clear();
    impl_->blockReferenceCounts.clear();

    return true;
}

const Directory *FileSystem::recycleBinRoot() const
{
    return impl_->recycleBinTree.getRoot();
}

int FileSystem::recycleBinEntryCount() const
{
    return countBinFiles(impl_->recycleBinTree.getRoot());
}
