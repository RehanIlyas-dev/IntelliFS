#pragma once

#include "command.h"
#include <string>

class FileSystem;

class DeleteFileCommand final : public Command
{
private:
    FileSystem &fileSystem_;

    std::string directoryPath_;
    std::string fileName_;
    std::string extension_;
    std::string filePath_;
    std::string content_;

    bool contentCaptured_ = false;
    bool executed_ = false;

public:
    DeleteFileCommand(FileSystem &fileSystem, const std::string &directoryPath, const std::string &fileName, const std::string &extension);

    DeleteFileCommand(const DeleteFileCommand &) = delete;
    DeleteFileCommand &operator=(const DeleteFileCommand &) = delete;

    bool execute() override;
    bool undo() override;
};