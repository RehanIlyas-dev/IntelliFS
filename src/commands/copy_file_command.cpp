#include "copy_file_command.h"

#include "../filesystem/file_system.h"
#include "../filesystem/file_node.h"
#include "../filesystem/directory.h"

#include <stdexcept>

namespace
{
    std::string trimTrailingSeparators(std::string path)
    {
        while (path.size() > 1 && path.back() == '/')
        {
            path.pop_back();
        }

        return path;
    }

    std::string getCanonicalDirectoryPath(const Directory *directory)
    {
        if (directory == nullptr)
        {
            return "";
        }

        if (directory->parent == nullptr)
        {
            return "/" + directory->name;
        }

        return getCanonicalDirectoryPath(directory->parent) + "/" + directory->name;
    }

    std::string makeFilePath(const std::string &directoryPath, const std::string &fileName, const std::string &extension)
    {
        if (directoryPath.empty())
        {
            return "";
        }

        if (directoryPath == "/")
        {
            return "/" + fileName + extension;
        }

        return directoryPath + "/" + fileName + extension;
    }

    bool resolveSourceFile(FileSystem &fileSystem, const std::string &requestedPath, Directory *&parentDirectory, FileNode *&sourceFile, std::string &canonicalDirectoryPath, std::string &canonicalFilePath)
    {
        parentDirectory = nullptr;
        sourceFile = nullptr;

        canonicalDirectoryPath.clear();
        canonicalFilePath.clear();

        const std::string cleanPath = trimTrailingSeparators(requestedPath);

        if (cleanPath.empty() || cleanPath == "/")
        {
            return false;
        }

        const std::string::size_type separator = cleanPath.find_last_of('/');

        std::string parentPath;
        std::string requestedFileName;

        if (separator == std::string::npos)
        {
            parentPath = ".";
            requestedFileName = cleanPath;
        }
        else
        {
            parentPath = separator == 0 ? "/" : cleanPath.substr(0, separator);

            requestedFileName = cleanPath.substr(separator + 1);
        }

        if (requestedFileName.empty())
        {
            return false;
        }

        parentDirectory = fileSystem.findDirectory(parentPath);

        sourceFile = fileSystem.findFile(cleanPath);

        if (parentDirectory == nullptr || sourceFile == nullptr)
        {
            return false;
        }

        if (sourceFile->name + sourceFile->extension != requestedFileName)
        {
            return false;
        }

        canonicalDirectoryPath = getCanonicalDirectoryPath(parentDirectory);

        canonicalFilePath = makeFilePath(canonicalDirectoryPath, sourceFile->name, sourceFile->extension);

        return true;
    }

    bool matchesFileSnapshot(FileSystem &fileSystem, const std::string &filePath, const std::string &expectedName, const std::string &expectedExtension, const std::string &expectedContent)
    {
        FileNode *file = fileSystem.findFile(filePath);

        if (file == nullptr)
        {
            return false;
        }

        if (file->name != expectedName || file->extension != expectedExtension)
        {
            return false;
        }

        std::string actualContent;

        if (!fileSystem.readFileContent(filePath, actualContent))
        {
            return false;
        }

        return actualContent == expectedContent;
    }

    bool removeInvalidCopy(FileSystem &fileSystem, const std::string &filePath)
    {
        if (!fileSystem.deleteFile(filePath))
        {
            throw std::runtime_error("Copy command rollback failed");
        }

        return false;
    }
}

CopyFileCommand::CopyFileCommand(FileSystem &fileSystem, const std::string &sourceFilePath, const std::string &destinationDirectoryPath, const std::string &newName)
    : fileSystem_(fileSystem),
      requestedSourceFilePath_(sourceFilePath),
      requestedDestinationDirectoryPath_(destinationDirectoryPath),
      requestedNewName_(newName)
{
}

bool CopyFileCommand::execute()
{
    if (executed_)
    {
        return false;
    }

    // First execution captures the original file snapshot
    if (!snapshotCaptured_)
    {
        Directory *sourceDirectory = nullptr;
        FileNode *sourceFile = nullptr;

        std::string canonicalSourceDirectory;
        std::string canonicalSourceFile;

        if (!resolveSourceFile(fileSystem_, requestedSourceFilePath_, sourceDirectory, sourceFile, canonicalSourceDirectory, canonicalSourceFile))
        {
            return false;
        }

        // Resolve the destination directory
        Directory *destinationDirectory = fileSystem_.findDirectory(requestedDestinationDirectoryPath_);

        if (destinationDirectory == nullptr)
        {
            return false;
        }

        const std::string canonicalDestinationDirectory = getCanonicalDirectoryPath(destinationDirectory);

        // Determine the destination filename
        const std::string copyName = requestedNewName_.empty() ? sourceFile->name : requestedNewName_;

        const std::string sourceName = sourceFile->name;
        const std::string sourceExtension = sourceFile->extension;

        if (copyName.empty() || copyName == "." || copyName == ".." || copyName.find('/') != std::string::npos || sourceExtension.find('/') != std::string::npos)
        {
            return false;
        }

        // Construct the destination file path
        const std::string canonicalDestinationFile = makeFilePath(canonicalDestinationDirectory, copyName, sourceExtension);

        // Do not overwrite an existing file
        if (fileSystem_.findFile(canonicalDestinationFile) != nullptr)
        {
            return false;
        }

        // Read authoritative content from the virtual disk
        std::string originalContent;

        if (!fileSystem_.readFileContent(canonicalSourceFile, originalContent))
        {
            return false;
        }

        // Call the existing filesystem copy operation
        FileNode *copiedFile = fileSystem_.copyFile(canonicalSourceFile, canonicalDestinationDirectory, copyName);

        if (copiedFile == nullptr)
        {
            return false;
        }

        // Verify the created copy
        if (copiedFile->name != copyName || copiedFile->extension != sourceExtension)
        {
            return removeInvalidCopy(fileSystem_, canonicalDestinationFile);
        }

        std::string copiedContent;

        if (!fileSystem_.readFileContent(canonicalDestinationFile, copiedContent) || copiedContent != originalContent)
        {
            return removeInvalidCopy(fileSystem_, canonicalDestinationFile);
        }

        // Save the information needed for undo and redo
        sourceFilePath_ = canonicalSourceFile;
        destinationDirectoryPath_ = canonicalDestinationDirectory;
        destinationFilePath_ = canonicalDestinationFile;

        sourceFileName_ = sourceName;
        copiedFileName_ = copyName;
        extension_ = sourceExtension;
        content_ = originalContent;

        snapshotCaptured_ = true;
        executed_ = true;

        return true;
    }

    // Redo: ensure the destination directory still exists
    if (fileSystem_.findDirectory(destinationDirectoryPath_) == nullptr)
    {
        return false;
    }

    // Redo must not overwrite an existing file
    if (fileSystem_.findFile(destinationFilePath_) != nullptr)
    {
        return false;
    }

    // Recreate the independent copy using the saved snapshot
    FileNode *recreatedFile = fileSystem_.createFile(destinationDirectoryPath_, copiedFileName_, extension_, content_);

    if (recreatedFile == nullptr)
    {
        return false;
    }

    // Verify the recreated file
    if (recreatedFile->name != copiedFileName_ || recreatedFile->extension != extension_)
    {
        return removeInvalidCopy(fileSystem_, destinationFilePath_);
    }

    std::string recreatedContent;

    if (!fileSystem_.readFileContent(destinationFilePath_, recreatedContent) || recreatedContent != content_)
    {
        return removeInvalidCopy(fileSystem_, destinationFilePath_);
    }

    executed_ = true;

    return true;
}

bool CopyFileCommand::undo()
{
    if (!executed_ || !snapshotCaptured_)
    {
        return false;
    }

    // Verify the copy before deleting it
    if (!matchesFileSnapshot(fileSystem_, destinationFilePath_, copiedFileName_, extension_, content_))
    {
        return false;
    }

    // Delete only the copied file
    if (!fileSystem_.deleteFile(destinationFilePath_))
    {
        return false;
    }

    executed_ = false;

    return true;
}