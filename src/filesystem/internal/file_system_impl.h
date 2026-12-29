#pragma once

#include "../file_system.h"

#include "../../core/nary_tree.h"
#include "../../core/graph.h"
#include "../../core/hash_map.h"
#include "../../core/linked_list.h"

#include "../block_manager.h"
#include "../file_index.h"
#include "../path_resolver.h"
#include "../block.h"
#include "../directory.h"
#include "../file_node.h"
#include "../symbolic_link.h"

#include <string>
#include <unordered_set>

class FileSystem::Impl
{
public:
    BlockManager blockManager;
    NaryTree directoryTree;
    FileIndex fileIndex;

    Graph symbolicLinkGraph;
    HashMap<std::string, int> pathVertices;
    HashMap<std::string, std::string> symbolicLinkTargets;

    NaryTree recycleBinTree;
    HashMap<std::string, std::string> binOriginalPaths;
    HashMap<std::string, std::string> binDirectoryOriginalPaths;
    HashMap<int, int> blockReferenceCounts;

    PathResolver pathResolver;

    ErrorKind lastErrorKind = ErrorKind::None;
    std::string lastErrorText;

    void clearError()
    {
        lastErrorKind = ErrorKind::None;
        lastErrorText.clear();
    }

    void setError(ErrorKind kind, const std::string &text)
    {
        lastErrorKind = kind;
        lastErrorText = text;
    }

    bool fail(ErrorKind kind, const std::string &text)
    {
        setError(kind, text);
        return false;
    }

    template <typename T>
    T *failPtr(ErrorKind kind, const std::string &text)
    {
        setError(kind, text);
        return nullptr;
    }

    explicit Impl(int diskCapacity) : blockManager(diskCapacity), symbolicLinkGraph(true)
    {
        recycleBinTree.getRoot()->name = "RecycleBin";
    }

    ~Impl()
    {
        releaseRemainingBinBlocks(recycleBinTree.getRoot());
    }

    void releaseRemainingBinBlocks(Directory *directory)
    {
        if (directory == nullptr)
        {
            return;
        }

        for (Directory *child = directory->firstChild; child != nullptr; child = child->nextSibling)
        {
            releaseRemainingBinBlocks(child);
        }

        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); i++)
            {
                FileNode &file = directory->files->get(i);
                blockManager.releaseBlocks(file.firstBlock, file.blockCount);
            }
        }
    }

    // Generate the canonical path of a directory.
    std::string getDirectoryPath(Directory *directory)
    {
        return pathResolver.canonicalPath(directory);
    }

    // Return an existing vertex or create a new one.
    int getOrCreatePathVertex(const std::string &path)
    {
        int *existing = pathVertices.find(path);

        if (existing != nullptr)
        {
            return *existing;
        }

        const int vertex = symbolicLinkGraph.addVertex();

        if (!pathVertices.insert(path, vertex))
        {
            int *stored = pathVertices.find(path);

            return stored == nullptr ? -1 : *stored;
        }

        return vertex;
    }

    // Resolve a symbolic link chain to its final physical target.
    bool resolveSymbolicLinkTarget(const std::string &linkPath, std::string &resolvedTargetPath)
    {
        const std::string *firstTarget = symbolicLinkTargets.find(linkPath);

        if (firstTarget == nullptr)
        {
            return false;
        }

        std::string currentPath = *firstTarget;
        std::unordered_set<std::string> visitedLinks;
        visitedLinks.insert(linkPath);

        // Follow link-to-link relationships without revisiting a link.
        while (true)
        {
            const std::string *nextTarget = symbolicLinkTargets.find(currentPath);

            if (nextTarget == nullptr)
            {
                break;
            }

            // This is a final safety check if graph metadata is ever inconsistent.
            if (!visitedLinks.insert(currentPath).second)
            {
                return false;
            }

            currentPath = *nextTarget;
        }

        Directory *root = directoryTree.getRoot();

        // Check whether the final target is a directory.
        Directory *targetDirectory = pathResolver.resolveDirectory(root, root, currentPath);

        if (targetDirectory != nullptr)
        {
            resolvedTargetPath = pathResolver.canonicalPath(targetDirectory);

            return true;
        }

        // Check whether the final target is a file.
        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(currentPath, parent, entryName))
        {
            return false;
        }

        // A directory may also be reached through a linked parent.
        for (Directory *child = parent->firstChild; child != nullptr; child = child->nextSibling)
        {
            if (child->name == entryName)
            {
                resolvedTargetPath = pathResolver.canonicalPath(child);

                return true;
            }
        }

        const std::string canonicalFilePath = getDirectoryPath(parent) + "/" + entryName;

        if (fileIndex.find(canonicalFilePath) == nullptr)
        {
            return false;
        }

        resolvedTargetPath = canonicalFilePath;

        return true;
    }

    // Resolve an existing directory, including directory symbolic links.
    Directory *resolveDirectory(const std::string &path)
    {
        Directory *root = directoryTree.getRoot();

        if (root == nullptr || path.empty())
        {
            return nullptr;
        }

        // Fast path: ordinary directory without symbolic links.
        Directory *direct = pathResolver.resolveDirectory(root, root, path);

        if (direct != nullptr)
        {
            return direct;
        }

        std::string currentPath = pathResolver.canonicalPath(root);

        std::string::size_type start = 0;
        bool rootPrefixAllowed = true;

        while (start < path.length())
        {
            while (start < path.length() && path[start] == '/')
            {
                start++;
            }

            if (start >= path.length())
            {
                break;
            }

            std::string::size_type end = path.find('/', start);

            if (end == std::string::npos)
            {
                end = path.length();
            }

            const std::string component = path.substr(start, end - start);

            if (component == ".")
            {
                // Remain in the current directory.
            }
            else if (component == "..")
            {
                Directory *currentDirectory = pathResolver.resolveDirectory(root, root, currentPath);

                if (currentDirectory != nullptr && currentDirectory->parent != nullptr)
                {
                    currentPath = pathResolver.canonicalPath(currentDirectory->parent);
                }
            }
            else if (rootPrefixAllowed && currentPath == pathResolver.canonicalPath(root) && component == root->name)
            {
                // Accept an optional Root prefix.
            }
            else
            {
                const std::string candidate = currentPath + "/" + component;

                // Try an ordinary directory first.
                Directory *childDirectory = pathResolver.resolveDirectory(root, root, candidate);

                if (childDirectory != nullptr)
                {
                    currentPath = pathResolver.canonicalPath(childDirectory);
                }
                else
                {
                    // Otherwise, the component must be a directory link.
                    std::string resolvedTarget;

                    if (!resolveSymbolicLinkTarget(candidate, resolvedTarget))
                    {
                        return nullptr;
                    }

                    Directory *targetDirectory = pathResolver.resolveDirectory(root, root, resolvedTarget);

                    if (targetDirectory == nullptr)
                    {
                        return nullptr;
                    }

                    currentPath = pathResolver.canonicalPath(targetDirectory);
                }
            }

            rootPrefixAllowed = false;
            start = end + 1;
        }

        return pathResolver.resolveDirectory(root, root, currentPath);
    }

    // Resolve a file path, including a parent directory link.
    bool resolveFilePath(const std::string &path, Directory *&parent, std::string &entryName)
    {
        Directory *root = directoryTree.getRoot();

        // Fast path for ordinary file paths.
        if (pathResolver.resolveParent(root, root, path, parent, entryName))
        {
            return true;
        }

        // A parent directory may itself be a symbolic link.
        parent = nullptr;
        entryName.clear();

        if (root == nullptr || path.empty())
        {
            return false;
        }

        std::string cleanPath = path;

        while (cleanPath.size() > 1 && cleanPath.back() == '/')
        {
            cleanPath.pop_back();
        }

        const std::string::size_type separator = cleanPath.find_last_of('/');

        std::string parentPath;

        if (separator == std::string::npos)
        {
            parentPath = ".";
            entryName = cleanPath;
        }
        else
        {
            parentPath = separator == 0 ? "/" : cleanPath.substr(0, separator);

            entryName = cleanPath.substr(separator + 1);
        }

        if (entryName.empty() || entryName == "." || entryName == "..")
        {
            return false;
        }

        parent = resolveDirectory(parentPath);

        return parent != nullptr;
    }

    // Normalize a file path using its actual parent directory.
    std::string normalizeFilePath(const std::string &path)
    {
        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(path, parent, entryName))
        {
            return path;
        }

        return getDirectoryPath(parent) + "/" + entryName;
    }

    // Convert an existing file, directory or link path to a canonical path.
    bool normalizeExistingPath(const std::string &path, std::string &canonicalPath)
    {
        Directory *root = directoryTree.getRoot();

        if (root == nullptr || path.empty())
        {
            return false;
        }

        Directory *directory = pathResolver.resolveDirectory(root, root, path);

        if (directory != nullptr)
        {
            canonicalPath = getDirectoryPath(directory);
            return true;
        }

        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(path, parent, entryName))
        {
            return false;
        }

        // A final symbolic-link entry.
        const std::string candidate = getDirectoryPath(parent) + "/" + entryName;

        if (symbolicLinkTargets.contains(candidate) || fileIndex.find(candidate) != nullptr)
        {
            canonicalPath = candidate;
            return true;
        }

        // A directory entry under the resolved parent.
        for (Directory *child = parent->firstChild; child != nullptr; child = child->nextSibling)
        {
            if (child->name == entryName)
            {
                canonicalPath = getDirectoryPath(child);
                return true;
            }
        }

        return false;
    }

    // Normalize a target path.
    // The final entry is allowed to be missing, creating a dangling link.
    bool normalizeLinkTargetPath(const std::string &path, std::string &canonicalPath)
    {
        if (normalizeExistingPath(path, canonicalPath))
        {
            return true;
        }

        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(path, parent, entryName))
        {
            return false;
        }

        canonicalPath = getDirectoryPath(parent) + "/" + entryName;

        return true;
    }

    // Check whether a path names a symbolic link entry itself.
    bool isSymbolicLinkPath(const std::string &path)
    {
        Directory *parent = nullptr;
        std::string entryName;

        if (!resolveFilePath(path, parent, entryName) || parent == nullptr)
        {
            return false;
        }

        const std::string canonicalPath = getDirectoryPath(parent) + "/" + entryName;

        return symbolicLinkTargets.contains(canonicalPath);
    }

    // Check whether a directory or any descendant contains links.
    bool hasSymbolicLinksInSubtree(const Directory *directory) const
    {
        if (directory == nullptr)
        {
            return false;
        }

        if (directory->symbolicLinks != nullptr && !directory->symbolicLinks->isEmpty())
        {
            return true;
        }

        for (Directory *child = directory->firstChild; child != nullptr; child = child->nextSibling)
        {
            if (hasSymbolicLinksInSubtree(child))
            {
                return true;
            }
        }

        return false;
    }

    // Remove graph edges and link mappings before deleting a directory.
    void cleanupDirectory(Directory *directory)
    {
        if (directory == nullptr)
        {
            return;
        }

        // Clean child directories first.
        Directory *child = directory->firstChild;

        while (child != nullptr)
        {
            cleanupDirectory(child);
            child = child->nextSibling;
        }

        const std::string directoryPath = getDirectoryPath(directory);

        // Remove file index entries and release their blocks.
        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); i++)
            {
                FileNode &file = directory->files->get(i);

                const std::string filePath = directoryPath + "/" + file.name + file.extension;

                fileIndex.remove(filePath);

                blockManager.releaseBlocks(file.firstBlock, file.blockCount);
            }
        }

        // Remove symbolic-link graph edges and mappings.
        if (directory->symbolicLinks != nullptr)
        {
            for (int i = 0; i < directory->symbolicLinks->size(); i++)
            {
                const SymbolicLink &link = directory->symbolicLinks->get(i);

                const std::string linkPath = directoryPath + "/" + link.name;

                int *sourceVertex = pathVertices.find(linkPath);

                int *targetVertex = pathVertices.find(link.targetPath);

                if (sourceVertex != nullptr && targetVertex != nullptr && symbolicLinkGraph.hasEdge(*sourceVertex, *targetVertex))
                {
                    symbolicLinkGraph.removeEdge(*sourceVertex, *targetVertex);
                }

                symbolicLinkTargets.remove(linkPath);
            }
        }
    }

    // Recycle bin helpers
    Directory *resolveBinDirectory(const std::string &path);
    bool resolveBinEntry(const std::string &path, Directory *&parent, std::string &entryName);
    bool binPathOccupied(const std::string &canonicalBinPath);
    void incrementBlockReference(const FileNode &file);
    bool decrementBlockReference(const FileNode &file);
    bool moveFileToBinDirectory(Directory *sourceDirectory, int sourceIndex, Directory *targetBinDirectory);
    bool restoreSingleFileFromBin(const std::string &canonicalBinPath);
};