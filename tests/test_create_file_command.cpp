#include <cassert>
#include <iostream>
#include <string>

#include "../src/commands/create_file_command.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(8);

    assert(filesystem.createDirectory(
               "/Root", "Documents") != nullptr);

    const std::string content(100, 'A');

    CreateFileCommand command(
        filesystem,
        "/Root/Documents/",
        "report",
        ".txt",
        content);

    // Cannot undo before execution
    assert(!command.undo());

    // Execute
    assert(command.execute());

    FileNode *file =
        filesystem.findFile("/Root/Documents/report.txt");

    assert(file != nullptr);
    assert(file->name == "report");
    assert(file->extension == ".txt");
    assert(file->content == content);
    assert(file->blockCount == 2);

    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 1);

    // Cannot execute twice
    assert(!command.execute());

    // Undo
    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == nullptr);

    assert(filesystem.usedBlockCount() == 0);
    assert(filesystem.indexedFileCount() == 0);

    // Cannot undo twice
    assert(!command.undo());

    // Redo
    assert(command.execute());

    file = filesystem.findFile(
        "/Root/Documents/report.txt");

    assert(file != nullptr);
    assert(file->content == content);
    assert(file->blockCount == 2);

    assert(filesystem.usedBlockCount() == 2);

    // Changed content must prevent accidental deletion
    const std::string alteredContent(100, 'B');

    assert(filesystem.writeFileContent(
        "/Root/Documents/report.txt",
        alteredContent));

    assert(!command.undo());

    // Restore original content, then undo should work
    assert(filesystem.writeFileContent(
        "/Root/Documents/report.txt",
        content));

    assert(command.undo());

    // Duplicate filename
    assert(filesystem.createFile(
               "/Root/Documents",
               "occupied",
               ".txt",
               "Existing file") != nullptr);

    CreateFileCommand duplicate(
        filesystem,
        "/Root/Documents",
        "occupied",
        ".txt",
        "New content");

    assert(!duplicate.execute());

    // Invalid filename
    CreateFileCommand invalid(
        filesystem,
        "/Root/Documents",
        "bad/name",
        ".txt",
        "Content");

    assert(!invalid.execute());

    // Missing directory
    CreateFileCommand missingDirectory(
        filesystem,
        "/Root/Missing",
        "test",
        ".txt",
        "Content");

    assert(!missingDirectory.execute());

    // Empty file should work without disk allocation
    CreateFileCommand emptyFile(
        filesystem,
        "/Root/Documents",
        "empty",
        ".txt",
        "");

    assert(emptyFile.execute());

    assert(filesystem.findFile(
               "/Root/Documents/empty.txt") != nullptr);

    assert(emptyFile.undo());

    assert(filesystem.findFile(
               "/Root/Documents/empty.txt") == nullptr);

    // Disk-full handling
    FileSystem fullFilesystem(1);

    assert(fullFilesystem.createDirectory(
               "/Root", "Storage") != nullptr);

    assert(fullFilesystem.createFile(
               "/Root/Storage",
               "existing",
               ".txt",
               std::string(64, 'X')) != nullptr);

    CreateFileCommand fullDisk(
        fullFilesystem,
        "/Root/Storage",
        "extra",
        ".txt",
        "Cannot fit");

    assert(!fullDisk.execute());

    assert(fullFilesystem.usedBlockCount() == 1);
    assert(fullFilesystem.indexedFileCount() == 1);

    std::cout << "All CreateFileCommand tests passed.\n";

    return 0;
}