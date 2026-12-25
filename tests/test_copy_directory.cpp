#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(32);

    // Build the source directory structure
    Directory *projects =
        filesystem.createDirectory("/Root", "Projects");

    assert(projects != nullptr);

    Directory *source =
        filesystem.createDirectory("/Root/Projects", "Source");

    assert(source != nullptr);

    Directory *docs =
        filesystem.createDirectory("/Root/Projects", "Docs");

    assert(docs != nullptr);

    Directory *empty =
        filesystem.createDirectory("/Root/Projects", "Empty");

    assert(empty != nullptr);

    Directory *nested =
        filesystem.createDirectory("/Root/Projects/Source", "Nested");

    assert(nested != nullptr);

    // Create source files
    FileNode *readme = filesystem.createFile("/Root/Projects", "README", ".txt", "Project documentation.");

    FileNode *mainFile = filesystem.createFile(
        "/Root/Projects/Source",
        "main",
        ".cpp",
        "int main() { return 0; }");

    FileNode *guide = filesystem.createFile(
        "/Root/Projects/Docs",
        "guide",
        ".txt",
        "User guide.");

    FileNode *nestedFile = filesystem.createFile(
        "/Root/Projects/Source/Nested",
        "helper",
        ".cpp",
        "void helper() {}");

    assert(readme != nullptr);
    assert(mainFile != nullptr);
    assert(guide != nullptr);
    assert(nestedFile != nullptr);

    const int originalUsedBlocks = filesystem.usedBlockCount();

    // Copy the complete directory
    Directory *backup = filesystem.copyDirectory(
        "/Root/Projects",
        "/Root",
        "ProjectsBackup");

    assert(backup != nullptr);

    // Verify the copied directory hierarchy
    assert(
        filesystem.findDirectory("/Root/ProjectsBackup") == backup);

    assert(
        filesystem.findDirectory(
            "/Root/ProjectsBackup/Source") != nullptr);

    assert(
        filesystem.findDirectory(
            "/Root/ProjectsBackup/Docs") != nullptr);

    assert(
        filesystem.findDirectory(
            "/Root/ProjectsBackup/Empty") != nullptr);

    assert(
        filesystem.findDirectory(
            "/Root/ProjectsBackup/Source/Nested") != nullptr);

    // Verify copied files exist
    FileNode *copiedReadme =
        filesystem.findFile("/Root/ProjectsBackup/README.txt");

    FileNode *copiedMain =
        filesystem.findFile("/Root/ProjectsBackup/Source/main.cpp");

    FileNode *copiedGuide =
        filesystem.findFile("/Root/ProjectsBackup/Docs/guide.txt");

    FileNode *copiedNested =
        filesystem.findFile(
            "/Root/ProjectsBackup/Source/Nested/helper.cpp");

    assert(copiedReadme != nullptr);
    assert(copiedMain != nullptr);
    assert(copiedGuide != nullptr);
    assert(copiedNested != nullptr);

    // Verify separate FileNode objects
    assert(copiedReadme != readme);
    assert(copiedMain != mainFile);
    assert(copiedGuide != guide);
    assert(copiedNested != nestedFile);

    // Verify contents
    assert(copiedReadme->content == readme->content);
    assert(copiedMain->content == mainFile->content);
    assert(copiedGuide->content == guide->content);
    assert(copiedNested->content == nestedFile->content);

    // Verify separate disk allocations for non-empty files
    assert(copiedReadme->firstBlock != readme->firstBlock);
    assert(copiedMain->firstBlock != mainFile->firstBlock);
    assert(copiedGuide->firstBlock != guide->firstBlock);
    assert(copiedNested->firstBlock != nestedFile->firstBlock);

    assert(
        filesystem.usedBlockCount() == originalUsedBlocks * 2);

    assert(filesystem.indexedFileCount() == 8);

    // Verify the original directory remains unchanged
    assert(
        filesystem.findFile("/Root/Projects/README.txt") == readme);

    assert(
        filesystem.findFile(
            "/Root/Projects/Source/main.cpp") == mainFile);

    // Duplicate destination name must fail
    assert(
        filesystem.copyDirectory(
            "/Root/Projects",
            "/Root",
            "ProjectsBackup") == nullptr);

    // Cannot copy a directory into its own descendant
    assert(
        filesystem.copyDirectory(
            "/Root/Projects",
            "/Root/Projects/Source",
            "InvalidCopy") == nullptr);

    // Invalid requests
    assert(
        filesystem.copyDirectory(
            "/Root/Missing",
            "/Root",
            "Copy") == nullptr);

    assert(
        filesystem.copyDirectory(
            "/Root/Projects",
            "/Root/Missing",
            "Copy") == nullptr);

    assert(
        filesystem.copyDirectory(
            "/Root/Projects",
            "/Root",
            "") == nullptr);

    assert(
        filesystem.copyDirectory(
            "/Root/Projects",
            "/Root",
            "Bad/Name") == nullptr);

    // Ensure failed requests did not modify the filesystem
    assert(filesystem.usedBlockCount() == originalUsedBlocks * 2);
    assert(filesystem.indexedFileCount() == 8);

    // Test rollback when disk capacity is insufficient
    FileSystem limitedFilesystem(3);

    assert(
        limitedFilesystem.createDirectory(
            "/Root", "Source") != nullptr);

    assert(
        limitedFilesystem.createDirectory(
            "/Root", "Destination") != nullptr);

    FileNode *largeFile = limitedFilesystem.createFile(
        "/Root/Source",
        "large",
        ".txt",
        std::string(128, 'X'));

    assert(largeFile != nullptr);
    assert(limitedFilesystem.usedBlockCount() == 2);

    // The first copied file cannot be fully allocated
    assert(
        limitedFilesystem.copyDirectory(
            "/Root/Source",
            "/Root/Destination",
            "Backup") == nullptr);

    // The partial destination must have been removed
    assert(
        limitedFilesystem.findDirectory(
            "/Root/Destination/Backup") == nullptr);

    assert(limitedFilesystem.usedBlockCount() == 2);
    assert(limitedFilesystem.indexedFileCount() == 1);

    assert(
        limitedFilesystem.findFile(
            "/Root/Source/large.txt") == largeFile);

    std::cout << "All directory copy tests passed." << std::endl;

    return 0;
}