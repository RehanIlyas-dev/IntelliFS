#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"
#include "../src/filesystem/directory.h"
#include "../src/core/linked_list.h"

int main()
{
    FileSystem filesystem(16);

    assert(filesystem.createDirectory("/Root", "Docs") != nullptr);
    assert(filesystem.createDirectory("/Root/Docs", "Sub") != nullptr);
    assert(filesystem.createDirectory("/Root/Docs", "Empty") != nullptr);
    assert(filesystem.createDirectory("/Root/Docs/Empty", "Nested") != nullptr);

    FileNode *fileA = filesystem.createFile("/Root/Docs", "a", ".txt", "hello a");
    FileNode *fileB = filesystem.createFile("/Root/Docs/Sub", "b", ".txt", "hello b");

    assert(fileA != nullptr);
    assert(fileB != nullptr);
    assert(filesystem.usedBlockCount() == 2);

    // Move one file into the bin. Blocks stay allocated.
    assert(filesystem.moveToRecycleBin("/Root/Docs/a.txt"));
    assert(filesystem.findFile("/Root/Docs/a.txt") == nullptr);
    assert(filesystem.findFile("/RecycleBin/Root/Docs/a.txt") == nullptr);
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 1);
    assert(filesystem.recycleBinEntryCount() == 1);
    assert(filesystem.recycleBinRoot() != nullptr);
    assert(filesystem.recycleBinRoot()->name == "RecycleBin");

    // Restore must fail when the original path is occupied.
    FileNode *replacement = filesystem.createFile("/Root/Docs", "a", ".txt", "replacement");
    assert(replacement != nullptr);
    assert(!filesystem.restoreFromRecycleBin("/RecycleBin/Root/Docs/a.txt"));

    std::string content;
    assert(filesystem.readFileContent("/Root/Docs/a.txt", content));
    assert(content == "replacement");
    assert(filesystem.recycleBinEntryCount() == 1);

    // Free the replacement, then restore the original.
    assert(filesystem.deleteFile("/Root/Docs/a.txt"));
    assert(filesystem.restoreFromRecycleBin("/RecycleBin/Root/Docs/a.txt"));
    assert(filesystem.findFile("/Root/Docs/a.txt") == fileA);
    assert(filesystem.readFileContent("/Root/Docs/a.txt", content));
    assert(content == "hello a");
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 2);
    assert(filesystem.recycleBinEntryCount() == 0);

    // Move a whole directory subtree into the bin.
    assert(filesystem.moveToRecycleBin("/Root/Docs"));
    assert(filesystem.findDirectory("/Root/Docs") == nullptr);
    assert(filesystem.findFile("/Root/Docs/a.txt") == nullptr);
    assert(filesystem.findFile("/Root/Docs/Sub/b.txt") == nullptr);
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 0);
    assert(filesystem.recycleBinEntryCount() == 2);

    // Restore the directory and its hierarchy.
    assert(filesystem.restoreFromRecycleBin("/RecycleBin/Root/Docs"));
    assert(filesystem.findDirectory("/Root/Docs") != nullptr);
    assert(filesystem.findDirectory("/Root/Docs/Sub") != nullptr);
    assert(filesystem.findDirectory("/Root/Docs/Empty") != nullptr);
    assert(filesystem.findDirectory("/Root/Docs/Empty/Nested") != nullptr);
    assert(filesystem.findFile("/Root/Docs/a.txt") == fileA);
    assert(filesystem.findFile("/Root/Docs/Sub/b.txt") == fileB);
    assert(filesystem.readFileContent("/Root/Docs/Sub/b.txt", content));
    assert(content == "hello b");
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.indexedFileCount() == 2);
    assert(filesystem.recycleBinEntryCount() == 0);

    // Permanent delete of one file releases only its blocks.
    assert(filesystem.moveToRecycleBin("/Root/Docs/a.txt"));
    assert(filesystem.usedBlockCount() == 2);
    assert(filesystem.permanentlyDeleteFromRecycleBin("/RecycleBin/Root/Docs/a.txt"));
    assert(filesystem.usedBlockCount() == 1);
    assert(filesystem.recycleBinEntryCount() == 0);
    assert(filesystem.recycleBinRoot()->firstChild == nullptr);
    assert(!filesystem.permanentlyDeleteFromRecycleBin("/RecycleBin/Root/Docs/a.txt"));

    // Emptying the bin releases the remaining blocks.
    assert(filesystem.moveToRecycleBin("/Root/Docs"));
    assert(filesystem.usedBlockCount() == 1);
    assert(filesystem.emptyRecycleBin());
    assert(filesystem.usedBlockCount() == 0);
    assert(filesystem.indexedFileCount() == 0);
    assert(filesystem.recycleBinEntryCount() == 0);

    // A directory tree containing only empty folders must be restorable.
    FileSystem emptyDirectoryFilesystem(8);
    assert(emptyDirectoryFilesystem.createDirectory("/Root", "EmptyOnly") != nullptr);
    assert(emptyDirectoryFilesystem.createDirectory("/Root/EmptyOnly", "Nested") != nullptr);
    assert(emptyDirectoryFilesystem.moveToRecycleBin("/Root/EmptyOnly"));
    assert(emptyDirectoryFilesystem.findDirectory("/Root/EmptyOnly") == nullptr);
    assert(emptyDirectoryFilesystem.recycleBinEntryCount() == 0);
    assert(emptyDirectoryFilesystem.restoreFromRecycleBin("/RecycleBin/Root/EmptyOnly"));
    assert(emptyDirectoryFilesystem.findDirectory("/Root/EmptyOnly") != nullptr);
    assert(emptyDirectoryFilesystem.findDirectory("/Root/EmptyOnly/Nested") != nullptr);
    assert(emptyDirectoryFilesystem.recycleBinRoot()->firstChild == nullptr);

    // Permanent deletion must remove a directory-only subtree too.
    assert(emptyDirectoryFilesystem.moveToRecycleBin("/Root/EmptyOnly"));
    assert(emptyDirectoryFilesystem.permanentlyDeleteFromRecycleBin(
        "/RecycleBin/Root/EmptyOnly"));
    assert(emptyDirectoryFilesystem.recycleBinEntryCount() == 0);
    assert(emptyDirectoryFilesystem.emptyRecycleBin());
    assert(emptyDirectoryFilesystem.recycleBinRoot()->firstChild == nullptr);

    // A bin path collision must be rejected.
    FileSystem collisionFilesystem(8);
    assert(collisionFilesystem.createDirectory("/Root", "Docs") != nullptr);
    assert(collisionFilesystem.createFile("/Root/Docs", "a", ".txt", "first") != nullptr);
    assert(collisionFilesystem.moveToRecycleBin("/Root/Docs/a.txt"));
    assert(collisionFilesystem.createFile("/Root/Docs", "a", ".txt", "second") != nullptr);
    assert(!collisionFilesystem.moveToRecycleBin("/Root/Docs/a.txt"));
    assert(collisionFilesystem.recycleBinEntryCount() == 1);
    assert(collisionFilesystem.indexedFileCount() == 1);
    assert(collisionFilesystem.usedBlockCount() == 2);

    // Restoring on a full disk works without allocating new blocks.
    FileSystem tightFilesystem(1);
    FileNode *onlyFile = tightFilesystem.createFile("/Root", "only", ".txt", "single block");
    assert(onlyFile != nullptr);
    assert(tightFilesystem.freeBlockCount() == 0);
    assert(tightFilesystem.moveToRecycleBin("/Root/only.txt"));
    assert(tightFilesystem.usedBlockCount() == 1);
    assert(tightFilesystem.freeBlockCount() == 0);
    assert(tightFilesystem.restoreFromRecycleBin("/RecycleBin/Root/only.txt"));
    assert(tightFilesystem.findFile("/Root/only.txt") == onlyFile);
    assert(tightFilesystem.usedBlockCount() == 1);

    // A directory containing a symbolic link cannot be moved into the bin.
    assert(tightFilesystem.createSymbolicLink("/Root", "only-link", "/Root/only.txt"));
    assert(!tightFilesystem.moveToRecycleBin("/Root"));
    assert(tightFilesystem.findDirectory("/Root") != nullptr);

    // Invalid paths are rejected.
    assert(!tightFilesystem.moveToRecycleBin(""));
    assert(!tightFilesystem.moveToRecycleBin("/"));
    assert(!tightFilesystem.restoreFromRecycleBin(""));
    assert(!tightFilesystem.restoreFromRecycleBin("/RecycleBin"));
    assert(!tightFilesystem.permanentlyDeleteFromRecycleBin("/RecycleBin"));
    assert(tightFilesystem.emptyRecycleBin());

    std::cout << "All Recycle Bin tests passed.\n";

    return 0;
}
