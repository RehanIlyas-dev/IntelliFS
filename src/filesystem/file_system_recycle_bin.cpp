#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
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
    void collectBinDirectoryPaths(const PathResolver &resolver, Directory *directory,
                                  std::vector<std::string> &paths)
    {
        if (directory == nullptr) return;
        paths.push_back(resolver.canonicalPath(directory));
        for (Directory *child = directory->firstChild; child != nullptr; child = child->nextSibling)
            collectBinDirectoryPaths(resolver, child, paths);
    }

    void cleanupEmptyBinAncestors(NaryTree &binTree,
                                  const PathResolver &resolver,
                                  const HashMap<std::string, std::string> &directoryMappings,
                                  std::string directoryPath)
    {
        while (!directoryPath.empty() &&
               directoryPath != kBinRootName &&
               directoryPath != "/")
        {
            Directory *directory = resolver.resolveDirectory(
                binTree.getRoot(), binTree.getRoot(), directoryPath);
            if (directory == nullptr ||
                directoryMappings.contains(directoryPath) ||
                directory->firstChild != nullptr ||
                (directory->files != nullptr && !directory->files->isEmpty()))
            {
                return;
            }

            if (!binTree.deleteDirectory(directoryPath))
            {
                return;
            }

            directoryPath = splitParentPath(directoryPath);
        }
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
    impl_->clearError();

    const std::string cleanPath = trimTrailingSlashes(path);
    if (cleanPath.empty() || cleanPath == "/" || impl_->isSymbolicLinkPath(cleanPath))
        return impl_->fail(ErrorKind::InvalidPath, "Invalid path for Recycle Bin: " + path);

    Directory *fileParent = nullptr;
    std::string fileEntry;
    const bool inReadOnlyDirectory =
        impl_->resolveFilePath(cleanPath, fileParent, fileEntry) &&
        fileParent != nullptr && fileParent->readOnly;

    Directory *dirTarget = impl_->resolveDirectory(cleanPath);

    if (isReadOnly(cleanPath) || inReadOnlyDirectory ||
        (dirTarget != nullptr && dirTarget->parent != nullptr && dirTarget->parent->readOnly))
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "Entry is read-only: " + cleanPath);
    }

    if (Directory *source = impl_->resolveDirectory(cleanPath))
    {
        if (source == impl_->directoryTree.getRoot() || impl_->hasSymbolicLinksInSubtree(source))
            return false;

        std::vector<std::string> movedBinPaths, mappedBinDirectories;
        auto rollback = [&]()
        {
            for (auto it = movedBinPaths.rbegin(); it != movedBinPaths.rend(); ++it)
                impl_->restoreSingleFileFromBin(*it);
            for (const std::string &p : mappedBinDirectories)
                impl_->binDirectoryOriginalPaths.remove(p);
        };

        auto moveSubtree = [&](auto &&self, Directory *active) -> bool
        {
            const std::string originalPath = impl_->getDirectoryPath(active);
            Directory *binDir = ensureBinDirectory(impl_->recycleBinTree,
                impl_->recycleBinTree.getRoot(), originalPath);
            if (binDir == nullptr) return false;

            const std::string binDirPath = impl_->getDirectoryPath(binDir);
            if (impl_->binDirectoryOriginalPaths.contains(binDirPath) ||
                !impl_->binDirectoryOriginalPaths.insert(binDirPath, originalPath))
                return false;

            mappedBinDirectories.push_back(binDirPath); // Includes empty folders.

            while (active->files != nullptr && !active->files->isEmpty())
            {
                const FileNode &first = active->files->get(0);
                const std::string binFilePath = joinPath(binDirPath, first.name + first.extension);
                if (!impl_->moveFileToBinDirectory(active, 0, binDir)) return false;
                movedBinPaths.push_back(binFilePath);
            }

            for (Directory *child = active->firstChild; child != nullptr; child = child->nextSibling)
                if (!self(self, child)) return false;
            return true;
        };

        const std::string sourcePath = impl_->getDirectoryPath(source);
        if (!moveSubtree(moveSubtree, source) || !impl_->directoryTree.deleteDirectory(sourcePath))
        {
            rollback();
            return false;
        }
        return true;
    }

    Directory *parent = nullptr;
    std::string entryName;
    if (!impl_->resolveFilePath(cleanPath, parent, entryName) ||
        parent == nullptr || parent->files == nullptr)
        return false;
    const int index = findFileNodeIndex(parent->files, entryName);
    Directory *binDir = ensureBinDirectory(impl_->recycleBinTree,
        impl_->recycleBinTree.getRoot(), impl_->getDirectoryPath(parent));
    return index != -1 && binDir != nullptr &&
           impl_->moveFileToBinDirectory(parent, index, binDir);
}

bool FileSystem::restoreFromRecycleBin(const std::string &binPath)
{
    const std::string cleanPath = trimTrailingSlashes(binPath);
    if (cleanPath.empty() || cleanPath == "/" || cleanPath == kBinRootName) return false;

    Directory *binParent = nullptr;
    std::string entryName;
    if (impl_->resolveBinEntry(cleanPath, binParent, entryName) &&
        impl_->binOriginalPaths.contains(cleanPath))
    {
        if (binParent == nullptr)
            return false;

        const std::string binParentPath = impl_->getDirectoryPath(binParent);
        if (!impl_->restoreSingleFileFromBin(cleanPath))
            return false;

        cleanupEmptyBinAncestors(
            impl_->recycleBinTree, impl_->pathResolver,
            impl_->binDirectoryOriginalPaths, binParentPath);
        return true;
    }

    Directory *binDir = impl_->resolveBinDirectory(cleanPath);
    if (binDir == nullptr || binDir == impl_->recycleBinTree.getRoot()) return false;

    const std::string canonicalBinPath = impl_->getDirectoryPath(binDir);
    const std::string *storedRoot = impl_->binDirectoryOriginalPaths.find(canonicalBinPath);
    if (storedRoot == nullptr) return false;
    const std::string originalRoot = *storedRoot;
    if (impl_->resolveDirectory(originalRoot) != nullptr) return false;

    std::vector<std::string> binFiles;
    forEachBinFile(impl_->pathResolver, binDir,
        [&](const std::string &p, FileNode &, Directory *, int) { binFiles.push_back(p); });

    std::vector<std::string> binDirs;
    collectBinDirectoryPaths(impl_->pathResolver, binDir, binDirs);
    std::vector<std::pair<std::string, std::string>> mappings;
    std::vector<std::string> originalDirs;
    bool rootFound = false;

    for (const std::string &binPath : binDirs)
    {
        const std::string *originalPath = impl_->binDirectoryOriginalPaths.find(binPath);
        if (originalPath == nullptr) continue;
        if (binPath == canonicalBinPath && *originalPath == originalRoot) rootFound = true;
        if (impl_->resolveDirectory(*originalPath) != nullptr) return false;
        mappings.push_back({binPath, *originalPath});
        originalDirs.push_back(*originalPath);
    }
    if (!rootFound) return false;

    for (const std::string &binFilePath : binFiles)
    {
        const std::string *originalPath = impl_->binOriginalPaths.find(binFilePath);
        if (originalPath == nullptr || impl_->fileIndex.contains(*originalPath) ||
            impl_->isSymbolicLinkPath(*originalPath)) return false;
    }

    std::sort(originalDirs.begin(), originalDirs.end(),
        [](const std::string &a, const std::string &b)
        { return a.size() != b.size() ? a.size() < b.size() : a < b; });

    std::vector<std::string> createdDirs, restoredFiles;
    auto rollback = [&]()
    {
        for (auto it = restoredFiles.rbegin(); it != restoredFiles.rend(); ++it)
        {
            Directory *parent = nullptr;
            std::string name;
            if (impl_->resolveFilePath(*it, parent, name))
            {
                const int index = findFileNodeIndex(parent->files, name);
                Directory *target = ensureBinDirectory(impl_->recycleBinTree,
                    impl_->recycleBinTree.getRoot(), splitParentPath(*it));
                if (index != -1 && target != nullptr)
                    impl_->moveFileToBinDirectory(parent, index, target);
            }
        }
        for (auto it = createdDirs.rbegin(); it != createdDirs.rend(); ++it)
            impl_->directoryTree.deleteDirectory(*it);
    };

    for (const std::string &path : originalDirs)
    {
        Directory *parent = impl_->resolveDirectory(splitParentPath(path));
        if (parent == nullptr ||
            impl_->directoryTree.createDirectory(parent, splitEntryName(path)) == nullptr)
        {
            rollback();
            return false;
        }
        createdDirs.push_back(path);
    }

    for (const std::string &binFilePath : binFiles)
    {
        const std::string originalPath = *impl_->binOriginalPaths.find(binFilePath);
        if (!impl_->restoreSingleFileFromBin(binFilePath))
        {
            rollback();
            return false;
        }
        restoredFiles.push_back(originalPath);
    }

    if (!impl_->recycleBinTree.deleteDirectory(canonicalBinPath))
    {
        rollback();
        return false;
    }
    for (const auto &mapping : mappings)
        impl_->binDirectoryOriginalPaths.remove(mapping.first);

    cleanupEmptyBinAncestors(
        impl_->recycleBinTree, impl_->pathResolver,
        impl_->binDirectoryOriginalPaths, splitParentPath(canonicalBinPath));
    return true;
}

bool FileSystem::permanentlyDeleteFromRecycleBin(const std::string &binPath)
{
    const std::string cleanPath = trimTrailingSlashes(binPath);
    if (cleanPath.empty() || cleanPath == "/" || cleanPath == kBinRootName) return false;

    Directory *binParent = nullptr;
    std::string entryName;
    if (impl_->resolveBinEntry(cleanPath, binParent, entryName) &&
        impl_->binOriginalPaths.contains(cleanPath))
    {
        if (binParent == nullptr || binParent->files == nullptr) return false;
        const int index = findFileNodeIndex(binParent->files, entryName);
        if (index == -1) return false;
        FileNode &file = binParent->files->get(index);
        const std::string binParentPath = impl_->getDirectoryPath(binParent);
        impl_->binOriginalPaths.remove(cleanPath);
        if (impl_->decrementBlockReference(file))
            impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);

        if (!binParent->files->remove(index))
            return false;

        cleanupEmptyBinAncestors(
            impl_->recycleBinTree, impl_->pathResolver,
            impl_->binDirectoryOriginalPaths, binParentPath);
        return true;
    }

    Directory *binDir = impl_->resolveBinDirectory(cleanPath);
    if (binDir == nullptr || binDir == impl_->recycleBinTree.getRoot()) return false;

    const std::string canonicalPath = impl_->getDirectoryPath(binDir);
    std::vector<std::string> binDirs;
    collectBinDirectoryPaths(impl_->pathResolver, binDir, binDirs);
    forEachBinFile(impl_->pathResolver, binDir,
        [&](const std::string &filePath, FileNode &file, Directory *parent, int index)
        {
            impl_->binOriginalPaths.remove(filePath);
            if (impl_->decrementBlockReference(file))
                impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);
            parent->files->remove(index);
        });
    if (!impl_->recycleBinTree.deleteDirectory(canonicalPath)) return false;
    for (const std::string &path : binDirs)
        impl_->binDirectoryOriginalPaths.remove(path);

    cleanupEmptyBinAncestors(
        impl_->recycleBinTree, impl_->pathResolver,
        impl_->binDirectoryOriginalPaths, splitParentPath(canonicalPath));
    return true;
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
    impl_->binDirectoryOriginalPaths.clear();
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
