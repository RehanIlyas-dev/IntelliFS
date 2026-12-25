#pragma once

#include "command.h"

#include <string>

class FileSystem;

class CopyFileCommand final : public Command
{
private:
    FileSystem &fileSystem_;

    std::string requestedSourceFilePath_;
    std::string requestedDestinationDirectoryPath_;
    std::string requestedNewName_;

    std::string sourceFilePath_;
    std::string destinationDirectoryPath_;
    std::string destinationFilePath_;

    std::string sourceFileName_;
    std::string copiedFileName_;
    std::string extension_;
    std::string content_;

    bool snapshotCaptured_ = false;
    bool executed_ = false;

public:
    CopyFileCommand(FileSystem &fileSystem, const std::string &sourceFilePath, const std::string &destinationDirectoryPath, const std::string &newName = "");

    CopyFileCommand(const CopyFileCommand &) = delete;
    CopyFileCommand &operator=(const CopyFileCommand &) = delete;

    bool execute() override;
    bool undo() override;
};