#include <cassert>
#include <iostream>
#include <string>

#include "../src/commands/rename_file_command.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(8);

    assert(filesystem.createDirectory("/Root", "Documents") != nullptr);

    FileNode *report = filesystem.createFile(
        "/Root/Documents",
        "report",
        ".txt",
        "Important document content");

    assert(report != nullptr);

    const int blocksBefore = filesystem.usedBlockCount();

    RenameFileCommand command(
        filesystem,
        "/Root//Documents/report.txt/",
        "meeting",
        ".md");

    // Undo before execution must fail
    assert(!command.undo());

    // Execute the rename
    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == nullptr);

    assert(filesystem.findFile(
               "/Root/Documents/meeting.md") == report);

    assert(report->name == "meeting");
    assert(report->extension == ".md");

    // Renaming must preserve file content and disk allocation
    std::string content;

    assert(filesystem.readFileContent(
        "/Root/Documents/meeting.md", content));

    assert(content == "Important document content");
    assert(filesystem.usedBlockCount() == blocksBefore);

    // A command cannot execute twice without being undone
    assert(!command.execute());

    // Undo
    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Documents/meeting.md") == nullptr);

    assert(filesystem.findFile(
               "/Root/Documents/report.txt") == report);

    assert(report->name == "report");
    assert(report->extension == ".txt");

    // Cannot undo twice
    assert(!command.undo());

    // Redo
    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Documents/meeting.md") == report);

    // No-op rename must not be treated as a successful command
    RenameFileCommand noOp(
        filesystem,
        "/Root/Documents/meeting.md",
        "meeting",
        ".md");

    assert(!noOp.execute());

    // Destination collision
    FileNode *occupied = filesystem.createFile(
        "/Root/Documents",
        "occupied",
        ".txt",
        "Existing file");

    assert(occupied != nullptr);

    RenameFileCommand collision(
        filesystem,
        "/Root/Documents/meeting.md",
        "occupied",
        ".txt");

    assert(!collision.execute());
    assert(!collision.undo());

    assert(filesystem.findFile(
               "/Root/Documents/meeting.md") == report);

    assert(filesystem.findFile(
               "/Root/Documents/occupied.txt") == occupied);

    // Invalid destination name
    RenameFileCommand invalid(
        filesystem,
        "/Root/Documents/meeting.md",
        "bad/name",
        ".txt");

    assert(!invalid.execute());
    assert(filesystem.findFile(
               "/Root/Documents/meeting.md") == report);

    // Missing source file
    RenameFileCommand missing(
        filesystem,
        "/Root/Documents/missing.txt",
        "newfile",
        ".txt");

    assert(!missing.execute());
    assert(!missing.undo());

    std::cout << "All RenameFileCommand tests passed.\n";

    return 0;
}