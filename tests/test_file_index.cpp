#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

#include "../src/filesystem/file_index.h"

int main()
{
    FileIndex index;

    // Test A: Initial state
    assert(index.isEmpty());
    assert(index.size() == 0);
    assert(!index.contains("/Root/Documents/report.txt"));

    // Test B: Create two FileNode objects
    FileNode documentFile;
    documentFile.name = "report.txt";
    documentFile.extension = ".txt";
    documentFile.content = "Document report";

    FileNode workFile;
    workFile.name = "report.txt";
    workFile.extension = ".txt";
    workFile.content = "Work report";

    // Add files with identical names but different paths
    assert(index.add("/Root/Documents/report.txt", &documentFile));
    assert(index.add("/Root/Work/report.txt", &workFile));

    assert(index.size() == 2);
    assert(!index.isEmpty());

    // Test C: Find files
    FileNode *foundDocument = index.find("/Root/Documents/report.txt");

    FileNode *foundWork = index.find("/Root/Work/report.txt");

    assert(foundDocument == &documentFile);
    assert(foundWork == &workFile);

    assert(foundDocument->content == "Document report");
    assert(foundWork->content == "Work report");

    // Test missing path
    assert(index.find("/Root/Missing/file.txt") == nullptr);

    // Test D: Duplicate path
    FileNode replacementFile;
    replacementFile.name = "replacement.txt";

    assert(!index.add("/Root/Documents/report.txt", &replacementFile));

    assert(index.size() == 2);

    // Original mapping must remain unchanged
    assert(index.find("/Root/Documents/report.txt") == &documentFile);

    // Test E: Invalid inputs
    bool emptyPathThrew = false;

    try
    {
        index.add("", &documentFile);
    }
    catch (const std::invalid_argument &)
    {
        emptyPathThrew = true;
    }

    assert(emptyPathThrew);

    bool nullPointerThrew = false;

    try
    {
        index.add("/Root/null.txt", nullptr);
    }
    catch (const std::invalid_argument &)
    {
        nullPointerThrew = true;
    }

    assert(nullPointerThrew);

    // Test F: Remove an entry
    assert(index.remove("/Root/Documents/report.txt"));

    assert(!index.contains("/Root/Documents/report.txt"));
    assert(index.contains("/Root/Work/report.txt"));
    assert(index.size() == 1);

    // Removing a nonexistent entry should fail
    assert(!index.remove("/Root/Documents/report.txt"));

    // Test G: Clear the index
    index.clear();

    assert(index.isEmpty());
    assert(index.size() == 0);

    // File objects must still exist after clearing the index
    assert(documentFile.name == "report.txt");
    assert(workFile.name == "report.txt");

    std::cout << "All FileIndex tests passed successfully.\n";

    return 0;
}
