#pragma once

#include <string>

#include "directory.h"

class PathResolver
{
private:
    // Find a child directory by name
    Directory *findChild(Directory *parent, const std::string &name) const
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

public:
    // Resolve an absolute or relative directory path
    Directory *resolveDirectory(Directory *root, Directory *base, const std::string &path) const
    {
        if (root == nullptr || path.empty())
        {
            return nullptr;
        }

        Directory *current = (!path.empty() && path[0] == '/') || base == nullptr ? root : base;

        std::string::size_type start = 0;
        bool rootPrefixAllowed = true;

        while (start < path.length())
        {
            // Skip repeated separators
            while (start < path.length() && path[start] == '/')
            {
                start++;
            }

            if (start >= path.length())
            {
                break;
            }

            // Find the end of the current path component
            std::string::size_type end = path.find('/', start);

            if (end == std::string::npos)
            {
                end = path.length();
            }

            std::string component = path.substr(start, end - start);

            if (component == ".")
            {
                // Current directory: no movement
            }
            else if (component == "..")
            {
                // Parent directory: never move above root
                if (current->parent != nullptr)
                {
                    current = current->parent;
                }
            }
            else if (rootPrefixAllowed && current == root && component == root->name)
            {
                // Accept an optional Root prefix
                rootPrefixAllowed = false;
            }
            else
            {
                Directory *child = findChild(current, component);

                if (child == nullptr)
                {
                    return nullptr;
                }

                current = child;
                rootPrefixAllowed = false;
            }

            start = end + 1;
        }

        return current;
    }

    // Resolve a path into its parent directory and final name
    bool resolveParent(Directory *root, Directory *base, const std::string &path, Directory *&parent, std::string &entryName) const
    {
        parent = nullptr;
        entryName.clear();

        if (root == nullptr || path.empty())
        {
            return false;
        }

        // A path made only of separators resolves to the root itself
        if (path.find_first_not_of('/') == std::string::npos)
        {
            parent = root;
            entryName.clear();
            return true;
        }

        // Ignore trailing separators
        std::string::size_type end = path.length();

        while (end > 0 && path[end - 1] == '/')
        {
            end--;
        }

        if (end == 0)
        {
            return false;
        }

        std::string cleanPath = path.substr(0, end);

        // Separate the parent path and final component
        std::string::size_type slash = cleanPath.find_last_of('/');

        std::string parentPath;
        std::string finalName;

        if (slash == std::string::npos)
        {
            parentPath = ".";
            finalName = cleanPath;
        }
        else
        {
            finalName = cleanPath.substr(slash + 1);

            if (slash == 0)
            {
                parentPath = "/";
            }
            else
            {
                parentPath = cleanPath.substr(0, slash);
            }
        }

        if (finalName.empty() || finalName == "." || finalName == "..")
        {
            return false;
        }

        Directory *resolvedParent = resolveDirectory(root, base, parentPath);

        if (resolvedParent == nullptr)
        {
            return false;
        }

        parent = resolvedParent;
        entryName = finalName;

        return true;
    }

    // Generate a canonical absolute path
    std::string canonicalPath(const Directory *directory) const
    {
        if (directory == nullptr)
        {
            return "";
        }

        if (directory->parent == nullptr)
        {
            return "/" + directory->name;
        }

        return canonicalPath(directory->parent) + "/" + directory->name;
    }
};
