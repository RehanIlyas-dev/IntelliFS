#include <cassert>
#include <iostream>
#include <string>
#include <vector>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/file_node.h"

int main()
{
    FileSystem filesystem(32);

    // Create a directory hierarchy
    Directory *alpha = filesystem.createDirectory("/Root", "Alpha");

    Directory *beta = filesystem.createDirectory("/Root", "Beta");

    assert(alpha != nullptr);
    assert(beta != nullptr);

    Directory *child = filesystem.createDirectory("/Root/Alpha", "Child");

    assert(child != nullptr);

    // Create files in the root directory
    FileNode *rootReadme = filesystem.createFile(
        "/Root",
        "README",
        ".md",
        "Root readme.");

    FileNode *rootNotes = filesystem.createFile(
        "/Root",
        "root_notes",
        ".TXT",
        "Root notes.");

    // Create files in Alpha
    FileNode *alphaReadme = filesystem.createFile(
        "/Root/Alpha",
        "reader",
        ".txt",
        "Alpha reader.");

    FileNode *alphaNotes = filesystem.createFile(
        "/Root/Alpha",
        "alpha_notes",
        ".txt",
        "Alpha notes.");

    // Create files in Beta
    FileNode *betaReadme = filesystem.createFile(
        "/Root/Beta",
        "readme_backup",
        ".md",
        "Beta backup.");

    FileNode *betaNotes = filesystem.createFile(
        "/Root/Beta",
        "beta_notes",
        ".txt",
        "Beta notes.");

    // Create files in the nested directory
    FileNode *childReadme = filesystem.createFile(
        "/Root/Alpha/Child",
        "READMEdeep",
        ".cpp",
        "Nested file.");

    FileNode *childNotes = filesystem.createFile(
        "/Root/Alpha/Child",
        "deep_notes",
        ".txt",
        "Deep notes.");

    assert(rootReadme != nullptr);
    assert(rootNotes != nullptr);
    assert(alphaReadme != nullptr);
    assert(alphaNotes != nullptr);
    assert(betaReadme != nullptr);
    assert(betaNotes != nullptr);
    assert(childReadme != nullptr);
    assert(childNotes != nullptr);

    // Test BFS search by name
    const std::vector<FileSearchResult> nameResults =
        filesystem.searchByName("read");

    assert(nameResults.size() == 4);

    assert(nameResults[0].fullPath == "/Root/README.md");
    assert(nameResults[0].file == rootReadme);

    assert(nameResults[1].fullPath == "/Root/Alpha/reader.txt");
    assert(nameResults[1].file == alphaReadme);

    assert(nameResults[2].fullPath == "/Root/Beta/readme_backup.md");
    assert(nameResults[2].file == betaReadme);

    assert(
        nameResults[3].fullPath == "/Root/Alpha/Child/READMEdeep.cpp");

    assert(nameResults[3].file == childReadme);

    // Test case-insensitive matching
    assert(filesystem.searchByName("README").size() == 3);
    assert(filesystem.searchByName("READER").size() == 1);

    // Empty query must return no results
    assert(filesystem.searchByName("").empty());

    // Name search must not search file extensions
    assert(filesystem.searchByName("txt").empty());

    // Test BFS search by extension with a leading dot
    const std::vector<FileSearchResult> extensionResults =
        filesystem.searchByExtension(".TXT");

    assert(extensionResults.size() == 5);

    assert(extensionResults[0].fullPath == "/Root/root_notes.TXT");
    assert(extensionResults[0].file == rootNotes);

    assert(extensionResults[1].fullPath == "/Root/Alpha/reader.txt");
    assert(extensionResults[1].file == alphaReadme);

    assert(
        extensionResults[2].fullPath == "/Root/Alpha/alpha_notes.txt");

    assert(extensionResults[2].file == alphaNotes);

    assert(
        extensionResults[3].fullPath == "/Root/Beta/beta_notes.txt");

    assert(extensionResults[3].file == betaNotes);

    assert(
        extensionResults[4].fullPath == "/Root/Alpha/Child/deep_notes.txt");

    assert(extensionResults[4].file == childNotes);

    // Extension search must also work without a leading dot
    assert(filesystem.searchByExtension("txt").size() == 5);
    assert(filesystem.searchByExtension(".Md").size() == 2);
    assert(filesystem.searchByExtension("CPP").size() == 1);

    // Empty extension must return no results
    assert(filesystem.searchByExtension("").empty());
    assert(filesystem.searchByExtension(".").empty());

    // Test recursive listing of Alpha and its descendants
    const std::vector<FileSearchResult> alphaFiles =
        filesystem.listFilesRecursive("/Root/Alpha");

    assert(alphaFiles.size() == 4);

    // DFS visits Alpha before its Child directory
    assert(
        alphaFiles[0].fullPath == "/Root/Alpha/reader.txt");

    assert(
        alphaFiles[1].fullPath == "/Root/Alpha/alpha_notes.txt");

    assert(
        alphaFiles[2].fullPath == "/Root/Alpha/Child/READMEdeep.cpp");

    assert(
        alphaFiles[3].fullPath == "/Root/Alpha/Child/deep_notes.txt");

    // Test recursive listing from the root
    const std::vector<FileSearchResult> allFiles =
        filesystem.listFilesRecursive("/");

    assert(allFiles.size() == 8);

    // Invalid directory must return an empty vector
    assert(
        filesystem.listFilesRecursive("/Root/Missing").empty());

    // Test that stale index entries are ignored
    assert(
        filesystem.removeFileIndex(
            "/Root/Beta/beta_notes.txt"));

    assert(filesystem.searchByExtension(".txt").size() == 4);
    assert(filesystem.listFilesRecursive("/Root").size() == 7);

    // Restore the index entry
    assert(
        filesystem.indexFile(
            "/Root/Beta/beta_notes.txt",
            betaNotes));

    assert(filesystem.searchByExtension(".txt").size() == 5);
    assert(filesystem.listFilesRecursive("/Root").size() == 8);

    // Search must continue to work after directory movement
    assert(
        filesystem.moveDirectory(
            "/Root/Beta",
            "/Root/Alpha"));

    const std::vector<FileSearchResult> movedResults =
        filesystem.searchByName("readme");

    assert(movedResults.size() == 3);

    assert(
        filesystem.findFile(
            "/Root/Alpha/Beta/readme_backup.md") == betaReadme);

    assert(
        filesystem.findFile(
            "/Root/Alpha/Beta/beta_notes.txt") == betaNotes);

    std::cout << "All FileSystem search tests passed." << std::endl;

    return 0;
}