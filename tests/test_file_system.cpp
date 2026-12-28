#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/block.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/file_node.h"
#include "../src/core/linked_list.h"

int main()
{
    static_assert(
        !std::is_copy_constructible_v<FileSystem>,
        "FileSystem must not be copyable");

    FileSystem filesystem(16);

    // Test root directory
    Directory *root = filesystem.rootDirectory();

    assert(root != nullptr);
    assert(root->name == "Root");
    assert(root->parent == nullptr);

    // Test directory creation
    Directory *documents =
        filesystem.createDirectory("/Root", "Documents");

    assert(documents != nullptr);
    assert(documents->name == "Documents");
    assert(documents->parent == root);

    Directory *work =
        filesystem.createDirectory("/Root", "Work");

    assert(work != nullptr);
    assert(work->name == "Work");

    Directory *university =
        filesystem.createDirectory(
            "/Root/Documents",
            "University");

    assert(university != nullptr);
    assert(university->parent == documents);

    // Test directory searching
    assert(filesystem.findDirectory("/Root") == root);
    assert(filesystem.findDirectory("/Root/Documents") == documents);
    assert(filesystem.findDirectory("/Root/Work") == work);

    assert(
        filesystem.findDirectory(
            "/Root/Documents/University") == university);

    assert(filesystem.findDirectory("/Root/Missing") == nullptr);

    // Test invalid and duplicate directories
    assert(
        filesystem.createDirectory(
            "/Root/Missing", "Test") == nullptr);

    assert(
        filesystem.createDirectory(
            "/Root", "Documents") == nullptr);

    assert(
        filesystem.createDirectory(
            "/Root", "") == nullptr);

    assert(
        filesystem.createDirectory(
            "/Root", "New/Folder") == nullptr);

    // Test initial disk capacity
    assert(filesystem.diskCapacity() == 16);
    assert(filesystem.usedBlockCount() == 0);
    assert(filesystem.freeBlockCount() == 16);

    // Test actual file creation
    const std::string documentContent =
        "This is my first IntelliFS file.";

    FileNode *createdFile = filesystem.createFile(
        "/Root/Documents",
        "report",
        ".txt",
        documentContent);

    assert(createdFile != nullptr);
    assert(createdFile->name == "report");
    assert(createdFile->extension == ".txt");
    assert(createdFile->content == documentContent);
    assert(createdFile->size ==
           static_cast<int>(documentContent.length()));
    assert(createdFile->blockCount == 1);
    assert(createdFile->firstBlock != nullptr);

    // Test that the file is stored inside its directory
    const LinkedList<FileNode> *documentFiles =
        filesystem.listFiles("/Root/Documents");

    assert(documentFiles != nullptr);
    assert(documentFiles->size() == 1);

    // Test file indexing and searching
    assert(
        filesystem.findFile(
            "/Root/Documents/report.txt") == createdFile);

    assert(filesystem.indexedFileCount() == 1);
    assert(filesystem.usedBlockCount() == 1);

    // Create another file in a different directory
    FileNode *createdWorkFile = filesystem.createFile(
        "/Root/Work",
        "notes",
        ".txt",
        "Work related notes.");

    assert(createdWorkFile != nullptr);
    assert(createdWorkFile->name == "notes");
    assert(createdWorkFile->extension == ".txt");
    assert(createdWorkFile->content == "Work related notes.");
    assert(createdWorkFile->blockCount == 1);

    assert(
        filesystem.findFile(
            "/Root/Work/notes.txt") == createdWorkFile);

    assert(filesystem.listFiles("/Root/Work") != nullptr);
    assert(filesystem.listFiles("/Root/Work")->size() == 1);

    assert(filesystem.indexedFileCount() == 2);
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.freeBlockCount() == 14);

    // Test duplicate and invalid file creation
    assert(
        filesystem.createFile(
            "/Root/Documents",
            "report",
            ".txt",
            "Duplicate file") == nullptr);

    assert(
        filesystem.createFile(
            "/Root/Missing",
            "test",
            ".txt",
            "Test") == nullptr);

    assert(
        filesystem.createFile(
            "/Root/Documents",
            "",
            ".txt",
            "Test") == nullptr);

    // Test file indexing separately using external FileNode objects
    FileNode externalDocumentFile;
    externalDocumentFile.name = "external_report";
    externalDocumentFile.extension = ".txt";
    externalDocumentFile.content = "External document report";

    FileNode externalWorkFile;
    externalWorkFile.name = "external_report";
    externalWorkFile.extension = ".txt";
    externalWorkFile.content = "External work report";

    assert(
        filesystem.indexFile(
            "/Root/Documents/external_report.txt",
            &externalDocumentFile));

    assert(
        filesystem.indexFile(
            "/Root/Work/external_report.txt",
            &externalWorkFile));

    assert(filesystem.indexedFileCount() == 4);

    // Test searching externally indexed files
    assert(
        filesystem.findFile(
            "/Root/Documents/external_report.txt") == &externalDocumentFile);

    assert(
        filesystem.findFile(
            "/Root/Work/external_report.txt") == &externalWorkFile);

    assert(
        filesystem.findFile(
            "/Root/Missing/file.txt") == nullptr);

    // Test duplicate file indexing
    FileNode replacementFile;

    assert(
        !filesystem.indexFile(
            "/Root/Documents/external_report.txt",
            &replacementFile));

    assert(filesystem.indexedFileCount() == 4);

    // Test const file searching
    const FileSystem &constFilesystem = filesystem;

    const FileNode *constFile =
        constFilesystem.findFile(
            "/Root/Documents/external_report.txt");

    assert(constFile == &externalDocumentFile);
    assert(constFile->content == "External document report");

    // Test removing a file index
    assert(
        filesystem.removeFileIndex(
            "/Root/Documents/external_report.txt"));

    assert(
        filesystem.findFile(
            "/Root/Documents/external_report.txt") == nullptr);

    assert(
        filesystem.findFile(
            "/Root/Work/external_report.txt") == &externalWorkFile);

    assert(filesystem.indexedFileCount() == 3);
    assert(externalDocumentFile.name == "external_report");

    // Test actual file deletion
    assert(filesystem.deleteFile("/Root/Documents/report.txt"));

    assert(
        filesystem.findFile("/Root/Documents/report.txt") == nullptr);

    assert(filesystem.listFiles("/Root/Documents")->size() == 0);

    assert(filesystem.indexedFileCount() == 2);
    assert(filesystem.usedBlockCount() == 1);
    assert(filesystem.freeBlockCount() == 15);

    // Test deleting a file that does not exist
    assert(!filesystem.deleteFile("/Root/Documents/missing.txt"));

    // Test recursive directory deletion
    Directory *archive =
        filesystem.createDirectory("/Root", "Archive");

    assert(archive != nullptr);

    Directory *backup =
        filesystem.createDirectory("/Root/Archive", "Backup");

    assert(backup != nullptr);

    FileNode *archiveFile = filesystem.createFile(
        "/Root/Archive",
        "data",
        ".txt",
        "Archive information.");

    assert(archiveFile != nullptr);

    FileNode *backupFile = filesystem.createFile(
        "/Root/Archive/Backup",
        "saved",
        ".txt",
        "Backup information.");

    assert(backupFile != nullptr);

    assert(filesystem.indexedFileCount() == 4);
    assert(filesystem.usedBlockCount() == 3);

    // Delete Archive and everything inside it
    assert(filesystem.deleteDirectory("/Root/Archive"));

    assert(filesystem.findDirectory("/Root/Archive") == nullptr);
    assert(filesystem.findDirectory("/Root/Archive/Backup") == nullptr);

    assert(filesystem.findFile("/Root/Archive/data.txt") == nullptr);
    assert(filesystem.findFile("/Root/Archive/Backup/saved.txt") == nullptr);

    assert(filesystem.indexedFileCount() == 2);
    assert(filesystem.usedBlockCount() == 1);
    assert(filesystem.freeBlockCount() == 15);

    // Test invalid directory deletion
    assert(!filesystem.deleteDirectory("/Root/Missing"));

    // Root directory must not be deleted
    assert(!filesystem.deleteDirectory("/Root"));

    assert(filesystem.rootDirectory() == root);

    // Test block access
    Block &block = filesystem.blockAt(3);

    block.isUsed = true;
    block.data = "IntelliFS block";

    assert(filesystem.blockAt(3).isUsed);
    assert(filesystem.blockAt(3).data == "IntelliFS block");
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.freeBlockCount() == 14);

    // Test const access
    const Directory *constRoot = constFilesystem.rootDirectory();
    const Block &constBlock = constFilesystem.blockAt(3);

    assert(constRoot->name == "Root");
    assert(constBlock.data == "IntelliFS block");

    // Test invalid file paths
    bool invalidPathThrew = false;

    try
    {
        filesystem.indexFile("", &externalDocumentFile);
    }
    catch (const std::invalid_argument &)
    {
        invalidPathThrew = true;
    }

    assert(invalidPathThrew);

    // Test null file pointer
    bool nullFileThrew = false;

    try
    {
        filesystem.indexFile("/Root/null.txt", nullptr);
    }
    catch (const std::invalid_argument &)
    {
        nullFileThrew = true;
    }

    assert(nullFileThrew);

    // Test invalid block access
    bool invalidBlockThrew = false;

    try
    {
        filesystem.blockAt(16);
    }
    catch (const std::out_of_range &)
    {
        invalidBlockThrew = true;
    }

    assert(invalidBlockThrew);

    // Test invalid disk capacity
    bool invalidCapacityThrew = false;

    try
    {
        FileSystem invalidFilesystem(0);
    }
    catch (const std::invalid_argument &)
    {
        invalidCapacityThrew = true;
    }

    assert(invalidCapacityThrew);

    // Test disk-full handling and block reuse
    FileSystem edgeFilesystem(2);

    edgeFilesystem.createDirectory("/Root", "Storage");

    // A 128-character file needs exactly two 64-byte blocks
    std::string largeContent(128, 'A');

    FileNode *largeFile = edgeFilesystem.createFile(
        "/Root/Storage",
        "large",
        ".txt",
        largeContent);

    assert(largeFile != nullptr);
    assert(largeFile->blockCount == 2);
    assert(edgeFilesystem.usedBlockCount() == 2);
    assert(edgeFilesystem.freeBlockCount() == 0);

    // Disk is full, so another non-empty file must fail
    assert(
        edgeFilesystem.createFile(
            "/Root/Storage",
            "extra",
            ".txt",
            "Another file") == nullptr);

    assert(edgeFilesystem.usedBlockCount() == 2);

    // Delete the large file and release its blocks
    assert(
        edgeFilesystem.deleteFile(
            "/Root/Storage/large.txt"));

    assert(edgeFilesystem.usedBlockCount() == 0);
    assert(edgeFilesystem.freeBlockCount() == 2);

    // Released blocks should be reusable
    FileNode *replacement = edgeFilesystem.createFile(
        "/Root/Storage",
        "replacement",
        ".txt",
        "Reusable space");

    assert(replacement != nullptr);
    assert(replacement->blockCount == 1);
    assert(edgeFilesystem.usedBlockCount() == 1);

    // Empty files should not consume disk blocks
    FileNode *emptyFile = edgeFilesystem.createFile(
        "/Root/Storage",
        "empty",
        ".txt",
        "");

    assert(emptyFile != nullptr);
    assert(emptyFile->size == 0);
    assert(emptyFile->blockCount == 0);
    assert(emptyFile->firstBlock == nullptr);
    assert(edgeFilesystem.usedBlockCount() == 1);

    assert(edgeFilesystem.indexedFileCount() == 2);

    // Test canonical path handling
    FileSystem pathFilesystem(4);

    assert(
        pathFilesystem.createDirectory("/Root", "Alias") != nullptr);

    // Create using a non-canonical directory path
    FileNode *aliasFile = pathFilesystem.createFile(
        "Root//Alias/",
        "alias",
        ".txt",
        "Path normalization test");

    assert(aliasFile != nullptr);

    // Search using the canonical path
    assert(
        pathFilesystem.findFile("/Root/Alias/alias.txt") == aliasFile);

    // Delete using a different path representation
    assert(pathFilesystem.deleteFile("Root/Alias/alias.txt"));

    assert(
        pathFilesystem.findFile("/Root/Alias/alias.txt") == nullptr);

    assert(pathFilesystem.usedBlockCount() == 0);

    // Create another file through a non-canonical path
    FileNode *nestedAliasFile = pathFilesystem.createFile(
        "Root/Alias/",
        "nested",
        ".txt",
        "Recursive cleanup test");

    assert(nestedAliasFile != nullptr);

    // Recursive deletion must also remove its index entry
    assert(pathFilesystem.deleteDirectory("/Root/Alias"));

    assert(
        pathFilesystem.findFile("/Root/Alias/nested.txt") == nullptr);

    assert(pathFilesystem.indexedFileCount() == 0);
    assert(pathFilesystem.usedBlockCount() == 0);

    // Test successful file rename
    assert(
        filesystem.renameFile(
            "/Root/Work/notes.txt",
            "meeting",
            ".md"));

    assert(createdWorkFile->name == "meeting");
    assert(createdWorkFile->extension == ".md");

    assert(
        filesystem.findFile(
            "/Root/Work/notes.txt") == nullptr);

    assert(
        filesystem.findFile(
            "/Root/Work/meeting.md") == createdWorkFile);

    // Renaming must preserve file content and disk allocation
    assert(createdWorkFile->content == "Work related notes.");
    assert(createdWorkFile->blockCount == 1);
    assert(filesystem.usedBlockCount() == 2);

    // Renaming to the same name should succeed as a no-op
    assert(
        filesystem.renameFile(
            "/Root/Work/meeting.md",
            "meeting",
            ".md"));

    // Invalid rename requests
    assert(
        !filesystem.renameFile(
            "/Root/Work/meeting.md",
            "",
            ".txt"));

    assert(
        !filesystem.renameFile(
            "/Root/Work/meeting.md",
            "bad/name",
            ".txt"));

    assert(
        !filesystem.renameFile(
            "/Root/Missing/meeting.md",
            "new",
            ".txt"));

    // Test destination collision
    FileNode collisionFile;

    assert(
        filesystem.indexFile(
            "/Root/Work/conflict.txt",
            &collisionFile));

    assert(
        !filesystem.renameFile(
            "/Root/Work/meeting.md",
            "conflict",
            ".txt"));

    assert(
        filesystem.findFile(
            "/Root/Work/meeting.md") == createdWorkFile);

    assert(filesystem.removeFileIndex("/Root/Work/conflict.txt"));

    // Test recursive directory rename
    FileSystem renameFilesystem(16);

    Directory *projects =
        renameFilesystem.createDirectory("/Root", "Projects");

    assert(projects != nullptr);

    Directory *source =
        renameFilesystem.createDirectory("/Root/Projects", "Source");

    assert(source != nullptr);

    FileNode *readme = renameFilesystem.createFile(
        "/Root/Projects",
        "README",
        ".txt",
        "Project documentation.");

    assert(readme != nullptr);

    FileNode *mainFile = renameFilesystem.createFile(
        "/Root/Projects/Source",
        "main",
        ".cpp",
        "int main() { return 0; }");

    assert(mainFile != nullptr);

    // Prepare an index collision in the destination subtree
    FileNode externalCollision;
    externalCollision.name = "main";
    externalCollision.extension = ".cpp";

    assert(
        renameFilesystem.indexFile(
            "/Root/Archive/Source/main.cpp",
            &externalCollision));

    // Renaming must fail without changing the original directory
    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Projects",
            "Archive"));

    assert(
        renameFilesystem.findDirectory("/Root/Projects") == projects);

    assert(
        renameFilesystem.findFile(
            "/Root/Projects/README.txt") == readme);

    assert(
        renameFilesystem.findFile(
            "/Root/Projects/Source/main.cpp") == mainFile);

    assert(
        renameFilesystem.findFile(
            "/Root/Archive/README.txt") == nullptr);

    // Remove the artificial collision and retry
    assert(
        renameFilesystem.removeFileIndex(
            "/Root/Archive/Source/main.cpp"));

    assert(
        renameFilesystem.renameDirectory(
            "/Root/Projects",
            "Archive"));

    // Verify the renamed directory and descendants
    assert(
        renameFilesystem.findDirectory("/Root/Projects") == nullptr);

    assert(
        renameFilesystem.findDirectory("/Root/Archive") == projects);

    assert(
        renameFilesystem.findDirectory(
            "/Root/Archive/Source") == source);

    // Verify all file index entries were updated
    assert(
        renameFilesystem.findFile(
            "/Root/Projects/README.txt") == nullptr);

    assert(
        renameFilesystem.findFile(
            "/Root/Projects/Source/main.cpp") == nullptr);

    assert(
        renameFilesystem.findFile(
            "/Root/Archive/README.txt") == readme);

    assert(
        renameFilesystem.findFile(
            "/Root/Archive/Source/main.cpp") == mainFile);

    // Verify that file contents and block allocation are unchanged
    assert(readme->content == "Project documentation.");
    assert(mainFile->content == "int main() { return 0; }");

    assert(renameFilesystem.usedBlockCount() == 2);
    assert(renameFilesystem.indexedFileCount() == 2);

    // Test invalid directory rename requests
    assert(
        !renameFilesystem.renameDirectory(
            "/Root",
            "NewRoot"));

    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Archive",
            ""));

    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Archive",
            "Bad/Name"));

    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Archive",
            ".."));

    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Missing",
            "NewName"));

    // Test sibling collision
    assert(
        renameFilesystem.createDirectory(
            "/Root",
            "Occupied") != nullptr);

    assert(
        !renameFilesystem.renameDirectory(
            "/Root/Archive",
            "Occupied"));

    // Test renaming an empty directory subtree
    Directory *empty =
        renameFilesystem.createDirectory("/Root", "Empty");

    assert(empty != nullptr);

    Directory *emptyChild =
        renameFilesystem.createDirectory("/Root/Empty", "Child");

    assert(emptyChild != nullptr);

    assert(
        renameFilesystem.renameDirectory(
            "/Root/Empty",
            "EmptyRenamed"));

    assert(
        renameFilesystem.findDirectory(
            "/Root/EmptyRenamed") == empty);

    assert(
        renameFilesystem.findDirectory(
            "/Root/EmptyRenamed/Child") == emptyChild);

    // Test multi-block file content storage
    FileSystem multiBlockFilesystem(10);

    Directory *storage =
        multiBlockFilesystem.createDirectory("/Root", "Storage");

    assert(storage != nullptr);

    std::string multiBlockContent(150, 'X');

    FileNode *multiBlockFile =
        multiBlockFilesystem.createFile(
            "/Root/Storage",
            "large",
            ".txt",
            multiBlockContent);

    assert(multiBlockFile != nullptr);
    assert(multiBlockFile->size == 150);
    assert(multiBlockFile->blockCount == 3);
    assert(multiBlockFile->firstBlock != nullptr);

    // Reconstruct the original content from disk blocks
    std::string reconstructedContent;

    for (int i = 0; i < multiBlockFile->blockCount; i++)
    {
        reconstructedContent +=
            multiBlockFile->firstBlock[i].data;
    }

    assert(reconstructedContent == multiBlockContent);

    assert(multiBlockFilesystem.usedBlockCount() == 3);
    assert(multiBlockFilesystem.freeBlockCount() == 7);

    // Deleting the file must release all three blocks
    assert(
        multiBlockFilesystem.deleteFile(
            "/Root/Storage/large.txt"));

    assert(multiBlockFilesystem.usedBlockCount() == 0);
    assert(multiBlockFilesystem.freeBlockCount() == 10);

    std::cout << "Multi-block file storage test passed." << std::endl;

    // One-block in-place update and authoritative block reads
    FileSystem tinyDisk(1);

    FileNode *tinyFile = tinyDisk.createFile(
        "/Root", "note", ".txt", "hello");

    assert(tinyFile != nullptr);
    assert(tinyDisk.usedBlockCount() == 1);
    assert(tinyDisk.freeBlockCount() == 0);

    assert(tinyDisk.writeFileContent("/Root/note.txt", "WORLD"));
    assert(tinyDisk.usedBlockCount() == 1);

    std::string diskContent;

    assert(tinyDisk.readFileContent("/Root/note.txt", diskContent));
    assert(diskContent == "WORLD");
    assert(tinyFile->content == "WORLD");

    // Direct block edits must be visible through readFileContent
    tinyDisk.blockAt(0).data = "DIRECT";

    assert(tinyDisk.readFileContent("/Root/note.txt", diskContent));
    assert(diskContent == "DIRECT");
    assert(tinyFile->content == "DIRECT");

    // Empty content releases the block
    assert(tinyDisk.writeFileContent("/Root/note.txt", ""));
    assert(tinyFile->firstBlock == nullptr);
    assert(tinyFile->blockCount == 0);
    assert(tinyDisk.usedBlockCount() == 0);
    assert(tinyDisk.readFileContent("/Root/note.txt", diskContent));
    assert(diskContent.empty());

    // Fragmented disk: grow file A by relocating while file B stays intact
    FileSystem fragmentedFs(5);

    FileNode *fileA = fragmentedFs.createFile("/Root", "A", ".txt", "A");
    FileNode *fileB = fragmentedFs.createFile("/Root", "B", ".txt", "B");

    assert(fileA != nullptr);
    assert(fileB != nullptr);
    assert(fileA->firstBlock->blockId == 0);
    assert(fileB->firstBlock->blockId == 1);

    const std::string expanded(130, 'X');

    assert(fragmentedFs.writeFileContent("/Root/A.txt", expanded));
    assert(fileA->blockCount == 3);
    assert(fileA->firstBlock->blockId == 2);
    assert(fragmentedFs.usedBlockCount() == 4);
    assert(!fragmentedFs.blockAt(0).isUsed);
    assert(fragmentedFs.blockAt(1).data == "B");

    assert(fragmentedFs.readFileContent("/Root/A.txt", diskContent));
    assert(diskContent == expanded);
    assert(fragmentedFs.readFileContent("/Root/B.txt", diskContent));
    assert(diskContent == "B");

    // Timestamp metadata
    assert(fileA->createdAt > 0);
    assert(fileA->modifiedAt >= fileA->createdAt);
    const std::time_t createdBeforeWrite = fileA->createdAt;
    assert(fragmentedFs.writeFileContent("/Root/A.txt", "newer content"));
    assert(fileA->createdAt == createdBeforeWrite);
    assert(fileA->modifiedAt >= createdBeforeWrite);

    std::cout << "All FileSystem integration tests passed." << std::endl;

    return 0;
}
