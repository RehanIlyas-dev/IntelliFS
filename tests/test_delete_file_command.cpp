#include <cassert>
#include <iostream>
#include <string>

#include "../src/commands/delete_file_command.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(8);

    assert(filesystem.createDirectory(
               "/Root", "Documents") != nullptr);

    const std::string originalContent(100, 'A');

    FileNode *originalFile = filesystem.createFile(
        "/Root/Documents",
        "report",
        ".txt",
        originalContent);

    assert(originalFile != nullptr);
    assert(filesystem.usedBlockCount() == 2);

    DeleteFileCommand command(
        filesystem,
        "/Root/Documents/",
        "report",
        ".txt");

    // Cannot undo before deletion
    assert(!command.undo());

    // Execute deletion
    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == nullptr);

    assert(filesystem.usedBlockCount() == 0);
    assert(filesystem.indexedFileCount() == 0);

    // Cannot execute twice
    assert(!command.execute());

    // Undo deletion
    assert(command.undo());

    FileNode *restoredFile = filesystem.findFile(
        "/Root/Documents/report.txt");

    assert(restoredFile != nullptr);
    assert(restoredFile->name == "report");
    assert(restoredFile->extension == ".txt");
    assert(restoredFile->content == originalContent);

    std::string restoredContent;

    assert(filesystem.readFileContent(
        "/Root/Documents/report.txt", restoredContent));

    assert(restoredContent == originalContent);
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 1);

    // Cannot undo twice
    assert(!command.undo());

    // Modified content must prevent redo
    const std::string changedContent(100, 'B');

    assert(filesystem.writeFileContent(
        "/Root/Documents/report.txt", changedContent));

    assert(!command.execute());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") != nullptr);

    // Restore the original content
    assert(filesystem.writeFileContent(
        "/Root/Documents/report.txt", originalContent));

    // Redo deletion
    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == nullptr);

    assert(filesystem.usedBlockCount() == 0);

    // Test path collision during undo
    FileNode *replacement = filesystem.createFile(
        "/Root/Documents",
        "report",
        ".txt",
        "Replacement file");

    assert(replacement != nullptr);

    assert(!command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == replacement);

    // Remove replacement, then retry undo
    assert(filesystem.deleteFile(
        "/Root/Documents/report.txt"));

    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") != nullptr);

    // Test insufficient disk space during undo
    assert(command.execute());

    const std::string fullContent(512, 'X');

    assert(filesystem.createFile(
               "/Root/Documents",
               "filler",
               ".txt",
               fullContent) != nullptr);

    assert(filesystem.usedBlockCount() == 8);

    // Undo must fail because there are no free blocks
    assert(!command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == nullptr);

    // Free disk space and retry
    assert(filesystem.deleteFile(
        "/Root/Documents/filler.txt"));

    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") != nullptr);

    // Test empty-file deletion and restoration
    assert(filesystem.createFile(
               "/Root/Documents",
               "empty",
               ".txt",
               "") != nullptr);

    DeleteFileCommand emptyCommand(
        filesystem,
        "/Root/Documents",
        "empty",
        ".txt");

    assert(emptyCommand.execute());

    assert(filesystem.findFile(
               "/Root/Documents/empty.txt") == nullptr);

    assert(emptyCommand.undo());

    FileNode *emptyFile = filesystem.findFile(
        "/Root/Documents/empty.txt");

    assert(emptyFile != nullptr);
    assert(emptyFile->content.empty());
    assert(emptyFile->blockCount == 0);

    // Invalid filename
    DeleteFileCommand invalid(
        filesystem,
        "/Root/Documents",
        "bad/name",
        ".txt");

    assert(!invalid.execute());

    // Missing file
    DeleteFileCommand missing(
        filesystem,
        "/Root/Documents",
        "missing",
        ".txt");

    assert(!missing.execute());
    assert(!missing.undo());

    std::cout << "All DeleteFileCommand tests passed.\n";

    return 0;
}