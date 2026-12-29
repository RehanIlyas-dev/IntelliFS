#pragma once // Represents a folder. It can contain other folders and files
#include <string>

struct FileNode;
struct SymbolicLink;

template <typename T>
class LinkedList;

struct Directory
{
    std::string name;

    Directory *parent;
    Directory *firstChild;
    Directory *nextSibling;

    LinkedList<FileNode> *files;
    LinkedList<SymbolicLink> *symbolicLinks;
    bool readOnly;

    Directory()
    {
        name = "";

        parent = nullptr;
        firstChild = nullptr;
        nextSibling = nullptr;
        symbolicLinks = nullptr;

        files = nullptr;
        readOnly = false;
    }
};
