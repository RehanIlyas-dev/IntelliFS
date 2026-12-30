#include "file_system.h"
#include "internal/file_system_impl.h"

#include <stdexcept>
#include <vector>

// Directory creation
Directory *FileSystem::createDirectory(const std::string &parentPath, const std::string &directoryName)
{
    impl_->clearError();

    if (directoryName.empty() || directoryName.find('/') != std::string::npos)
    {
        return impl_->failPtr<Directory>(ErrorKind::InvalidPath,
                                         "Directory name must be non-empty and cannot contain slashes.");
    }

    Directory *parent = impl_->resolveDirectory(parentPath);

    if (parent == nullptr)
    {
        return impl_->failPtr<Directory>(ErrorKind::InvalidPath,
                                         "Parent directory not found: " + parentPath);
    }

    if (parent->readOnly)
    {
        return impl_->failPtr<Directory>(ErrorKind::PermissionDenied,
                                         "Parent directory is read-only: " + parentPath);
    }

    const std::string newDirectoryPath = impl_->getDirectoryPath(parent) + "/" + directoryName;

    if (impl_->symbolicLinkTargets.contains(newDirectoryPath))
    {
        return impl_->failPtr<Directory>(ErrorKind::DuplicateName,
                                         "An entry named " + newDirectoryPath + " already exists.");
    }

    if (parent->symbolicLinks != nullptr)
    {
        for (int i = 0; i < parent->symbolicLinks->size(); i++)
        {
            if (parent->symbolicLinks->get(i).name == directoryName)
            {
                return impl_->failPtr<Directory>(ErrorKind::DuplicateName,
                                                 "An entry named " + newDirectoryPath + " already exists.");
            }
        }
    }

    // Prevent duplicate directory names
    Directory *current = parent->firstChild;

    while (current != nullptr)
    {
        if (current->name == directoryName)
        {
            return impl_->failPtr<Directory>(ErrorKind::DuplicateName,
                                             "A directory named " + newDirectoryPath + " already exists.");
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

bool FileSystem::renameDirectory(const std::string &directoryPath, const std::string &newName)
{
    // Validate the new directory name
    if (newName.empty() || newName == "." || newName == ".." || newName.find('/') != std::string::npos)
    {
        return false;
    }

    if (impl_->isSymbolicLinkPath(directoryPath))
    {
        return false;
    }

    Directory *directory = impl_->resolveDirectory(directoryPath);
    Directory *root = impl_->directoryTree.getRoot();

    // The root directory cannot be renamed
    if (directory == nullptr || directory == root)
    {
        return false;
    }

    if (directory->readOnly || (directory->parent != nullptr && directory->parent->readOnly))
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "Directory is read-only: " + directoryPath);
    }

    if (impl_->hasSymbolicLinksInSubtree(directory))
    {
        return false;
    }

    Directory *parent = directory->parent;

    if (parent == nullptr)
    {
        return false;
    }

    // Prevent duplicate sibling directory names
    Directory *sibling = parent->firstChild;

    while (sibling != nullptr)
    {
        if (sibling != directory && sibling->name == newName)
        {
            return false;
        }

        sibling = sibling->nextSibling;
    }

    // Renaming to the existing name is a successful no-op
    if (directory->name == newName)
    {
        return true;
    }

    struct FilePathChange
    {
        std::string oldPath;
        std::string newPath;
        FileNode *file;
    };

    std::vector<FilePathChange> changes;

    const std::string newDirectoryPath = impl_->getDirectoryPath(parent) + "/" + newName;

    if (impl_->symbolicLinkTargets.contains(newDirectoryPath))
    {
        return false;
    }

    std::string replacementName = newName;

    // Collect file paths throughout the directory subtree
    auto collectFiles = [&](auto &&self, Directory *current, const std::string &newPath) -> bool
    {
        if (current->files != nullptr)
        {
            const std::string oldPath = impl_->getDirectoryPath(current);

            for (int i = 0; i < current->files->size(); i++)
            {
                FileNode &file = current->files->get(i);

                const std::string oldFilePath = oldPath + "/" + file.name + file.extension;

                const std::string newFilePath = newPath + "/" + file.name + file.extension;

                // Every old index entry must point to its actual file
                if (impl_->fileIndex.find(oldFilePath) != &file)
                {
                    return false;
                }

                changes.push_back({oldFilePath, newFilePath, &file});
            }
        }

        // Continue through all child directories
        Directory *child = current->firstChild;

        while (child != nullptr)
        {
            const std::string childNewPath = newPath + "/" + child->name;

            if (!self(self, child, childNewPath))
            {
                return false;
            }

            child = child->nextSibling;
        }

        return true;
    };

    // Prepare the complete index update before changing anything
    if (!collectFiles(collectFiles, directory, newDirectoryPath))
    {
        return false;
    }

    // Check every destination key before inserting anything
    for (std::size_t i = 0; i < changes.size(); i++)
    {
        if (impl_->fileIndex.contains(changes[i].newPath))
        {
            return false;
        }

        for (std::size_t j = 0; j < i; j++)
        {
            if (changes[i].newPath == changes[j].newPath)
            {
                return false;
            }
        }
    }

    // Insert all new index entries
    std::size_t insertedCount = 0;

    try
    {
        for (const FilePathChange &change : changes)
        {
            if (!impl_->fileIndex.add(change.newPath, change.file))
            {
                // Remove entries inserted during this attempt
                for (std::size_t i = 0; i < insertedCount; i++)
                {
                    impl_->fileIndex.remove(changes[i].newPath);
                }

                return false;
            }

            insertedCount++;
        }
    }
    catch (...)
    {
        // An insertion may throw after adding its entry
        if (insertedCount < changes.size() && impl_->fileIndex.find(changes[insertedCount].newPath) == changes[insertedCount].file)
        {
            impl_->fileIndex.remove(changes[insertedCount].newPath);
        }

        for (std::size_t i = 0; i < insertedCount; i++)
        {
            impl_->fileIndex.remove(changes[i].newPath);
        }

        throw;
    }

    // Remove old index entries only after all new entries exist
    std::size_t removedCount = 0;

    for (const FilePathChange &change : changes)
    {
        if (!impl_->fileIndex.remove(change.oldPath))
        {
            // Restore old entries if an unexpected removal fails
            bool restored = true;

            for (std::size_t i = 0; i < removedCount; i++)
            {
                try
                {
                    if (!impl_->fileIndex.add(changes[i].oldPath, changes[i].file))
                    {
                        restored = false;
                    }
                }
                catch (...)
                {
                    restored = false;
                }
            }

            // Remove all newly created entries
            for (const FilePathChange &item : changes)
            {
                impl_->fileIndex.remove(item.newPath);
            }

            if (!restored)
            {
                throw std::runtime_error("Directory rename rollback failed");
            }

            return false;
        }

        removedCount++;
    }

    // Commit the directory name after index updates succeed
    directory->name.swap(replacementName);

    return true;
}

Directory *FileSystem::copyDirectory(const std::string &sourceDirectoryPath, const std::string &destinationParentPath, const std::string &newName)
{
    // Validate the new directory name
    if (newName.empty() || newName == "." || newName == ".." || newName.find('/') != std::string::npos)
    {
        return nullptr;
    }

    if (impl_->isSymbolicLinkPath(sourceDirectoryPath))
    {
        return nullptr;
    }

    // Resolve source and destination
    Directory *source = impl_->resolveDirectory(sourceDirectoryPath);
    Directory *destinationParent = impl_->resolveDirectory(destinationParentPath);

    if (source == nullptr || destinationParent == nullptr)
    {
        return nullptr;
    }

    if (source->readOnly || destinationParent->readOnly)
    {
        return impl_->failPtr<Directory>(ErrorKind::PermissionDenied,
                                         "Source or destination directory is read-only.");
    }

    if (impl_->hasSymbolicLinksInSubtree(source))
    {
        return nullptr;
    }

    const std::string destinationPath = impl_->getDirectoryPath(destinationParent) + "/" + newName;

    if (impl_->symbolicLinkTargets.contains(destinationPath))
    {
        return nullptr;
    }

    // Prevent copying a directory into its own subtree
    Directory *ancestor = destinationParent;

    while (ancestor != nullptr)
    {
        if (ancestor == source)
        {
            return nullptr;
        }

        ancestor = ancestor->parent;
    }

    // Create the top-level destination directory
    Directory *copiedRoot = createDirectory(destinationParentPath, newName);

    if (copiedRoot == nullptr)
    {
        return nullptr;
    }

    const std::string copiedRootPath = impl_->getDirectoryPath(copiedRoot);

    // Recursively copy files and child directories
    auto copyContents = [&](auto &&self, Directory *sourceDirectory, Directory *targetDirectory) -> bool
    {
        const std::string sourcePath = impl_->getDirectoryPath(sourceDirectory);

        const std::string targetPath = impl_->getDirectoryPath(targetDirectory);

        // Copy all files in the current directory
        if (sourceDirectory->files != nullptr)
        {
            for (int i = 0; i < sourceDirectory->files->size(); i++)
            {
                const FileNode &file = sourceDirectory->files->get(i);

                const std::string sourceFilePath = sourcePath + "/" + file.name + file.extension;

                if (copyFile(sourceFilePath, targetPath, file.name) == nullptr)
                {
                    return false;
                }
            }
        }

        // Recursively copy child directories
        Directory *child = sourceDirectory->firstChild;

        while (child != nullptr)
        {
            Directory *copiedChild = createDirectory(targetPath, child->name);

            if (copiedChild == nullptr)
            {
                return false;
            }

            if (!self(self, child, copiedChild))
            {
                return false;
            }

            child = child->nextSibling;
        }

        return true;
    };

    try
    {
        if (!copyContents(copyContents, source, copiedRoot))
        {
            deleteDirectory(copiedRootPath);
            return nullptr;
        }
    }
    catch (...)
    {
        if (!deleteDirectory(copiedRootPath))
        {
            throw std::runtime_error("Directory copy failed and rollback was unsuccessful");
        }

        throw;
    }

    return copiedRoot;
}

// Delete a directory and all its contents
bool FileSystem::deleteDirectory(const std::string &directoryPath)
{
    if (impl_->isSymbolicLinkPath(directoryPath))
    {
        return false;
    }

    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr || directory == impl_->directoryTree.getRoot())
    {
        return false;
    }

    if (directory->readOnly || (directory->parent != nullptr && directory->parent->readOnly))
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "Directory is read-only: " + directoryPath);
    }

    const std::string canonicalPath = impl_->getDirectoryPath(directory);

    impl_->cleanupDirectory(directory);

    return impl_->directoryTree.deleteDirectory(canonicalPath);
}

bool FileSystem::moveDirectory(const std::string &sourceDirectoryPath, const std::string &destinationParentPath)
{
    if (impl_->isSymbolicLinkPath(sourceDirectoryPath))
    {
        return false;
    }

    // Resolve source and destination
    Directory *source = impl_->resolveDirectory(sourceDirectoryPath);

    Directory *destinationParent = impl_->resolveDirectory(destinationParentPath);

    Directory *root = impl_->directoryTree.getRoot();

    if (source == nullptr || destinationParent == nullptr || source == root || source->parent == nullptr)
    {
        return false;
    }

    if (source->readOnly || source->parent->readOnly || destinationParent->readOnly)
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "Source or destination directory is read-only.");
    }

    if (impl_->hasSymbolicLinksInSubtree(source))
    {
        return false;
    }

    Directory *oldParent = source->parent;

    // Moving to the existing parent is a no-op
    if (oldParent == destinationParent)
    {
        return true;
    }

    // Reject moving a directory into its own subtree
    for (Directory *ancestor = destinationParent; ancestor != nullptr; ancestor = ancestor->parent)
    {
        if (ancestor == source)
        {
            return false;
        }
    }

    // Reject duplicate directory names at the destination
    for (Directory *sibling = destinationParent->firstChild; sibling != nullptr; sibling = sibling->nextSibling)
    {
        if (sibling->name == source->name)
        {
            return false;
        }
    }

    struct FilePathChange
    {
        std::string oldPath;
        std::string newPath;
        FileNode *file;
    };

    std::vector<FilePathChange> changes;

    const std::string oldRootPath = impl_->getDirectoryPath(source);

    const std::string newRootPath = impl_->getDirectoryPath(destinationParent) + "/" + source->name;

    if (impl_->symbolicLinkTargets.contains(newRootPath))
    {
        return false;
    }

    // Collect every file and its old/new index paths
    auto collectFiles = [&](auto &&self, Directory *current, const std::string &oldPath, const std::string &newPath) -> bool
    {
        if (current->files != nullptr)
        {
            for (int i = 0; i < current->files->size(); i++)
            {
                FileNode &file = current->files->get(i);

                const std::string fileName = file.name + file.extension;

                const std::string oldFilePath = oldPath + "/" + fileName;

                const std::string newFilePath = newPath + "/" + fileName;

                // Verify that the current index points to this file
                if (impl_->fileIndex.find(oldFilePath) != &file)
                {
                    return false;
                }

                changes.push_back({oldFilePath, newFilePath, &file});
            }
        }

        // Traverse all child directories
        Directory *child = current->firstChild;

        while (child != nullptr)
        {
            const std::string oldChildPath = oldPath + "/" + child->name;

            const std::string newChildPath = newPath + "/" + child->name;

            if (!self(self, child, oldChildPath, newChildPath))
            {
                return false;
            }

            child = child->nextSibling;
        }

        return true;
    };

    // Build the complete change list before modifying anything
    if (!collectFiles(collectFiles, source, oldRootPath, newRootPath))
    {
        return false;
    }

    // Reject any destination file-index collision
    for (const FilePathChange &change : changes)
    {
        if (impl_->fileIndex.contains(change.newPath))
        {
            return false;
        }
    }

    // Remove newly inserted destination entries during rollback
    auto removeNewEntries = [&](std::size_t count) -> bool
    {
        bool success = true;

        for (std::size_t i = 0; i < count; i++)
        {
            const FilePathChange &change = changes[i];

            if (impl_->fileIndex.find(change.newPath) != change.file)
            {
                success = false;
                continue;
            }

            if (!impl_->fileIndex.remove(change.newPath))
            {
                success = false;
            }
        }

        return success;
    };

    // Insert all destination index entries
    std::size_t insertedCount = 0;
    bool insertionFailed = false;

    try
    {
        while (insertedCount < changes.size())
        {
            const FilePathChange &change = changes[insertedCount];

            bool inserted = false;

            try
            {
                inserted = impl_->fileIndex.add(change.newPath, change.file);
            }
            catch (...)
            {
                // The HashMap may have inserted before throwing
                if (impl_->fileIndex.find(change.newPath) == change.file && !impl_->fileIndex.remove(change.newPath))
                {
                    throw std::runtime_error("Directory move could not remove a partial index entry");
                }

                throw;
            }

            if (!inserted)
            {
                insertionFailed = true;
                break;
            }

            insertedCount++;
        }
    }
    catch (...)
    {
        if (!removeNewEntries(insertedCount))
        {
            throw std::runtime_error("Directory move index insertion rollback failed");
        }

        throw;
    }

    if (insertionFailed)
    {
        if (!removeNewEntries(insertedCount))
        {
            throw std::runtime_error("Directory move index rollback failed");
        }

        return false;
    }

    // Reparent the directory in the NaryTree
    if (!impl_->directoryTree.moveDirectory(source, destinationParent))
    {
        if (!removeNewEntries(insertedCount))
        {
            throw std::runtime_error("Directory move tree-update rollback failed");
        }

        return false;
    }

    // Remove all old index entries
    std::size_t removedCount = 0;

    for (const FilePathChange &change : changes)
    {
        if (!impl_->fileIndex.remove(change.oldPath))
        {
            // Restore the original tree location
            const bool treeRestored = impl_->directoryTree.moveDirectory(source, oldParent);

            // Restore every old index entry affected by this attempt
            bool oldEntriesRestored = true;

            for (std::size_t i = 0; i <= removedCount && i < changes.size(); i++)
            {
                const FilePathChange &item = changes[i];

                try
                {
                    if (!impl_->fileIndex.add(item.oldPath, item.file) && impl_->fileIndex.find(item.oldPath) != item.file)
                    {
                        oldEntriesRestored = false;
                    }
                }
                catch (...)
                {
                    if (impl_->fileIndex.find(item.oldPath) != item.file)
                    {
                        oldEntriesRestored = false;
                    }
                }
            }

            const bool newEntriesRemoved =
                removeNewEntries(changes.size());

            if (!treeRestored || !oldEntriesRestored || !newEntriesRemoved)
            {
                throw std::runtime_error("Directory move rollback failed");
            }

            return false;
        }

        removedCount++;
    }

    return true;
}
