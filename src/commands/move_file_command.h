#pragma once

#include "command.h"

#include <string>

class FileSystem;

class MoveFileCommand final : public Command
{
private:
    FileSystem &fileSystem_;

    std::string requestedSourceFilePath_;
    std::string requestedDestinationDirectoryPath_;

    std::string originalDirectoryPath_;
    std::string destinationDirectoryPath_;

    std::string originalFilePath_;
    std::string destinationFilePath_;

    std::string fileName_;
    std::string extension_;
    std::string content_;

    bool snapshotCaptured_ = false;
    bool executed_ = false;

public:
    MoveFileCommand(FileSystem &fileSystem, const std::string &sourceFilePath, const std::string &destinationDirectoryPath);

    MoveFileCommand(const MoveFileCommand &) = delete;
    MoveFileCommand &operator=(const MoveFileCommand &) = delete;

    bool execute() override;
    bool undo() override;
};