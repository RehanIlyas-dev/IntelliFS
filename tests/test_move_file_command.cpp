#include <cassert>
#include <iostream>
#include <string>

#include "../src/commands/move_file_command.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(16);

    // Prepare directories.
    assert(filesystem.createDirectory(
               "/Root", "Source") != nullptr);

    assert(filesystem.createDirectory(
               "/Root", "Backup") != nullptr);

    assert(filesystem.createDirectory(
               "/Root", "Archive") != nullptr);

    // Create a file that needs two disk blocks.
    const std::string originalContent(100, 'A');

    FileNode *originalFile = filesystem.createFile(
        "/Root/Source",
        "report",
        ".txt",
        originalContent);

    assert(originalFile != nullptr);
    assert(originalFile->blockCount == 2);

    const int originalUsedBlocks = filesystem.usedBlockCount();

    Block *originalFirstBlock = originalFile->firstBlock;

    // Create the move command.
    MoveFileCommand command(
        filesystem,
        "/Root//Source/report.txt/",
        "/Root/Backup/");

    // Cannot undo before execution.
    assert(!command.undo());

    // Execute.
    assert(command.execute());

    // Source path must no longer exist.
    assert(filesystem.findFile(
               "/Root/Source/report.txt") == nullptr);

    // File must now exist in Backup.
    FileNode *movedFile = filesystem.findFile(
        "/Root/Backup/report.txt");

    assert(movedFile != nullptr);

    // LinkedList::transferTo transfers the original node.
    assert(movedFile == originalFile);

    assert(movedFile->name == "report");
    assert(movedFile->extension == ".txt");
    assert(movedFile->content == originalContent);

    // Moving must preserve physical disk allocation.
    assert(movedFile->firstBlock == originalFirstBlock);
    assert(filesystem.usedBlockCount() == originalUsedBlocks);
    assert(movedFile->blockCount == 2);

    assert(filesystem.indexedFileCount() == 1);

    // Cannot execute twice without undo.
    assert(!command.execute());

    // Undo.
    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == nullptr);

    FileNode *restoredFile = filesystem.findFile(
        "/Root/Source/report.txt");

    assert(restoredFile == originalFile);
    assert(restoredFile->content == originalContent);
    assert(restoredFile->firstBlock == originalFirstBlock);

    assert(filesystem.usedBlockCount() == originalUsedBlocks);

    // Cannot undo twice.
    assert(!command.undo());

    // Redo.
    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == nullptr);

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == originalFile);

    // Modified content must prevent undo.
    const std::string changedContent(100, 'B');

    assert(filesystem.writeFileContent(
        "/Root/Backup/report.txt",
        changedContent));

    assert(!command.undo());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == originalFile);

    // Restore original content.
    assert(filesystem.writeFileContent(
        "/Root/Backup/report.txt",
        originalContent));

    // Undo should work again.
    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == originalFile);

    // Redo once more.
    assert(command.execute());

    // Create a replacement at the original path.
    FileNode *replacement = filesystem.createFile(
        "/Root/Source",
        "report",
        ".txt",
        "Replacement file");

    assert(replacement != nullptr);

    // Undo must not overwrite the replacement.
    assert(!command.undo());

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == replacement);

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == originalFile);

    // Remove the replacement and retry undo.
    assert(filesystem.deleteFile(
        "/Root/Source/report.txt"));

    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == originalFile);

    // Destination collision must prevent execution.
    FileNode *blockedSource = filesystem.createFile(
        "/Root/Source",
        "blocked",
        ".txt",
        "Source file");

    FileNode *blockedDestination = filesystem.createFile(
        "/Root/Backup",
        "blocked",
        ".txt",
        "Existing destination file");

    assert(blockedSource != nullptr);
    assert(blockedDestination != nullptr);

    MoveFileCommand collision(
        filesystem,
        "/Root/Source/blocked.txt",
        "/Root/Backup");

    assert(!collision.execute());

    assert(filesystem.findFile(
               "/Root/Source/blocked.txt") == blockedSource);

    assert(filesystem.findFile(
               "/Root/Backup/blocked.txt") == blockedDestination);

    // Moving to the same directory must be rejected.
    MoveFileCommand sameDirectory(
        filesystem,
        "/Root/Source/blocked.txt",
        "/Root/Source");

    assert(!sameDirectory.execute());

    // Missing source.
    MoveFileCommand missingSource(
        filesystem,
        "/Root/Source/missing.txt",
        "/Root/Backup");

    assert(!missingSource.execute());

    // Missing destination.
    MoveFileCommand missingDestination(
        filesystem,
        "/Root/Source/blocked.txt",
        "/Root/Missing");

    assert(!missingDestination.execute());

    // Invalid source path.
    MoveFileCommand invalidSource(
        filesystem,
        "/Root/Source/",
        "/Root/Backup");

    assert(!invalidSource.execute());

    // Empty files should also be movable.
    FileNode *emptyFile = filesystem.createFile(
        "/Root/Source",
        "empty",
        ".txt",
        "");

    assert(emptyFile != nullptr);
    assert(emptyFile->blockCount == 0);

    MoveFileCommand emptyCommand(
        filesystem,
        "/Root/Source/empty.txt",
        "/Root/Archive");

    assert(emptyCommand.execute());

    assert(filesystem.findFile(
               "/Root/Archive/empty.txt") == emptyFile);

    assert(emptyFile->blockCount == 0);

    assert(emptyCommand.undo());

    assert(filesystem.findFile(
               "/Root/Source/empty.txt") == emptyFile);

    // Verify final index consistency.
    assert(filesystem.indexedFileCount() == 4);

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == originalFile);

    assert(filesystem.findFile(
               "/Root/Source/blocked.txt") == blockedSource);

    assert(filesystem.findFile(
               "/Root/Backup/blocked.txt") == blockedDestination);

    assert(filesystem.findFile(
               "/Root/Archive/empty.txt") == nullptr);

    std::cout << "All MoveFileCommand tests passed.\n";

    return 0;
}