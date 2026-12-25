#include "create_file_command.h"

#include "../filesystem/file_system.h"
#include "../filesystem/file_node.h"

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

CreateFileCommand::CreateFileCommand(FileSystem &fileSystem, const std::string &directoryPath, const std::string &fileName, const std::string &extension, const std::string &content)
    : fileSystem_(fileSystem),
      directoryPath_(directoryPath),
      fileName_(fileName),
      extension_(extension),
      content_(content),
      filePath_(buildFilePath(directoryPath, fileName, extension))
{
}

bool CreateFileCommand::execute()
{
    if (executed_)
    {
        return false;
    }

    if (directoryPath_.empty() || fileName_.empty() || fileName_ == "." || fileName_ == ".." || fileName_.find('/') != std::string::npos || extension_.find('/') != std::string::npos)
    {
        return false;
    }

    FileNode *createdFile = fileSystem_.createFile(directoryPath_, fileName_, extension_, content_);

    if (createdFile == nullptr)
    {
        return false;
    }

    executed_ = true;

    return true;
}

bool CreateFileCommand::undo()
{
    if (!executed_)
    {
        return false;
    }

    std::string currentContent;

    if (!fileSystem_.readFileContent(filePath_, currentContent))
    {
        return false;
    }

    if (currentContent != content_)
    {
        return false;
    }

    if (!fileSystem_.deleteFile(filePath_))
    {
        return false;
    }

    executed_ = false;

    return true;
}