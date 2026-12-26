#pragma once
#include <iostream>
#include <string>
#include "../filesystem/file_node.h"
#include "../filesystem/directory.h"
#include "../filesystem/symbolic_link.h"
#include "linked_list.h"

class NaryTree
{
private:
    Directory *root;

    Directory *findDirectoryHelper(Directory *current, std::string name)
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
        Directory *result =
            findDirectoryHelper(current->firstChild, name);

        if (result != nullptr)
        {
            return result;
        }

        return findDirectoryHelper(current->nextSibling, name);
    }

    void displayHelper(Directory *current, int level)
    {
        if (current == nullptr)
        {
            return;
        }

        for (int i = 0; i < level; i++)
        {
            std::cout << "    ";
        }

        std::cout << "|-- " << current->name << std::endl;

        displayHelper(current->firstChild, level + 1);

        displayHelper(current->nextSibling, level);
    }

    Directory *findChild(Directory *parent, std::string name)
    {
        if (parent == nullptr)
        {
            return nullptr;
        }

        Directory *current = parent->firstChild;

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

    void deleteSubtree(Directory *current)
    {
        if (current == nullptr)
        {
            return;
        }

        Directory *child = current->firstChild;

        while (child != nullptr)
        {
            // Save the next sibling before deleting
            Directory *next = child->nextSibling;

            child->nextSibling = nullptr;

            deleteSubtree(child);

            child = next;
        }

        delete current->files;
        delete current->symbolicLinks;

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

    Directory *getRoot()
    {
        return root;
    }

    // Create a new directory inside an existing directory
    Directory *createDirectory(Directory *parent, std::string name)
    {

        if (parent == nullptr)
        {
            return nullptr;
        }

        Directory *newDir = new Directory();

        newDir->name = name;

        newDir->parent = parent;

        if (parent->firstChild == nullptr)
        {
            parent->firstChild = newDir;
        }
        else
        {
            Directory *current = parent->firstChild;

            while (current->nextSibling != nullptr)
            {
                current = current->nextSibling;
            }

            current->nextSibling = newDir;
        }

        return newDir;
    }

    Directory *findDirectory(std::string name)
    {
        return findDirectoryHelper(root, name);
    }

    void displayTree()
    {
        if (root != nullptr)
        {
            std::cout << root->name << std::endl;

            displayHelper(root->firstChild, 0);
        }
    }

    Directory *findPath(std::string path)
    {
        Directory *current = root;

        if (current == nullptr)
        {
            return nullptr;
        }

        if (path.empty() || path == "/")
        {
            return current;
        }

        std::string::size_type start = 0;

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
            std::string::size_type end = path.find('/', start);

            if (end == std::string::npos)
            {
                end = path.length();
            }

            // Extract folder name
            std::string folderName = path.substr(start, end - start);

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

    bool deleteDirectory(std::string path)
    {
        Directory *target = findPath(path);

        if (target == nullptr)
        {
            return false;
        }

        if (target == root)
        {
            return false;
        }

        Directory *parent = target->parent;

        Directory *current = parent->firstChild;

        Directory *previous = nullptr;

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

    bool moveDirectory(Directory *target, Directory *newParent)
    {
        if (target == nullptr || newParent == nullptr || target == root || target->parent == nullptr)
        {
            return false;
        }

        // Both directories must belong to this tree
        auto belongsToTree = [this](Directory *directory)
        {
            while (directory != nullptr && directory != root)
            {
                directory = directory->parent;
            }

            return directory == root;
        };

        if (!belongsToTree(target) || !belongsToTree(newParent))
        {
            return false;
        }

        Directory *oldParent = target->parent;

        // Moving to the existing parent changes nothing
        if (oldParent == newParent)
        {
            return true;
        }

        // Reject moving a directory into its own subtree
        Directory *ancestor = newParent;

        while (ancestor != nullptr)
        {
            if (ancestor == target)
            {
                return false;
            }

            ancestor = ancestor->parent;
        }

        // Prevent duplicate sibling names
        Directory *sibling = newParent->firstChild;

        while (sibling != nullptr)
        {
            if (sibling->name == target->name)
            {
                return false;
            }

            sibling = sibling->nextSibling;
        }

        // Find the target in its current parent's child list
        Directory *previous = nullptr;
        Directory *current = oldParent->firstChild;

        while (current != nullptr && current != target)
        {
            previous = current;
            current = current->nextSibling;
        }

        if (current == nullptr)
        {
            return false;
        }

        // Detach from the old parent
        if (previous == nullptr)
        {
            oldParent->firstChild = target->nextSibling;
        }
        else
        {
            previous->nextSibling = target->nextSibling;
        }

        target->nextSibling = nullptr;
        target->parent = newParent;

        // Attach to the new parent
        if (newParent->firstChild == nullptr)
        {
            newParent->firstChild = target;
        }
        else
        {
            Directory *last = newParent->firstChild;

            while (last->nextSibling != nullptr)
            {
                last = last->nextSibling;
            }

            last->nextSibling = target;
        }

        return true;
    }

    NaryTree(const NaryTree &) = delete;

    NaryTree &operator=(const NaryTree &) = delete;
};
