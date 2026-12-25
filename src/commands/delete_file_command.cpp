#include "delete_file_command.h"

#include "../filesystem/file_system.h"

namespace
{
    std::string buildFilePath(const std::string &directoryPath, const std::string &fileName, const std::string &extension)
    {
        std::string path = directoryPath;

        while (path.size() > 1 && path.back() == '/')
        {
            path.pop_back();
        }

        if (path.empty())
        {
            return "";
        }

        if (path == "/")
        {
            return path + fileName + extension;
        }

        return path + "/" + fileName + extension;
    }
}

DeleteFileCommand::DeleteFileCommand(FileSystem &fileSystem, const std::string &directoryPath, const std::string &fileName, const std::string &extension)
    : fileSystem_(fileSystem),
      directoryPath_(directoryPath),
      fileName_(fileName),
      extension_(extension),
      filePath_(buildFilePath(directoryPath, fileName, extension))
{
}

bool DeleteFileCommand::execute()
{
    if (executed_)
    {
        return false;
    }

    if (directoryPath_.empty() || fileName_.empty() || fileName_ == "." || fileName_ == ".." || fileName_.find('/') != std::string::npos || extension_.find('/') != std::string::npos)
    {
        return false;
    }

    std::string currentContent;

    if (!fileSystem_.readFileContent(filePath_, currentContent))
    {
        return false;
    }

    if (contentCaptured_ && currentContent != content_)
    {
        return false;
    }

    if (!fileSystem_.deleteFile(filePath_))
    {
        return false;
    }

    if (!contentCaptured_)
    {
        content_.swap(currentContent);
        contentCaptured_ = true;
    }

    executed_ = true;

    return true;
}

bool DeleteFileCommand::undo()
{
    if (!executed_ || !contentCaptured_)
    {
        return false;
    }

    if (fileSystem_.findFile(filePath_) != nullptr)
    {
        return false;
    }

    FileNode *restoredFile = fileSystem_.createFile(directoryPath_, fileName_, extension_, content_);

    if (restoredFile == nullptr)
    {
        return false;
    }

    executed_ = false;

    return true;
}