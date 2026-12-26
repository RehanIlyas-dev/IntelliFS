#include "move_file_command.h"

#include "../filesystem/file_system.h"
#include "../filesystem/file_node.h"
#include "../filesystem/directory.h"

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

    bool resolveFileLocation(FileSystem &fileSystem, const std::string &filePath, Directory *&parentDirectory, FileNode *&file, std::string &canonicalDirectoryPath, std::string &canonicalFilePath)
    {
        parentDirectory = nullptr;
        file = nullptr;
        canonicalDirectoryPath.clear();
        canonicalFilePath.clear();

        const std::string cleanPath = trimTrailingSeparators(filePath);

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
        file = fileSystem.findFile(cleanPath);

        if (parentDirectory == nullptr || file == nullptr)
        {
            return false;
        }

        if (file->name + file->extension != requestedFileName)
        {
            return false;
        }

        canonicalDirectoryPath = getCanonicalDirectoryPath(parentDirectory);

        canonicalFilePath = makeFilePath(canonicalDirectoryPath, file->name, file->extension);

        return true;
    }

    bool matchesFileSnapshot(FileSystem &fileSystem, const std::string &filePath, const std::string &expectedName, const std::string &expectedExtension, const std::string &expectedContent)
    {
        FileNode *file = fileSystem.findFile(filePath);

        if (file == nullptr)
        {
            return false;
        }

        if (file->name != expectedName ||
            file->extension != expectedExtension)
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
}

MoveFileCommand::MoveFileCommand(FileSystem &fileSystem, const std::string &sourceFilePath, const std::string &destinationDirectoryPath)
    : fileSystem_(fileSystem),
      requestedSourceFilePath_(sourceFilePath),
      requestedDestinationDirectoryPath_(destinationDirectoryPath)
{
}

bool MoveFileCommand::execute()
{
    if (executed_)
    {
        return false;
    }

    // First execution: capture the original file state
    if (!snapshotCaptured_)
    {
        Directory *sourceDirectory = nullptr;
        FileNode *sourceFile = nullptr;

        std::string sourceCanonicalDirectory;
        std::string sourceCanonicalFile;

        if (!resolveFileLocation(fileSystem_, requestedSourceFilePath_, sourceDirectory, sourceFile, sourceCanonicalDirectory, sourceCanonicalFile))
        {
            return false;
        }

        // Resolve the destination directory
        Directory *destinationDirectory = fileSystem_.findDirectory(requestedDestinationDirectoryPath_);

        if (destinationDirectory == nullptr)
        {
            return false;
        }

        const std::string destinationCanonicalDirectory = getCanonicalDirectoryPath(destinationDirectory);

        // Moving to the same directory is a no-op
        if (sourceCanonicalDirectory == destinationCanonicalDirectory)
        {
            return false;
        }

        const std::string destinationCanonicalFile =
            makeFilePath(destinationCanonicalDirectory, sourceFile->name, sourceFile->extension);

        // Reject an existing destination file
        if (fileSystem_.findFile(destinationCanonicalFile) != nullptr)
        {
            return false;
        }

        // Capture authoritative content before modifying the filesystem
        std::string originalContent;

        if (!fileSystem_.readFileContent(sourceCanonicalFile, originalContent))
        {
            return false;
        }

        if (!fileSystem_.moveFile(sourceCanonicalFile, destinationCanonicalDirectory))
        {
            return false;
        }

        // Store the snapshot only after a successful move
        originalDirectoryPath_.swap(sourceCanonicalDirectory);
        destinationDirectoryPath_ = destinationCanonicalDirectory;

        originalFilePath_.swap(sourceCanonicalFile);
        destinationFilePath_ = destinationCanonicalFile;

        fileName_ = sourceFile->name;
        extension_ = sourceFile->extension;
        content_.swap(originalContent);

        snapshotCaptured_ = true;
        executed_ = true;

        return true;
    }

    // Redo: verify the file is still in its original location
    if (!matchesFileSnapshot(fileSystem_, originalFilePath_, fileName_, extension_, content_))
    {
        return false;
    }

    // Destination must still exist
    if (fileSystem_.findDirectory(destinationDirectoryPath_) == nullptr)
    {
        return false;
    }

    // Do not overwrite another file
    if (fileSystem_.findFile(destinationFilePath_) != nullptr)
    {
        return false;
    }

    if (!fileSystem_.moveFile(originalFilePath_, destinationDirectoryPath_))
    {
        return false;
    }

    executed_ = true;

    return true;
}

bool MoveFileCommand::undo()
{
    if (!executed_ || !snapshotCaptured_)
    {
        return false;
    }

    if (!matchesFileSnapshot(fileSystem_, destinationFilePath_, fileName_, extension_, content_))
    {
        return false;
    }

    if (fileSystem_.findFile(originalFilePath_) != nullptr)
    {
        return false;
    }

    if (fileSystem_.findDirectory(originalDirectoryPath_) == nullptr)
    {
        return false;
    }

    if (!fileSystem_.moveFile(destinationFilePath_, originalDirectoryPath_))
    {
        return false;
    }

    executed_ = false;

    return true;
}