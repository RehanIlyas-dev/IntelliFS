#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(32);

    // Create initial directories
    Directory *source =
        filesystem.createDirectory("/Root", "Source");

    Directory *destination =
        filesystem.createDirectory("/Root", "Destination");

    assert(source != nullptr);
    assert(destination != nullptr);

    Directory *bundle =
        filesystem.createDirectory("/Root/Source", "Bundle");

    Directory *nested =
        filesystem.createDirectory("/Root/Source/Bundle", "Nested");

    Directory *empty =
        filesystem.createDirectory("/Root/Source", "Empty");

    assert(bundle != nullptr);
    assert(nested != nullptr);
    assert(empty != nullptr);

    // Create files for the file-move test
    const std::string movableContent(100, 'M');

    FileNode *movableFile = filesystem.createFile(
        "/Root/Source",
        "notes",
        ".txt",
        movableContent);

    assert(movableFile != nullptr);
    assert(movableFile->blockCount == 2);

    Block *originalBlocks = movableFile->firstBlock;
    const int originalUsedBlocks = filesystem.usedBlockCount();

    // Test a destination file collision
    FileNode *collisionFile = filesystem.createFile(
        "/Root/Destination",
        "notes",
        ".txt",
        "Existing destination file.");

    assert(collisionFile != nullptr);

    assert(
        !filesystem.moveFile(
            "/Root/Source/notes.txt",
            "/Root/Destination"));

    // Source must remain unchanged after a collision
    assert(
        filesystem.findFile("/Root/Source/notes.txt") == movableFile);

    assert(
        filesystem.findFile("/Root/Destination/notes.txt") == collisionFile);

    assert(
        filesystem.deleteFile("/Root/Destination/notes.txt"));

    // Move the file successfully
    assert(
        filesystem.moveFile(
            "Root//Source/notes.txt",
            "Root//Destination/"));

    // The original FileNode address must be preserved
    assert(
        filesystem.findFile("/Root/Destination/notes.txt") == movableFile);

    assert(
        filesystem.findFile("/Root/Source/notes.txt") == nullptr);

    assert(movableFile->content == movableContent);
    assert(movableFile->firstBlock == originalBlocks);
    assert(movableFile->blockCount == 2);

    // Moving into the same directory is a no-op
    assert(
        filesystem.moveFile(
            "/Root/Destination/notes.txt",
            "/Root/Destination"));

    assert(
        filesystem.findFile("/Root/Destination/notes.txt") == movableFile);

    // Invalid file moves
    assert(
        !filesystem.moveFile(
            "/Root/Source/missing.txt",
            "/Root/Destination"));

    assert(
        !filesystem.moveFile(
            "/Root/Destination/notes.txt",
            "/Root/Missing"));

    // Create files inside the directory subtree
    FileNode *bundleFile = filesystem.createFile(
        "/Root/Source/Bundle",
        "data",
        ".txt",
        "Bundle data.");

    FileNode *nestedFile = filesystem.createFile(
        "/Root/Source/Bundle/Nested",
        "helper",
        ".cpp",
        "void helper() {}");

    assert(bundleFile != nullptr);
    assert(nestedFile != nullptr);

    Block *bundleBlocks = bundleFile->firstBlock;
    Block *nestedBlocks = nestedFile->firstBlock;

    const int blocksBeforeDirectoryMove =
        filesystem.usedBlockCount();

    const int indexCountBeforeDirectoryMove =
        filesystem.indexedFileCount();

    // Create a directory-name collision
    Directory *collisionDirectory =
        filesystem.createDirectory(
            "/Root/Destination",
            "Bundle");

    assert(collisionDirectory != nullptr);

    assert(
        !filesystem.moveDirectory(
            "/Root/Source/Bundle",
            "/Root/Destination"));

    assert(
        filesystem.findDirectory("/Root/Source/Bundle") == bundle);

    // Remove the collision and perform the move
    assert(
        filesystem.deleteDirectory(
            "/Root/Destination/Bundle"));

    assert(
        filesystem.moveDirectory(
            "/Root/Source/Bundle",
            "/Root/Destination"));

    // Directory object identity must be preserved
    assert(
        filesystem.findDirectory("/Root/Destination/Bundle") == bundle);

    assert(
        filesystem.findDirectory(
            "/Root/Destination/Bundle/Nested") == nested);

    assert(
        filesystem.findDirectory("/Root/Source/Bundle") == nullptr);

    // File object identity must also be preserved
    assert(
        filesystem.findFile(
            "/Root/Destination/Bundle/data.txt") == bundleFile);

    assert(
        filesystem.findFile(
            "/Root/Destination/Bundle/Nested/helper.cpp") == nestedFile);

    assert(
        filesystem.findFile(
            "/Root/Source/Bundle/data.txt") == nullptr);

    assert(
        filesystem.findFile(
            "/Root/Source/Bundle/Nested/helper.cpp") == nullptr);

    // Verify that blocks were not reallocated or released
    assert(bundleFile->firstBlock == bundleBlocks);
    assert(nestedFile->firstBlock == nestedBlocks);

    assert(
        filesystem.usedBlockCount() == blocksBeforeDirectoryMove);

    assert(
        filesystem.indexedFileCount() == indexCountBeforeDirectoryMove);

    // Reject moving a directory into its descendant
    assert(
        !filesystem.moveDirectory(
            "/Root/Destination/Bundle",
            "/Root/Destination/Bundle/Nested"));

    // Reject moving the root
    assert(
        !filesystem.moveDirectory(
            "/Root",
            "/Root/Destination"));

    // Reject missing source and destination
    assert(
        !filesystem.moveDirectory(
            "/Root/Missing",
            "/Root/Destination"));

    assert(
        !filesystem.moveDirectory(
            "/Root/Destination/Bundle",
            "/Root/Missing"));

    // Same-parent move must be a no-op
    assert(
        filesystem.moveDirectory(
            "/Root/Destination/Bundle",
            "/Root/Destination"));

    assert(
        filesystem.findDirectory(
            "/Root/Destination/Bundle") == bundle);

    // Move an empty directory
    assert(
        filesystem.moveDirectory(
            "/Root/Source/Empty",
            "/Root/Destination"));

    assert(
        filesystem.findDirectory(
            "/Root/Destination/Empty") == empty);

    assert(
        filesystem.findDirectory("/Root/Source/Empty") == nullptr);

    // Test index inconsistency: the move must fail before tree mutation
    Directory *corrupt =
        filesystem.createDirectory("/Root/Source", "Corrupt");

    assert(corrupt != nullptr);

    FileNode *firstCorruptFile = filesystem.createFile(
        "/Root/Source/Corrupt",
        "first",
        ".txt",
        "First.");

    FileNode *secondCorruptFile = filesystem.createFile(
        "/Root/Source/Corrupt",
        "second",
        ".txt",
        "Second.");

    assert(firstCorruptFile != nullptr);
    assert(secondCorruptFile != nullptr);

    assert(
        filesystem.removeFileIndex(
            "/Root/Source/Corrupt/first.txt"));

    const int indexCountBeforeFailedMove =
        filesystem.indexedFileCount();

    assert(
        !filesystem.moveDirectory(
            "/Root/Source/Corrupt",
            "/Root/Destination"));

    // The directory must remain at its original location
    assert(
        filesystem.findDirectory("/Root/Source/Corrupt") == corrupt);

    assert(
        filesystem.findDirectory(
            "/Root/Destination/Corrupt") == nullptr);

    // The other file's index entry must remain unchanged
    assert(
        filesystem.findFile(
            "/Root/Source/Corrupt/second.txt") == secondCorruptFile);

    assert(
        filesystem.indexedFileCount() == indexCountBeforeFailedMove);

    // Restore the deliberately removed test index entry
    assert(
        filesystem.indexFile(
            "/Root/Source/Corrupt/first.txt",
            firstCorruptFile));

    // Final disk accounting
    assert(filesystem.usedBlockCount() >= originalUsedBlocks);
    assert(filesystem.freeBlockCount() + filesystem.usedBlockCount() == filesystem.diskCapacity());

    std::cout << "All FileSystem move tests passed." << std::endl;

    return 0;
}