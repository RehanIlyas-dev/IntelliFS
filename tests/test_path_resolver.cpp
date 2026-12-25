#include <cassert>
#include <iostream>
#include <string>

#include "../src/core/nary_tree.h"
#include "../src/filesystem/path_resolver.h"

int main()
{
    // Create the directory hierarchy
    NaryTree tree;

    Directory *root = tree.getRoot();

    Directory *documents =
        tree.createDirectory(root, "Documents");

    Directory *downloads =
        tree.createDirectory(root, "Downloads");

    Directory *projects =
        tree.createDirectory(documents, "Projects");

    // Verify that the test hierarchy was created
    assert(documents != nullptr);
    assert(downloads != nullptr);
    assert(projects != nullptr);

    PathResolver resolver;

    // Test absolute directory paths
    assert(resolver.resolveDirectory(root, root, "/") == root);

    assert(
        resolver.resolveDirectory(
            root, root, "/Root/Documents") == documents);

    assert(
        resolver.resolveDirectory(
            root, root, "/Documents") == documents);

    assert(
        resolver.resolveDirectory(
            root, root, "Root/Documents") == documents);

    assert(
        resolver.resolveDirectory(
            root, root, "/Root//Documents/") == documents);

    assert(
        resolver.resolveDirectory(
            root, root, "/Root/Missing") == nullptr);

    // Test relative directory paths
    assert(
        resolver.resolveDirectory(
            root, documents, "Projects") == projects);

    assert(
        resolver.resolveDirectory(
            root, documents, "./Projects") == projects);

    assert(
        resolver.resolveDirectory(
            root, documents, "../Downloads") == downloads);

    assert(
        resolver.resolveDirectory(
            root, documents, "../../../../") == root);

    assert(
        resolver.resolveDirectory(
            root, documents, "") == nullptr);

    // Test canonical absolute paths
    assert(resolver.canonicalPath(root) == "/Root");

    assert(
        resolver.canonicalPath(documents) == "/Root/Documents");

    assert(
        resolver.canonicalPath(projects) == "/Root/Documents/Projects");

    assert(resolver.canonicalPath(nullptr) == "");

    // Test resolving parent directory and final name
    Directory *parent = nullptr;
    std::string entryName;

    assert(resolver.resolveParent(root, documents, "report.txt", parent, entryName));

    assert(parent == documents);
    assert(entryName == "report.txt");

    assert(resolver.resolveParent(root, documents, "../Downloads/report.txt", parent, entryName));

    assert(parent == downloads);
    assert(entryName == "report.txt");

    assert(resolver.resolveParent(root, root, "/Root/Documents/report.txt", parent, entryName));

    assert(parent == documents);
    assert(entryName == "report.txt");

    // Test invalid parent resolution
    assert(!resolver.resolveParent(root, documents, "", parent, entryName));

    assert(resolver.resolveParent(root, documents, "/", parent, entryName));

    assert(!resolver.resolveParent(root, documents, ".", parent, entryName));

    assert(!resolver.resolveParent(root, documents, "..", parent, entryName));

    std::cout << "All PathResolver tests passed." << std::endl;

    return 0;
}
