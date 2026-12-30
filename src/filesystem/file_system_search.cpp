#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "../core/queue.h"

#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace
{
    std::string toLowerAscii(std::string value)
    {
        for (char &character : value)
        {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }

        return value;
    }

    std::string normalizeExtension(std::string extension)
    {
        if (!extension.empty() && extension.front() == '.')
        {
            extension.erase(0, 1);
        }

        return toLowerAscii(extension);
    }

    template <typename Predicate>
    std::vector<FileSearchResult> breadthFirstSearch(Directory *root, FileIndex &fileIndex, Predicate matches)
    {
        std::vector<FileSearchResult> results;

        if (root == nullptr)
        {
            return results;
        }

        Queue<std::pair<Directory *, std::string>> pendingDirectories;
        PathResolver pathResolver;

        pendingDirectories.enqueue({root, pathResolver.canonicalPath(root)});

        while (!pendingDirectories.isEmpty())
        {
            const std::pair<Directory *, std::string> entry = pendingDirectories.front();
            pendingDirectories.dequeue();

            Directory *current = entry.first;
            const std::string &directoryPath = entry.second;

            // Inspect the files in the current directory in O(F)
            if (current->files != nullptr)
            {
                current->files->forEach(
                    [&](FileNode &file)
                    {
                        if (!matches(file))
                        {
                            return;
                        }

                        const std::string filePath = directoryPath + "/" + file.name + file.extension;

                        // Do not return stale or inconsistent index entries
                        if (fileIndex.find(filePath) == &file)
                        {
                            results.push_back({filePath, &file});
                        }
                    });
            }

            // Enqueue child directories with their prebuilt canonical path
            for (Directory *child = current->firstChild; child != nullptr; child = child->nextSibling)
            {
                pendingDirectories.enqueue({child, directoryPath + "/" + child->name});
            }
        }

        return results;
    }
} // namespace

std::vector<FileSearchResult> FileSystem::searchByName(const std::string &query)
{
    if (query.empty())
    {
        return {};
    }

    const std::string normalizedQuery = toLowerAscii(query);

    return breadthFirstSearch(impl_->directoryTree.getRoot(), impl_->fileIndex,
                              [&](const FileNode &file)
                              {
                                  return toLowerAscii(file.name).find(normalizedQuery) != std::string::npos;
                              });
}

std::vector<FileSearchResult> FileSystem::searchByExtension(const std::string &extension)
{
    const std::string normalizedQuery = normalizeExtension(extension);

    if (normalizedQuery.empty())
    {
        return {};
    }

    return breadthFirstSearch(impl_->directoryTree.getRoot(), impl_->fileIndex,
                              [&](const FileNode &file)
                              {
                                  return normalizeExtension(file.extension) == normalizedQuery;
                              });
}

std::vector<FileSearchResult> FileSystem::listFilesRecursive(const std::string &directoryPath)
{
    std::vector<FileSearchResult> results;

    Directory *root = impl_->resolveDirectory(directoryPath);

    if (root == nullptr)
    {
        return results;
    }

    PathResolver pathResolver;

    // Recursively traverse the directory tree and collect files in O(D + sum(F))
    auto collect = [&](auto &&self, Directory *current, const std::string &currentPath) -> void
    {
        if (current->files != nullptr)
        {
            current->files->forEach(
                [&](FileNode &file)
                {
                    const std::string filePath = currentPath + "/" + file.name + file.extension;

                    if (impl_->fileIndex.find(filePath) == &file)
                    {
                        results.push_back({filePath, &file});
                    }
                });
        }

        // Recursively visit each child directory
        for (Directory *child = current->firstChild; child != nullptr; child = child->nextSibling)
        {
            self(self, child, currentPath + "/" + child->name);
        }
    };

    collect(collect, root, pathResolver.canonicalPath(root));

    return results;
}