#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "../core/queue.h"

#include <cctype>
#include <string>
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

        Queue<Directory *> pendingDirectories;
        PathResolver pathResolver;

        pendingDirectories.enqueue(root);

        while (!pendingDirectories.isEmpty())
        {
            Directory *current = pendingDirectories.front();
            pendingDirectories.dequeue();

            const std::string directoryPath = pathResolver.canonicalPath(current);

            // Inspect the files in the current directory
            if (current->files != nullptr)
            {
                for (int i = 0; i < current->files->size(); i++)
                {
                    FileNode &file = current->files->get(i);

                    if (!matches(file))
                    {
                        continue;
                    }

                    const std::string filePath = directoryPath + "/" + file.name + file.extension;

                    // Do not return stale or inconsistent index entries
                    if (fileIndex.find(filePath) == &file)
                    {
                        results.push_back({filePath, &file});
                    }
                }
            }

            // Enqueue child directories for the next BFS levels
            for (Directory *child = current->firstChild; child != nullptr; child = child->nextSibling)
            {
                pendingDirectories.enqueue(child);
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

    // Recursively traverse the directory tree and collect files
    auto collect = [&](auto &&self, Directory *current) -> void
    {
        const std::string currentPath = pathResolver.canonicalPath(current);

        if (current->files != nullptr)
        {
            for (int i = 0; i < current->files->size(); i++)
            {
                FileNode &file = current->files->get(i);

                const std::string filePath = currentPath + "/" + file.name + file.extension;

                if (impl_->fileIndex.find(filePath) == &file)
                {
                    results.push_back({filePath, &file});
                }
            }
        }

        // Recursively visit each child directory
        for (Directory *child = current->firstChild; child != nullptr; child = child->nextSibling)
        {
            // Recursively collect files from the child directory
            self(self, child);
        }
    };

    collect(collect, root);

    return results;
}