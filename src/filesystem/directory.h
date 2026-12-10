#pragma once        // Represents a folder. It can contain other folders and files
#include <string>

struct FileNode;

template <typename T>
class LinkedList;

struct Directory
{
    std::string name;

    Directory* parent;
    Directory* firstChild;
    Directory* nextSibling;

    LinkedList<FileNode>* files;

    Directory()
    {
        name = "";

        parent = nullptr;
        firstChild = nullptr;
        nextSibling = nullptr;

        files = nullptr;
    }
};
