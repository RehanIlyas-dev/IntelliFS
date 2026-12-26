#include "rename_file_command.h"

#include "../filesystem/file_system.h"
#include "../filesystem/file_node.h"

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

    std::string makeSiblingPath(const std::string &filePath, const std::string &newName, const std::string &newExtension)
    {
        const std::string::size_type separator = filePath.find_last_of('/');

        if (separator == std::string::npos)
        {
            return newName + newExtension;
        }

        return filePath.substr(0, separator + 1) + newName + newExtension;
    }
}

RenameFileCommand::RenameFileCommand(FileSystem &fileSystem, const std::string &filePath, const std::string &newName, const std::string &newExtension)
    : fileSystem_(fileSystem),
      originalFilePath_(trimTrailingSeparators(filePath)),
      currentFilePath_(originalFilePath_),
      newName_(newName),
      newExtension_(newExtension)
{
}

bool RenameFileCommand::execute()
{
    if (executed_)
    {
        return false;
    }

    FileNode *file = fileSystem_.findFile(currentFilePath_);

    if (file == nullptr)
    {
        return false;
    }

    if (!originalNameCaptured_)
    {
        oldName_ = file->name;
        oldExtension_ = file->extension;

        if (oldName_ == newName_ && oldExtension_ == newExtension_)
        {
            return false;
        }

        newFilePath_ = makeSiblingPath(originalFilePath_, newName_, newExtension_);

        originalNameCaptured_ = true;
    }
    else if (file->name != oldName_ || file->extension != oldExtension_)
    {
        return false;
    }

    if (!fileSystem_.renameFile(currentFilePath_, newName_, newExtension_))
    {
        return false;
    }

    currentFilePath_ = newFilePath_;
    executed_ = true;

    return true;
}

bool RenameFileCommand::undo()
{
    if (!executed_)
    {
        return false;
    }

    FileNode *file = fileSystem_.findFile(currentFilePath_);

    if (file == nullptr || file->name != newName_ || file->extension != newExtension_)
    {
        return false;
    }

    if (!fileSystem_.renameFile(currentFilePath_, oldName_, oldExtension_))
    {
        return false;
    }

    currentFilePath_ = originalFilePath_;
    executed_ = false;

    return true;
}