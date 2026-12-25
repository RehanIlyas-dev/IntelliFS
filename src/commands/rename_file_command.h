#pragma once

#include "command.h"
#include <string>

class FileSystem;

class RenameFileCommand final : public Command
{
private:
    FileSystem &fileSystem_;

    std::string originalFilePath_;
    std::string currentFilePath_;
    std::string newFilePath_;

    std::string newName_;
    std::string newExtension_;

    std::string oldName_;
    std::string oldExtension_;

    bool originalNameCaptured_ = false;
    bool executed_ = false;

public:
    RenameFileCommand(FileSystem &fileSystem, const std::string &filePath, const std::string &newName, const std::string &newExtension);

    RenameFileCommand(const RenameFileCommand &) = delete;
    RenameFileCommand &operator=(const RenameFileCommand &) = delete;

    bool execute() override;
    bool undo() override;
};