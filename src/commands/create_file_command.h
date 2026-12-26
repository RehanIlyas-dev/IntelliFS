#pragma once

#include "command.h"
#include <string>

class FileSystem;

class CreateFileCommand final : public Command
{
private:
    FileSystem &fileSystem_;

    std::string directoryPath_;
    std::string fileName_;
    std::string extension_;
    std::string content_;
    std::string filePath_;

    bool executed_ = false;

public:
    CreateFileCommand(FileSystem &fileSystem, const std::string &directoryPath, const std::string &fileName, const std::string &extension, const std::string &content);

    CreateFileCommand(const CreateFileCommand &) = delete;
    CreateFileCommand &operator=(const CreateFileCommand &) = delete;

    bool execute() override;
    bool undo() override;
};