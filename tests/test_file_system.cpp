#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/block.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/file_node.h"

int main()
{
    // Create files before FileSystem so they outlive its index
    FileNode documentFile;
    documentFile.name = "report.txt";
    documentFile.extension = ".txt";
    documentFile.content = "Document report";

    FileNode workFile;
    workFile.name = "report.txt";
    workFile.extension = ".txt";
    workFile.content = "Work report";

    // Test that FileSystem cannot be copied
    static_assert(
        !std::is_copy_constructible_v<FileSystem>,
        "FileSystem must not be copyable");

    // Initialize FileSystem with 16 disk blocks
    FileSystem filesystem(16);

    // Test root directory
    Directory *root = filesystem.rootDirectory();

    assert(root != nullptr);
    assert(root->name == "Root");
    assert(root->parent == nullptr);

    // Test initial disk state
    assert(filesystem.diskCapacity() == 16);
    assert(filesystem.usedBlockCount() == 0);
    assert(filesystem.freeBlockCount() == 16);

    // Test block access
    Block &block = filesystem.blockAt(3);

    block.isUsed = true;
    block.data = "IntelliFS block";

    assert(filesystem.blockAt(3).isUsed);
    assert(filesystem.blockAt(3).data == "IntelliFS block");

    assert(filesystem.usedBlockCount() == 1);
    assert(filesystem.freeBlockCount() == 15);

    // Test const access
    const FileSystem &constFilesystem = filesystem;

    const Directory *constRoot = constFilesystem.rootDirectory();
    const Block &constBlock = constFilesystem.blockAt(3);

    assert(constRoot->name == "Root");
    assert(constBlock.data == "IntelliFS block");

    // Test Hash Map integration through FileIndex
    assert(filesystem.indexFile("/Root/Documents/report.txt", &documentFile));

    assert(filesystem.indexFile("/Root/Work/report.txt", &workFile));

    assert(filesystem.indexedFileCount() == 2);

    // Test file lookup
    assert(filesystem.findFile("/Root/Documents/report.txt") == &documentFile);

    assert(filesystem.findFile("/Root/Work/report.txt") == &workFile);

    assert(filesystem.findFile("/Root/Missing/file.txt") == nullptr);

    // Test duplicate path protection
    FileNode replacementFile;

    assert(!filesystem.indexFile("/Root/Documents/report.txt", &replacementFile));

    assert(filesystem.indexedFileCount() == 2);

    assert(filesystem.findFile("/Root/Documents/report.txt") == &documentFile);

    // Test const file lookup
    const FileNode *constFile = constFilesystem.findFile("/Root/Documents/report.txt");

    assert(constFile == &documentFile);
    assert(constFile->content == "Document report");

    // Test removing an index entry
    assert(filesystem.removeFileIndex("/Root/Documents/report.txt"));

    assert(filesystem.findFile("/Root/Documents/report.txt") == nullptr);

    assert(filesystem.findFile("/Root/Work/report.txt") == &workFile);

    assert(filesystem.indexedFileCount() == 1);

    // FileNode must still exist after removing its index
    assert(documentFile.name == "report.txt");

    // Test invalid path
    bool invalidPathThrew = false;

    try
    {
        filesystem.indexFile("", &documentFile);
    }
    catch (const std::invalid_argument &)
    {
        invalidPathThrew = true;
    }

    assert(invalidPathThrew);

    // Test null FileNode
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

    // Test invalid disk block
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

    std::cout << "All FileSystem integration tests passed.\n";

    return 0;
}
