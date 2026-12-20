#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"
#include "../src/core/linked_list.h"

int main()
{
    FileSystem filesystem(8);

    // Create source and destination directories
    assert(filesystem.createDirectory("/Root", "Source") != nullptr);
    assert(filesystem.createDirectory("/Root", "Backup") != nullptr);
    assert(filesystem.createDirectory("/Root", "Default") != nullptr);

    // Create an original file requiring two blocks
    const std::string content(100, 'A');

    FileNode *original = filesystem.createFile(
        "/Root/Source",
        "notes",
        ".txt",
        content);

    assert(original != nullptr);
    assert(original->blockCount == 2);
    assert(filesystem.usedBlockCount() == 2);

    // Copy the file with a new name
    FileNode *backup = filesystem.copyFile(
        "Root//Source/notes.txt",
        "Root//Backup/",
        "notes_copy");

    assert(backup != nullptr);
    assert(backup != original);

    assert(backup->name == "notes_copy");
    assert(backup->extension == ".txt");
    assert(backup->content == content);
    assert(backup->size == original->size);

    // The copy must have separate disk allocation
    assert(backup->firstBlock != nullptr);
    assert(original->firstBlock != nullptr);
    assert(backup->firstBlock != original->firstBlock);
    assert(backup->blockCount == original->blockCount);

    // Both files must remain independently searchable
    assert(
        filesystem.findFile("/Root/Source/notes.txt") == original);

    assert(
        filesystem.findFile("/Root/Backup/notes_copy.txt") == backup);

    assert(filesystem.usedBlockCount() == 4);
    assert(filesystem.freeBlockCount() == 4);
    assert(filesystem.indexedFileCount() == 2);

    // Test duplicate destination
    assert(
        filesystem.copyFile(
            "/Root/Source/notes.txt",
            "/Root/Backup",
            "notes_copy") == nullptr);

    assert(filesystem.usedBlockCount() == 4);
    assert(filesystem.indexedFileCount() == 2);

    // Copy without specifying a new name
    FileNode *defaultCopy = filesystem.copyFile(
        "/Root/Source/notes.txt",
        "/Root/Default");

    assert(defaultCopy != nullptr);
    assert(defaultCopy != original);

    assert(defaultCopy->name == "notes");
    assert(defaultCopy->extension == ".txt");
    assert(defaultCopy->content == content);

    assert(
        filesystem.findFile("/Root/Default/notes.txt") == defaultCopy);

    assert(filesystem.usedBlockCount() == 6);

    // Copying into the same directory with the same name must fail
    assert(
        filesystem.copyFile(
            "/Root/Source/notes.txt",
            "/Root/Source") == nullptr);

    // Test empty-file copying
    FileNode *emptyOriginal = filesystem.createFile(
        "/Root/Source",
        "empty",
        ".txt",
        "");

    assert(emptyOriginal != nullptr);
    assert(emptyOriginal->size == 0);
    assert(emptyOriginal->blockCount == 0);

    FileNode *emptyCopy = filesystem.copyFile(
        "/Root/Source/empty.txt",
        "/Root/Backup");

    assert(emptyCopy != nullptr);
    assert(emptyCopy != emptyOriginal);
    assert(emptyCopy->content.empty());
    assert(emptyCopy->blockCount == 0);
    assert(emptyCopy->firstBlock == nullptr);

    assert(filesystem.usedBlockCount() == 6);

    // Test invalid requests
    assert(
        filesystem.copyFile(
            "/Root/Source/missing.txt",
            "/Root/Backup") == nullptr);

    assert(
        filesystem.copyFile(
            "/Root/Source/notes.txt",
            "/Root/Missing") == nullptr);

    assert(
        filesystem.copyFile(
            "/Root/Source/notes.txt",
            "/Root/Backup",
            "bad/name") == nullptr);

    assert(
        filesystem.copyFile(
            "/Root/Source/notes.txt",
            "/Root/Backup",
            "..") == nullptr);

    // Verify directory file counts
    assert(filesystem.listFiles("/Root/Source")->size() == 2);
    assert(filesystem.listFiles("/Root/Backup")->size() == 2);
    assert(filesystem.listFiles("/Root/Default")->size() == 1);

    // Verify final disk and index counts
    assert(filesystem.usedBlockCount() == 6);
    assert(filesystem.freeBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 5);

    // Test disk-full handling
    FileSystem fullFilesystem(2);

    assert(fullFilesystem.createDirectory("/Root", "Source") != nullptr);
    assert(fullFilesystem.createDirectory("/Root", "Backup") != nullptr);

    const std::string blockContent(64, 'B');

    FileNode *fullSource = fullFilesystem.createFile(
        "/Root/Source",
        "source",
        ".txt",
        blockContent);

    FileNode *filler = fullFilesystem.createFile(
        "/Root/Source",
        "filler",
        ".txt",
        blockContent);

    assert(fullSource != nullptr);
    assert(filler != nullptr);
    assert(fullFilesystem.usedBlockCount() == 2);

    // Copy should fail because there are no free blocks
    assert(
        fullFilesystem.copyFile(
            "/Root/Source/source.txt",
            "/Root/Backup") == nullptr);

    // Failed copy must not create an indexed file or consume blocks
    assert(fullFilesystem.usedBlockCount() == 2);
    assert(fullFilesystem.indexedFileCount() == 2);
    assert(fullFilesystem.listFiles("/Root/Backup")->size() == 0);

    assert(fullFilesystem.findFile("/Root/Source/source.txt") == fullSource);

    std::cout << "All FileSystem copy tests passed." << std::endl;

    return 0;
}