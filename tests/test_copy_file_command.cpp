#include <cassert>
#include <iostream>
#include <string>

#include "../src/commands/copy_file_command.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(32);

    // Prepare directories.
    assert(filesystem.createDirectory(
               "/Root", "Source") != nullptr);

    assert(filesystem.createDirectory(
               "/Root", "Backup") != nullptr);

    assert(filesystem.createDirectory(
               "/Root", "Archive") != nullptr);

    assert(filesystem.createDirectory(
               "/Root", "Work") != nullptr);

    // Create a source file requiring two blocks.
    const std::string originalContent(100, 'A');

    FileNode *sourceFile = filesystem.createFile(
        "/Root/Source",
        "report",
        ".txt",
        originalContent);

    assert(sourceFile != nullptr);
    assert(sourceFile->blockCount == 2);

    Block *originalFirstBlock = sourceFile->firstBlock;

    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 1);

    // Create the command.
    CopyFileCommand command(
        filesystem,
        "/Root//Source/report.txt/",
        "/Root/Backup/");

    // Undo before execution must fail.
    assert(!command.undo());

    // First execution.
    assert(command.execute());

    // Original must remain unchanged.
    assert(filesystem.findFile(
               "/Root/Source/report.txt") == sourceFile);

    assert(sourceFile->content == originalContent);
    assert(sourceFile->firstBlock == originalFirstBlock);

    // Verify independent copy.
    FileNode *copiedFile = filesystem.findFile(
        "/Root/Backup/report.txt");

    assert(copiedFile != nullptr);
    assert(copiedFile != sourceFile);

    assert(copiedFile->name == "report");
    assert(copiedFile->extension == ".txt");
    assert(copiedFile->content == originalContent);

    assert(copiedFile->firstBlock != nullptr);
    assert(copiedFile->firstBlock != originalFirstBlock);
    assert(copiedFile->blockCount == sourceFile->blockCount);

    assert(filesystem.usedBlockCount() == 4);
    assert(filesystem.indexedFileCount() == 2);

    std::string copiedContent;

    assert(filesystem.readFileContent(
        "/Root/Backup/report.txt",
        copiedContent));

    assert(copiedContent == originalContent);

    // Cannot execute twice without undo.
    assert(!command.execute());

    // Undo.
    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == nullptr);

    assert(filesystem.findFile(
               "/Root/Source/report.txt") == sourceFile);

    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 1);

    // Cannot undo twice.
    assert(!command.undo());

    // Redo.
    assert(command.execute());

    copiedFile = filesystem.findFile(
        "/Root/Backup/report.txt");

    assert(copiedFile != nullptr);
    assert(copiedFile != sourceFile);
    assert(copiedFile->content == originalContent);

    assert(copiedFile->firstBlock != sourceFile->firstBlock);

    // Modified copy must not be deleted by undo.
    const std::string changedContent(100, 'B');

    assert(filesystem.writeFileContent(
        "/Root/Backup/report.txt",
        changedContent));

    assert(!command.undo());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == copiedFile);

    // Restore original copy content.
    assert(filesystem.writeFileContent(
        "/Root/Backup/report.txt",
        originalContent));

    assert(command.undo());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == nullptr);

    // Modify the source after undo.
    const std::string modifiedSourceContent =
        "Changed source after the original copy";

    assert(filesystem.writeFileContent(
        "/Root/Source/report.txt",
        modifiedSourceContent));

    // Redo must use the saved snapshot, not the changed source.
    assert(command.execute());

    assert(filesystem.readFileContent(
        "/Root/Backup/report.txt",
        copiedContent));

    assert(copiedContent == originalContent);

    assert(filesystem.readFileContent(
        "/Root/Source/report.txt",
        copiedContent));

    assert(copiedContent == modifiedSourceContent);

    assert(command.undo());

    // A destination collision must prevent redo.
    FileNode *replacement = filesystem.createFile(
        "/Root/Backup",
        "report",
        ".txt",
        "Replacement file");

    assert(replacement != nullptr);

    assert(!command.execute());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") == replacement);

    // Remove the replacement and retry redo.
    assert(filesystem.deleteFile(
        "/Root/Backup/report.txt"));

    assert(command.execute());

    assert(filesystem.findFile(
               "/Root/Backup/report.txt") != nullptr);

    assert(command.undo());

    // Test copying with a different destination filename.
    CopyFileCommand renamedCopy(
        filesystem,
        "/Root/Source/report.txt",
        "/Root/Archive",
        "report_backup");

    assert(renamedCopy.execute());

    FileNode *backupFile = filesystem.findFile(
        "/Root/Archive/report_backup.txt");

    assert(backupFile != nullptr);
    assert(backupFile->name == "report_backup");
    assert(backupFile->extension == ".txt");
    assert(backupFile->content == modifiedSourceContent);

    assert(renamedCopy.undo());

    assert(filesystem.findFile(
               "/Root/Archive/report_backup.txt") == nullptr);

    // Copy an empty file.
    FileNode *emptySource = filesystem.createFile(
        "/Root/Source",
        "empty",
        ".txt",
        "");

    assert(emptySource != nullptr);
    assert(emptySource->blockCount == 0);
    assert(emptySource->firstBlock == nullptr);

    CopyFileCommand emptyCopy(
        filesystem,
        "/Root/Source/empty.txt",
        "/Root/Work");

    assert(emptyCopy.execute());

    FileNode *copiedEmptyFile = filesystem.findFile(
        "/Root/Work/empty.txt");

    assert(copiedEmptyFile != nullptr);
    assert(copiedEmptyFile != emptySource);
    assert(copiedEmptyFile->content.empty());
    assert(copiedEmptyFile->blockCount == 0);
    assert(copiedEmptyFile->firstBlock == nullptr);

    assert(emptyCopy.undo());

    assert(filesystem.findFile(
               "/Root/Work/empty.txt") == nullptr);

    assert(emptyCopy.execute());

    assert(filesystem.findFile(
               "/Root/Work/empty.txt") != nullptr);

    assert(emptyCopy.undo());

    // Copy into the same directory with the same name must fail.
    CopyFileCommand sameLocation(
        filesystem,
        "/Root/Source/report.txt",
        "/Root/Source");

    assert(!sameLocation.execute());

    // Missing source file.
    CopyFileCommand missingSource(
        filesystem,
        "/Root/Source/missing.txt",
        "/Root/Backup");

    assert(!missingSource.execute());
    assert(!missingSource.undo());

    // Missing destination directory.
    CopyFileCommand missingDestination(
        filesystem,
        "/Root/Source/report.txt",
        "/Root/Missing");

    assert(!missingDestination.execute());

    // Invalid destination filename.
    CopyFileCommand invalidName(
        filesystem,
        "/Root/Source/report.txt",
        "/Root/Backup",
        "bad/name");

    assert(!invalidName.execute());

    // Disk-full handling.
    FileSystem fullFilesystem(2);

    assert(fullFilesystem.createDirectory(
               "/Root", "Source") != nullptr);

    assert(fullFilesystem.createDirectory(
               "/Root", "Backup") != nullptr);

    FileNode *fullSource = fullFilesystem.createFile(
        "/Root/Source",
        "large",
        ".txt",
        std::string(100, 'X'));

    assert(fullSource != nullptr);
    assert(fullFilesystem.usedBlockCount() == 2);

    CopyFileCommand fullDiskCommand(
        fullFilesystem,
        "/Root/Source/large.txt",
        "/Root/Backup");

    assert(!fullDiskCommand.execute());

    assert(fullFilesystem.findFile(
               "/Root/Source/large.txt") == fullSource);

    assert(fullFilesystem.findFile(
               "/Root/Backup/large.txt") == nullptr);

    assert(fullFilesystem.usedBlockCount() == 2);
    assert(fullFilesystem.indexedFileCount() == 1);

    std::cout << "All CopyFileCommand tests passed.\n";

    return 0;
}