#pragma once
#include <iostream>
#include <string>
#include "../filesystem/file_node.h"
#include "../filesystem/directory.h"
#include "linked_list.h"

using namespace std;
class NaryTree
{
private:

    Directory* root;


Directory* findDirectoryHelper(Directory* current, string name)
{
    if (current == nullptr)
    {
        return nullptr;
    }

    if (current->name == name)
    {
        return current;
    }

    // Search inside its children
    Directory* result =
        findDirectoryHelper(current->firstChild, name);

    if (result != nullptr)
    {
        return result;
    }

    return findDirectoryHelper(current->nextSibling, name);
}


void displayHelper(Directory* current, int level)
{
    if (current == nullptr)
    {
        return;
    }

    for (int i = 0; i < level; i++)
    {
        cout << "    ";
    }

    cout << "|-- " << current->name << endl;

    displayHelper(current->firstChild, level + 1);

    displayHelper(current->nextSibling, level);
}


Directory* findChild(Directory* parent, string name)
{
    if (parent == nullptr)
    {
        return nullptr;
    }

    Directory* current = parent->firstChild;

    while (current != nullptr)
    {
        if (current->name == name)
        {
            return current;
        }

        current = current->nextSibling;
    }

    return nullptr;
}


void deleteSubtree(Directory* current)
{
    if (current == nullptr)
    {
        return;
    }

    Directory* child = current->firstChild;

    while (child != nullptr)
    {
        // Save the next sibling before deleting
        Directory* next = child->nextSibling;

        child->nextSibling = nullptr;

        deleteSubtree(child);

        child = next;
    }

    delete current->files;

    delete current;
}


public:

    NaryTree()
    {
        root = new Directory();
        root->name = "Root";
    }

    ~NaryTree()
{
    if (root != nullptr)
    {
        root->nextSibling = nullptr;
        deleteSubtree(root);
        root = nullptr;
    }
}

    Directory* getRoot()
    {
        return root;
    }


// Create a new directory inside an existing directory
Directory* createDirectory(Directory* parent, string name)
{
    
    if (parent == nullptr)
    {
        return nullptr;
    }

    Directory* newDir = new Directory();

    newDir->name = name;

    newDir->parent = parent;

    if (parent->firstChild == nullptr)
    {
        parent->firstChild = newDir;
    }
    else
    {
        Directory* current = parent->firstChild;

        while (current->nextSibling != nullptr)
        {
            current = current->nextSibling;
        }

        current->nextSibling = newDir;
    }

    return newDir;
}


Directory* findDirectory(string name)
{
    return findDirectoryHelper(root, name);
}


void displayTree()
{
    if (root != nullptr)
    {
        cout << root->name << endl;

        displayHelper(root->firstChild, 0);
    }
}


Directory* findPath(string path)
{
    Directory* current = root;

    if (current == nullptr)
    {
        return nullptr;
    }

    if (path.empty() || path == "/")
    {
        return current;
    }

    int start = 0;

    // Read each folder name from the path
    while (start < path.length())
    {
        // Skip slash characters
        while (start < path.length() && path[start] == '/')
        {
            start++;
        }

        if (start >= path.length())
        {
            break;
        }

        // Find the next slash
        int end = path.find('/', start);

        if (end == string::npos)
        {
            end = path.length();
        }

        // Extract folder name
        string folderName = path.substr(start, end - start);

        // Skip root name if it is included in path
        if (folderName == root->name)
        {
            start = end + 1;
            continue;
        }

        // Search for this folder inside current directory
        current = findChild(current, folderName);

        if (current == nullptr)
        {
            return nullptr;
        }

        start = end + 1;
    }

    return current;
}


bool deleteDirectory(string path)
{
    Directory* target = findPath(path);

    if (target == nullptr)
    {
        return false;
    }

    if (target == root)
    {
        return false;
    }

    Directory* parent = target->parent;

    Directory* current = parent->firstChild;

    Directory* previous = nullptr;

    while (current != nullptr && current != target)
    {
        previous = current;
        current = current->nextSibling;
    }

    if (current == nullptr)
    {
        return false;
    }

    if (previous == nullptr)
    {
        parent->firstChild = target->nextSibling;
    }
    else
    {
        previous->nextSibling = target->nextSibling;
    }

    target->nextSibling = nullptr;

    deleteSubtree(target);

    return true;
}

NaryTree(const NaryTree&) = delete;

NaryTree& operator=(const NaryTree&) = delete;

};
