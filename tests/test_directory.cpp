#include <iostream>
#include "../src/filesystem/directory.h"

using namespace std;

int main()
{
     Directory root;

     cout << "New directory:" << endl;

     cout << "Name: '" << root.name << "'" << endl;
     cout << "Parent: " << (root.parent == nullptr ? "null" : "set") << endl;
     cout << "First child: " << (root.firstChild == nullptr ? "null" : "set") << endl;
     cout << "Next sibling: " << (root.nextSibling == nullptr ? "null" : "set") << endl;
     cout << "Files: " << (root.files == nullptr ? "null" : "set") << endl;

     Directory child;
     root.firstChild = &child;
     child.parent = &root;

     cout << "\nAfter linking a child:" << endl;

     cout << "Root first child is child: "
          << (root.firstChild == &child ? "yes" : "no") << endl;

     cout << "Child parent is root: "
          << (child.parent == &root ? "yes" : "no") << endl;

     cout << "Child sibling: "
          << (child.nextSibling == nullptr ? "null" : "set") << endl;

     cout << "Child files: "
          << (child.files == nullptr ? "null" : "set") << endl;

     return 0;
}
