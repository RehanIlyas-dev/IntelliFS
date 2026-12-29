#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"

#include <ctime>

bool FileSystem::renameFile(const std::string &filePath, const std::string &newName, const std::string &newExtension)
{
    impl_->clearError();

    if (newName.empty() || newName == "." || newName == ".." || newName.find('/') != std::string::npos || newExtension.find('/') != std::string::npos)
    {
        return impl_->fail(ErrorKind::InvalidPath,
                           "New file name and extension must be valid and cannot contain slashes.");
    }

    Directory *directory = nullptr;
    std::string oldFileName;

    if (!impl_->resolveFilePath(filePath, directory, oldFileName))
    {
        return impl_->fail(ErrorKind::InvalidPath, "File not found: " + filePath);
    }

    if (directory == nullptr || directory->files == nullptr)
    {
        return impl_->fail(ErrorKind::InvalidPath, "File not found: " + filePath);
    }

    if (directory->readOnly)
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "Directory is read-only: " + impl_->getDirectoryPath(directory));
    }

    const std::string directoryPath = impl_->getDirectoryPath(directory);

    const std::string oldCanonicalPath = directoryPath + "/" + oldFileName;

    const std::string newCanonicalPath = directoryPath + "/" + newName + newExtension;

    if (impl_->symbolicLinkTargets.contains(newCanonicalPath))
    {
        return impl_->fail(ErrorKind::DuplicateName,
                           "An entry named " + newCanonicalPath + " already exists.");
    }

    std::string renamedName = newName;
    std::string renamedExtension = newExtension;

    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension != oldFileName)
        {
            continue;
        }

        if (impl_->fileIndex.find(oldCanonicalPath) != &file)
        {
            return false;
        }

        if (file.readOnly)
        {
            return impl_->fail(ErrorKind::PermissionDenied,
                               "File is read-only: " + oldCanonicalPath);
        }

        if (oldCanonicalPath == newCanonicalPath)
        {
            return true;
        }

        // Check for an existing file with the new name
        for (int j = 0; j < directory->files->size(); j++)
        {
            FileNode &otherFile = directory->files->get(j);

            if (&otherFile != &file && otherFile.name == newName && otherFile.extension == newExtension)
            {
                return impl_->fail(ErrorKind::DuplicateName,
                                   "A file named " + newCanonicalPath + " already exists.");
            }
        }

        if (impl_->fileIndex.contains(newCanonicalPath))
        {
            return impl_->fail(ErrorKind::DuplicateName,
                               "An entry named " + newCanonicalPath + " already exists.");
        }

        // Add the new index entry before removing the old one
        try
        {
            if (!impl_->fileIndex.add(newCanonicalPath, &file))
            {
                return false;
            }
        }
        catch (...)
        {
            if (impl_->fileIndex.find(newCanonicalPath) == &file)
            {
                impl_->fileIndex.remove(newCanonicalPath);
            }

            throw;
        }

        // Remove the old index entry
        if (!impl_->fileIndex.remove(oldCanonicalPath))
        {
            impl_->fileIndex.remove(newCanonicalPath);
            return false;
        }

        // Update the FileNode after the index is consistent
        file.name.swap(renamedName);
        file.extension.swap(renamedExtension);

        return true;
    }

    return false;
}

FileNode *FileSystem::copyFile(const std::string &sourceFilePath, const std::string &destinationDirectoryPath, const std::string &newName)
{
    impl_->clearError();

    // Resolve the source path into its parent directory and filename
    Directory *sourceDirectory = nullptr;
    std::string sourceEntryName;

    if (!impl_->resolveFilePath(sourceFilePath, sourceDirectory, sourceEntryName))
    {
        return impl_->failPtr<FileNode>(ErrorKind::InvalidPath,
                                        "Source file not found: " + sourceFilePath);
    }

    if (sourceDirectory == nullptr || sourceDirectory->files == nullptr)
    {
        return nullptr;
    }

    // Resolve the destination directory
    Directory *destinationDirectory = impl_->resolveDirectory(destinationDirectoryPath);

    if (destinationDirectory == nullptr)
    {
        return nullptr;
    }

    // Find the actual file in the source directory
    FileNode *sourceFile = nullptr;

    for (int i = 0; i < sourceDirectory->files->size(); i++)
    {
        FileNode &candidate = sourceDirectory->files->get(i);

        if (candidate.name + candidate.extension == sourceEntryName)
        {
            sourceFile = &candidate;
            break;
        }
    }

    if (sourceFile == nullptr)
    {
        return nullptr;
    }

    // Build the canonical source path
    const std::string sourceCanonicalPath = impl_->getDirectoryPath(sourceDirectory) + "/" + sourceEntryName;

    // Verify that the index points to the actual source file
    if (impl_->fileIndex.find(sourceCanonicalPath) != sourceFile)
    {
        return nullptr;
    }

    // Preserve the original name unless a new name was provided
    const std::string copyName = newName.empty() ? sourceFile->name : newName;

    // Validate the copied filename
    if (copyName.empty() || copyName == "." || copyName == ".." || copyName.find('/') != std::string::npos || sourceFile->extension.find('/') != std::string::npos)
    {
        return impl_->failPtr<FileNode>(ErrorKind::InvalidPath,
                                        "Invalid name for the copied file.");
    }

    // Prevent duplicate files in the destination directory
    if (destinationDirectory->files != nullptr)
    {
        for (int i = 0; i < destinationDirectory->files->size(); i++)
        {
            const FileNode &existing = destinationDirectory->files->get(i);

            if (existing.name == copyName && existing.extension == sourceFile->extension)
            {
                return impl_->failPtr<FileNode>(
                    ErrorKind::DuplicateName,
                    "A file named " + copyName + sourceFile->extension +
                        " already exists in the destination directory.");
            }
        }
    }

    // Build and check the destination index key
    const std::string destinationFilePath = impl_->getDirectoryPath(destinationDirectory) + "/" + copyName + sourceFile->extension;

    if (impl_->symbolicLinkTargets.contains(destinationFilePath) ||
        impl_->fileIndex.contains(destinationFilePath))
    {
        return impl_->failPtr<FileNode>(
            ErrorKind::DuplicateName,
            "An entry named " + destinationFilePath + " already exists.");
    }

    // Read the authoritative content from the virtual disk before copying
    std::string sourceContent;

    if (!readFileContent(sourceCanonicalPath, sourceContent))
    {
        return nullptr;
    }

    // Create a completely independent file with newly allocated blocks
    return createFile(destinationDirectoryPath, copyName, sourceFile->extension, sourceContent);
}

// Delete a file
bool FileSystem::deleteFile(const std::string &filePath)
{
    impl_->clearError();

    Directory *directory = nullptr;
    std::string fileName;

    if (!impl_->resolveFilePath(filePath, directory, fileName))
    {
        return impl_->fail(ErrorKind::InvalidPath, "Invalid file path: " + filePath);
    }

    if (directory == nullptr || directory->files == nullptr)
    {
        return impl_->fail(ErrorKind::NotFound, "File not found: " + filePath);
    }

    const std::string canonicalFilePath = impl_->getDirectoryPath(directory) + "/" + fileName;

    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension == fileName)
        {
            if (file.readOnly || directory->readOnly)
            {
                return impl_->fail(ErrorKind::PermissionDenied,
                                   "File is read-only: " + canonicalFilePath);
            }

            impl_->fileIndex.remove(canonicalFilePath);

            impl_->blockManager.releaseBlocks(file.firstBlock, file.blockCount);

            directory->files->remove(i);

            return true;
        }
    }

    return false;
}

bool FileSystem::moveFile(const std::string &sourceFilePath, const std::string &destinationDirectoryPath)
{
    impl_->clearError();

    // Resolve the source file's parent and filename
    Directory *sourceDirectory = nullptr;
    std::string fileName;

    if (!impl_->resolveFilePath(sourceFilePath, sourceDirectory, fileName))
    {
        return false;
    }

    // Resolve the destination directory
    Directory *destinationDirectory = impl_->resolveDirectory(destinationDirectoryPath);

    if (sourceDirectory == nullptr || sourceDirectory->files == nullptr || destinationDirectory == nullptr)
    {
        return false;
    }

    // Find the original FileNode and its list position
    FileNode *sourceFile = nullptr;
    int sourceIndex = -1;

    for (int i = 0; i < sourceDirectory->files->size(); i++)
    {
        FileNode &candidate = sourceDirectory->files->get(i);

        if (candidate.name + candidate.extension == fileName)
        {
            sourceFile = &candidate;
            sourceIndex = i;
            break;
        }
    }

    if (sourceFile == nullptr)
    {
        return impl_->fail(ErrorKind::NotFound, "File not found: " + sourceFilePath);
    }

    if (sourceFile->readOnly || sourceDirectory->readOnly || destinationDirectory->readOnly)
    {
        return impl_->fail(ErrorKind::PermissionDenied,
                           "File or directory is read-only: " + sourceFilePath);
    }

    // Construct and validate the original index key
    const std::string oldCanonicalPath = impl_->getDirectoryPath(sourceDirectory) + "/" + fileName;

    if (impl_->fileIndex.find(oldCanonicalPath) != sourceFile)
    {
        return false;
    }

    // Moving to the same directory is a no-op
    if (sourceDirectory == destinationDirectory)
    {
        return true;
    }

    // Prevent duplicate files in the destination
    if (destinationDirectory->files != nullptr)
    {
        for (int i = 0; i < destinationDirectory->files->size(); i++)
        {
            const FileNode &existing = destinationDirectory->files->get(i);

            if (existing.name + existing.extension == fileName)
            {
                return false;
            }
        }
    }

    const std::string newCanonicalPath = impl_->getDirectoryPath(destinationDirectory) + "/" + fileName;

    if (impl_->symbolicLinkTargets.contains(newCanonicalPath))
    {
        return false;
    }

    if (impl_->fileIndex.contains(newCanonicalPath))
    {
        return false;
    }

    // Prepare a destination list if one does not exist
    std::unique_ptr<LinkedList<FileNode>> newDestinationFiles;

    LinkedList<FileNode> *destinationFiles = destinationDirectory->files;

    if (destinationFiles == nullptr)
    {
        newDestinationFiles = std::make_unique<LinkedList<FileNode>>();

        destinationFiles = newDestinationFiles.get();
    }

    // Add the new index entry while preserving the original entry
    try
    {
        if (!impl_->fileIndex.add(newCanonicalPath, sourceFile))
        {
            return false;
        }
    }
    catch (...)
    {
        // HashMap insertion can throw after inserting an entry
        if (impl_->fileIndex.find(newCanonicalPath) == sourceFile)
        {
            impl_->fileIndex.remove(newCanonicalPath);
        }

        throw;
    }

    // Remove the old index entry
    if (!impl_->fileIndex.remove(oldCanonicalPath))
    {
        if (!impl_->fileIndex.remove(newCanonicalPath))
        {
            throw std::runtime_error("File move could not restore its original index state");
        }

        return false;
    }

    // Transfer the existing linked-list node
    if (!sourceDirectory->files->transferTo(*destinationFiles, sourceIndex))
    {
        bool oldIndexRestored = false;

        try
        {
            oldIndexRestored = impl_->fileIndex.add(oldCanonicalPath, sourceFile) || impl_->fileIndex.find(oldCanonicalPath) == sourceFile;
        }
        catch (...)
        {
            oldIndexRestored = impl_->fileIndex.find(oldCanonicalPath) == sourceFile;
        }

        const bool newIndexRemoved = impl_->fileIndex.remove(newCanonicalPath);

        if (!oldIndexRestored || !newIndexRemoved)
        {
            throw std::runtime_error("File move rollback failed");
        }

        return false;
    }

    // Publish the newly allocated destination list
    if (newDestinationFiles != nullptr)
    {
        destinationDirectory->files = newDestinationFiles.release();
    }

    return true;
}

// Create a file
FileNode *FileSystem::createFile(
    const std::string &directoryPath,
    const std::string &fileName,
    const std::string &extension,
    const std::string &content)
{
    impl_->clearError();

    if (fileName.empty() || fileName.find('/') != std::string::npos || extension.find('/') != std::string::npos)
    {
        return impl_->failPtr<FileNode>(ErrorKind::InvalidPath,
                                        "File name and extension must be non-empty and cannot contain slashes.");
    }

    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr)
    {
        return impl_->failPtr<FileNode>(ErrorKind::InvalidPath,
                                        "Parent directory not found: " + directoryPath);
    }

    if (directory->readOnly)
    {
        return impl_->failPtr<FileNode>(ErrorKind::PermissionDenied,
                                        "Directory is read-only: " + directoryPath);
    }

    // Build the path without the extension, then add it for the index key
    const std::string canonicalFilePath =
        impl_->getDirectoryPath(directory) + "/" + fileName;

    const std::string filePath = canonicalFilePath + extension;

    if (impl_->symbolicLinkTargets.contains(filePath) || impl_->fileIndex.contains(filePath))
    {
        return impl_->failPtr<FileNode>(ErrorKind::DuplicateName,
                                        "An entry named " + filePath + " already exists.");
    }

    const int requiredBlocks = requiredBlocksFor(content.size());
    const int freeBlocks = impl_->blockManager.freeBlockCount();

    if (requiredBlocks > freeBlocks)
    {
        return impl_->failPtr<FileNode>(
            ErrorKind::DiskFull,
            "Not enough free blocks to create " + filePath + ". Need " +
                std::to_string(requiredBlocks) + " block(s), " +
                std::to_string(freeBlocks) + " free.");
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
    newFile.createdAt = std::time(nullptr);
    newFile.modifiedAt = newFile.createdAt;

    // Allocate disk blocks
    if (!impl_->blockManager.allocateBlocks(content, newFile.firstBlock, newFile.blockCount))
    {
        return impl_->failPtr<FileNode>(
            ErrorKind::DiskFull,
            "Could not allocate " + std::to_string(requiredBlocks) +
                " block(s) for " + filePath + ".");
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

bool FileSystem::readFileContent(const std::string &filePath, std::string &content) const
{
    Directory *directory = nullptr;
    std::string entryName;

    if (!impl_->resolveFilePath(filePath, directory, entryName))
    {
        return false;
    }

    if (directory == nullptr)
    {
        return false;
    }

    const std::string canonicalFilePath = impl_->getDirectoryPath(directory) + "/" + entryName;

    std::string actualFilePath = canonicalFilePath;

    if (impl_->symbolicLinkTargets.contains(canonicalFilePath))
    {
        if (!impl_->resolveSymbolicLinkTarget(canonicalFilePath, actualFilePath))
        {
            return false;
        }

        if (!impl_->resolveFilePath(actualFilePath, directory, entryName))
        {
            return false;
        }
    }

    if (directory == nullptr || directory->files == nullptr)
    {
        return false;
    }

    const FileIndex &index = impl_->fileIndex;
    const FileNode *indexedFile = index.find(actualFilePath);

    if (indexedFile == nullptr)
    {
        return false;
    }

    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension != entryName)
        {
            continue;
        }

        if (&file != indexedFile)
        {
            return false;
        }

        std::string diskContent;

        if (!impl_->blockManager.readBlocks(
                file.firstBlock, file.blockCount, diskContent))
        {
            return false;
        }

        content = diskContent;
        file.content = diskContent;
        return true;
    }

    return false;
}

bool FileSystem::writeFileContent(const std::string &filePath, const std::string &content)
{
    impl_->clearError();

    Directory *directory = nullptr;
    std::string entryName;

    if (!impl_->resolveFilePath(filePath, directory, entryName))
    {
        return impl_->fail(ErrorKind::InvalidPath, "Invalid file path: " + filePath);
    }

    if (directory == nullptr)
    {
        return false;
    }

    const std::string canonicalFilePath = impl_->getDirectoryPath(directory) + "/" + entryName;

    std::string actualFilePath = canonicalFilePath;

    if (impl_->symbolicLinkTargets.contains(canonicalFilePath))
    {
        if (!impl_->resolveSymbolicLinkTarget(canonicalFilePath, actualFilePath))
        {
            return false;
        }

        if (!impl_->resolveFilePath(actualFilePath, directory, entryName))
        {
            return false;
        }
    }

    if (directory == nullptr || directory->files == nullptr)
    {
        return false;
    }

    FileNode *indexedFile = impl_->fileIndex.find(actualFilePath);

    if (indexedFile == nullptr)
    {
        return false;
    }

    for (int i = 0; i < directory->files->size(); i++)
    {
        FileNode &file = directory->files->get(i);

        if (file.name + file.extension != entryName)
        {
            continue;
        }

        if (&file != indexedFile)
        {
            return false;
        }

        if (file.readOnly || directory->readOnly)
        {
            return impl_->fail(ErrorKind::PermissionDenied,
                               "File is read-only: " + actualFilePath);
        }

        if (!impl_->blockManager.writeBlocks(
                file.firstBlock, file.blockCount, content))
        {
            const int requiredBlocks = requiredBlocksFor(content.size());
            const int freeBlocks = impl_->blockManager.freeBlockCount();
            const int reusableBlocks = file.blockCount;

            if (requiredBlocks > freeBlocks + reusableBlocks)
            {
                return impl_->fail(
                    ErrorKind::DiskFull,
                    "Not enough free blocks to save " + actualFilePath + ". Need " +
                        std::to_string(requiredBlocks) + " block(s), " +
                        std::to_string(freeBlocks) + " free.");
            }

            return impl_->fail(ErrorKind::Generic,
                               "Could not write disk blocks for " + actualFilePath + ".");
        }

        file.content = content;
        file.size = static_cast<int>(content.length());
        file.modifiedAt = std::time(nullptr);

        return true;
    }

    return false;
}
