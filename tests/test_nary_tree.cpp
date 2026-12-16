#include <iostream>
#include "../src/core/nary_tree.h"

using namespace std;

int main()
{
     NaryTree tree;
     Directory *root = tree.getRoot();

     cout << "Root:" << endl;
     cout << "Name: " << root->name << endl;
     cout << "Parent: " << (root->parent == nullptr ? "null" : "set") << endl;
     cout << "Files: " << (root->files == nullptr ? "null" : "set") << endl;

     cout << "\nCreating directories:" << endl;

     Directory *docs = tree.createDirectory(root, "Documents");
     Directory *downloads = tree.createDirectory(root, "Downloads");
     Directory *projects = tree.createDirectory(docs, "Projects");

     cout << "Root first child: " << root->firstChild->name << endl;
     cout << "Documents sibling: "
          << (docs->nextSibling == nullptr ? "none" : docs->nextSibling->name) << endl;
     cout << "Downloads sibling: "
          << (downloads->nextSibling == nullptr ? "none" : "set") << endl;
     cout << "Documents parent: " << docs->parent->name << endl;
     cout << "Projects parent: " << projects->parent->name << endl;

     cout << "\nFinding by name:" << endl;

     cout << "Projects found: "
          << (tree.findDirectory("Projects") == projects ? "yes" : "no") << endl;
     cout << "Missing found: "
          << (tree.findDirectory("Missing") == nullptr ? "no" : "yes") << endl;

     cout << "\nFinding by path:" << endl;

     cout << "\"/\": " << (tree.findPath("/") == root ? "root" : "wrong") << endl;
     cout << "\"\": " << (tree.findPath("") == root ? "root" : "wrong") << endl;
     cout << "\"/Root/Documents/Projects\": "
          << (tree.findPath("/Root/Documents/Projects") == projects ? "found" : "missing") << endl;
     cout << "\"/Root/Missing\": "
          << (tree.findPath("/Root/Missing") == nullptr ? "missing" : "wrong") << endl;

     cout << "\nTree before deletion:" << endl;
     tree.displayTree();

     cout << "\nDeleting paths:" << endl;

     cout << "/Root/Downloads: "
          << (tree.deleteDirectory("/Root/Downloads") ? "deleted" : "failed") << endl;
     cout << "/Root/Downloads again: "
          << (tree.deleteDirectory("/Root/Downloads") ? "deleted" : "failed") << endl;
     cout << "/: " << (tree.deleteDirectory("/") ? "deleted" : "refused") << endl;
     cout << "/Root/Missing: "
          << (tree.deleteDirectory("/Root/Missing") ? "deleted" : "failed") << endl;
     cout << "/Root/Documents: "
          << (tree.deleteDirectory("/Root/Documents") ? "deleted" : "failed") << endl;

     cout << "Projects still found: "
          << (tree.findDirectory("Projects") == nullptr ? "no" : "yes") << endl;
     cout << "Root first child: "
          << (root->firstChild == nullptr ? "none" : root->firstChild->name) << endl;

     cout << "\nTree after deletion:" << endl;
     tree.displayTree();

     return 0;
}
