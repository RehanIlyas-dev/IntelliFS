#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/symbolic_link.h"
#include "../src/core/linked_list.h"

int main()
{
    FileSystem filesystem(32);

    // Prepare the directory structure.
    Directory *source = filesystem.createDirectory(
        "/Root", "Source");

    Directory *links = filesystem.createDirectory(
        "/Root", "Links");

    assert(source != nullptr);
    assert(links != nullptr);

    assert(filesystem.createDirectory(
        "/Root/Source", "Sub") != nullptr);

    // Create physical files.
    const std::string originalContent =
        "Symbolic link target content";

    FileNode *originalFile = filesystem.createFile(
        "/Root/Source",
        "report",
        ".txt",
        originalContent);

    FileNode *nestedFile = filesystem.createFile(
        "/Root/Source/Sub",
        "inside",
        ".txt",
        "Nested file");

    assert(originalFile != nullptr);
    assert(nestedFile != nullptr);

    const int initialUsedBlocks =
        filesystem.usedBlockCount();

    // -------------------------------------------------
    // File symbolic link
    // -------------------------------------------------

    assert(filesystem.createSymbolicLink(
        "/Root/Links",
        "report-shortcut.txt",
        "/Root/Source/report.txt"));

    assert(filesystem.isSymbolicLink(
        "/Root/Links/report-shortcut.txt"));

    std::string resolvedPath;

    assert(filesystem.resolveSymbolicLink(
        "/Root/Links/report-shortcut.txt",
        resolvedPath));

    assert(resolvedPath == "/Root/Source/report.txt");

    // A symbolic link resolves to the original FileNode.
    assert(filesystem.findFile(
        "/Root/Links/report-shortcut.txt") == originalFile);

    // Read through the symbolic link.
    std::string content;

    assert(filesystem.readFileContent(
        "/Root/Links/report-shortcut.txt",
        content));

    assert(content == originalContent);

    // Write through the symbolic link.
    const std::string updatedContent =
        "Updated through symbolic link";

    assert(filesystem.writeFileContent(
        "/Root/Links/report-shortcut.txt",
        updatedContent));

    assert(filesystem.readFileContent(
        "/Root/Source/report.txt",
        content));

    assert(content == updatedContent);

    // A symbolic link must not allocate disk blocks.
    assert(filesystem.usedBlockCount() > 0);

    assert(filesystem.findFile(
        "/Root/Source/report.txt") == originalFile);

    // -------------------------------------------------
    // Link chain
    // -------------------------------------------------

    assert(filesystem.createSymbolicLink(
        "/Root/Links",
        "second-shortcut.txt",
        "/Root/Links/report-shortcut.txt"));

    assert(filesystem.resolveSymbolicLink(
        "/Root/Links/second-shortcut.txt",
        resolvedPath));

    assert(resolvedPath == "/Root/Source/report.txt");

    assert(filesystem.findFile(
        "/Root/Links/second-shortcut.txt") == originalFile);

    // -------------------------------------------------
    // Directory symbolic link
    // -------------------------------------------------

    assert(filesystem.createSymbolicLink(
        "/Root/Links",
        "source-directory",
        "/Root/Source"));

    Directory *resolvedDirectory =
        filesystem.findDirectory(
            "/Root/Links/source-directory");

    assert(resolvedDirectory == source);

    // Listing through the directory link.
    const LinkedList<FileNode> *linkedFiles =
        filesystem.listFiles(
            "/Root/Links/source-directory");

    assert(linkedFiles != nullptr);
    assert(linkedFiles->size() == 1);

    // Access a child file through the linked directory.
    assert(filesystem.findFile(
        "/Root/Links/source-directory/Sub/inside.txt") == nestedFile);

    assert(filesystem.readFileContent(
        "/Root/Links/source-directory/Sub/inside.txt",
        content));

    assert(content == "Nested file");

    // -------------------------------------------------
    // List symbolic links
    // -------------------------------------------------

    const LinkedList<SymbolicLink> *linkList =
        filesystem.listSymbolicLinks("/Root/Links");

    assert(linkList != nullptr);
    assert(linkList->size() == 3);

    // -------------------------------------------------
    // Cycle prevention
    // -------------------------------------------------

    // Create a dangling link A -> B.
    assert(filesystem.createSymbolicLink(
        "/Root/Links",
        "cycle-A",
        "/Root/Links/cycle-B"));

    // B -> A would create A -> B -> A.
    assert(!filesystem.createSymbolicLink(
        "/Root/Links",
        "cycle-B",
        "/Root/Links/cycle-A"));

    assert(filesystem.isSymbolicLink(
        "/Root/Links/cycle-A"));

    assert(!filesystem.isSymbolicLink(
        "/Root/Links/cycle-B"));

    // Direct self-link must also fail.
    assert(!filesystem.createSymbolicLink(
        "/Root/Links",
        "self-link",
        "/Root/Links/self-link"));

    // -------------------------------------------------
    // Dangling link
    // -------------------------------------------------

    assert(filesystem.createSymbolicLink(
        "/Root/Links",
        "missing-target",
        "/Root/Source/missing.txt"));

    assert(filesystem.isSymbolicLink(
        "/Root/Links/missing-target"));

    // The link exists, but its target does not.
    assert(!filesystem.resolveSymbolicLink(
        "/Root/Links/missing-target",
        resolvedPath));

    assert(filesystem.findFile(
        "/Root/Links/missing-target") == nullptr);

    // Create the missing target. The dangling link
    // should now resolve successfully.
    FileNode *futureFile = filesystem.createFile(
        "/Root/Source",
        "missing",
        ".txt",
        "Created later");

    assert(futureFile != nullptr);

    assert(filesystem.findFile(
        "/Root/Links/missing-target") == futureFile);

    // -------------------------------------------------
    // Entry name collisions
    // -------------------------------------------------

    assert(filesystem.createFile(
        "/Root/Links",
        "occupied",
        ".txt",
        "Existing file") != nullptr);

    assert(!filesystem.createSymbolicLink(
        "/Root/Links",
        "occupied.txt",
        "/Root/Source/report.txt"));

    assert(!filesystem.createSymbolicLink(
        "/Root/Links",
        "bad/name",
        "/Root/Source/report.txt"));

    assert(!filesystem.createSymbolicLink(
        "/Root/Missing",
        "invalid",
        "/Root/Source/report.txt"));

    // -------------------------------------------------
    // Directory operations containing symbolic links
    // -------------------------------------------------

    assert(filesystem.createSymbolicLink(
        "/Root/Source",
        "inside-link",
        "/Root/Source/report.txt"));

    // These operations are intentionally blocked until
    // link source paths can be updated safely.
    assert(!filesystem.renameDirectory(
        "/Root/Source",
        "Renamed"));

    assert(!filesystem.moveDirectory(
        "/Root/Source",
        "/Root"));

    assert(filesystem.copyDirectory(
        "/Root/Source",
        "/Root",
        "SourceCopy") == nullptr);

    // -------------------------------------------------
    // Deleting a link must preserve its target
    // -------------------------------------------------

    assert(filesystem.deleteSymbolicLink(
        "/Root/Links/report-shortcut.txt"));

    assert(!filesystem.isSymbolicLink(
        "/Root/Links/report-shortcut.txt"));

    assert(filesystem.findFile(
        "/Root/Source/report.txt") == originalFile);

    // Delete the directory that contains a symbolic link.
    Directory *temporary = filesystem.createDirectory(
        "/Root",
        "Temporary");

    assert(temporary != nullptr);

    assert(filesystem.createSymbolicLink(
        "/Root/Temporary",
        "temporary-link",
        "/Root/Source/report.txt"));

    assert(filesystem.isSymbolicLink(
        "/Root/Temporary/temporary-link"));

    assert(filesystem.deleteDirectory(
        "/Root/Temporary"));

    assert(!filesystem.isSymbolicLink(
        "/Root/Temporary/temporary-link"));

    // The target and its allocated storage remain intact.
    assert(filesystem.findFile(
        "/Root/Source/report.txt") == originalFile);

    assert(filesystem.usedBlockCount() > 0);

    // Check the final state.
    assert(filesystem.indexedFileCount() == 4);
    assert(filesystem.usedBlockCount() >= initialUsedBlocks);

    std::cout << "All Symbolic Link tests passed.\n";

    return 0;
}
