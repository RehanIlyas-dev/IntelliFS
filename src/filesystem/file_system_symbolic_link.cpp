#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "symbolic_link.h"

#include <memory>
#include <stdexcept>

bool FileSystem::createSymbolicLink(const std::string &linkDirectoryPath, const std::string &linkName, const std::string &targetPath)
{
    impl_->clearError();

    if (linkName.empty() || linkName == "." || linkName == ".." || linkName.find('/') != std::string::npos)
    {
        return impl_->fail(ErrorKind::InvalidPath,
                           "Link name must be non-empty and cannot contain slashes.");
    }

    // Resolve the directory that will contain the link.
    Directory *parent = impl_->resolveDirectory(linkDirectoryPath);

    if (parent == nullptr)
    {
        return impl_->fail(ErrorKind::InvalidPath,
                           "Link directory not found: " + linkDirectoryPath);
    }

    const std::string directoryPath = impl_->getDirectoryPath(parent);

    const std::string linkPath = directoryPath + "/" + linkName;

    // A symbolic link cannot overwrite a physical file, directory or another link.
    bool duplicate = impl_->fileIndex.find(linkPath) != nullptr ||
                     impl_->symbolicLinkTargets.contains(linkPath);

    for (Directory *child = parent->firstChild; child != nullptr && !duplicate; child = child->nextSibling)
    {
        duplicate = child->name == linkName;
    }

    if (duplicate)
    {
        return impl_->fail(ErrorKind::DuplicateName,
                           "An entry named " + linkPath + " already exists.");
    }

    // Normalize the target. A missing final target is allowed.
    std::string canonicalTargetPath;

    if (!impl_->normalizeLinkTargetPath(targetPath, canonicalTargetPath))
    {
        return impl_->fail(ErrorKind::InvalidPath,
                           "Invalid symbolic link target: " + targetPath);
    }

    // Get graph vertex IDs for the link and its target.
    const int sourceVertex = impl_->getOrCreatePathVertex(linkPath);

    const int targetVertex = impl_->getOrCreatePathVertex(canonicalTargetPath);

    if (sourceVertex < 0 || targetVertex < 0)
    {
        return false;
    }

    // Add the edge only if it does not create a cycle.
    if (!impl_->symbolicLinkGraph.addEdgeIfAcyclic(sourceVertex, targetVertex))
    {
        return false;
    }

    std::unique_ptr<LinkedList<SymbolicLink>> newList;

    LinkedList<SymbolicLink> *links = parent->symbolicLinks;

    if (links == nullptr)
    {
        newList = std::make_unique<LinkedList<SymbolicLink>>();

        links = newList.get();
    }

    try
    {
        // Store the relationship from link path to target path.
        if (!impl_->symbolicLinkTargets.insert(linkPath, canonicalTargetPath))
        {
            impl_->symbolicLinkGraph.removeEdge(sourceVertex, targetVertex);

            return false;
        }

        // Store the visible link entry in its parent directory.
        links->append({linkName, canonicalTargetPath});

        // Publish the new list only after insertion succeeds.
        if (newList != nullptr)
        {
            parent->symbolicLinks = newList.release();
        }
    }
    catch (...)
    {
        impl_->symbolicLinkTargets.remove(linkPath);

        impl_->symbolicLinkGraph.removeEdge(sourceVertex, targetVertex);

        throw;
    }

    return true;
}

bool FileSystem::deleteSymbolicLink(const std::string &linkPath)
{
    Directory *parent = nullptr;
    std::string linkName;

    if (!impl_->resolveFilePath(linkPath, parent, linkName))
    {
        return false;
    }

    if (parent == nullptr || parent->symbolicLinks == nullptr)
    {
        return false;
    }

    const std::string canonicalLinkPath = impl_->getDirectoryPath(parent) + "/" + linkName;

    // Find the link entry in the directory's linked list.
    int linkIndex = -1;

    for (int i = 0; i < parent->symbolicLinks->size(); i++)
    {
        if (parent->symbolicLinks->get(i).name == linkName)
        {
            linkIndex = i;
            break;
        }
    }

    if (linkIndex == -1)
    {
        return false;
    }

    const std::string *storedTarget = impl_->symbolicLinkTargets.find(canonicalLinkPath);

    if (storedTarget == nullptr)
    {
        return false;
    }

    const std::string targetPath = *storedTarget;

    const int *sourceVertex = impl_->pathVertices.find(canonicalLinkPath);

    const int *targetVertex = impl_->pathVertices.find(targetPath);

    if (sourceVertex == nullptr || targetVertex == nullptr)
    {
        return false;
    }

    // The graph and directory metadata must agree.
    if (!impl_->symbolicLinkGraph.hasEdge(*sourceVertex, *targetVertex))
    {
        return false;
    }

    if (!impl_->symbolicLinkGraph.removeEdge(*sourceVertex, *targetVertex))
    {
        return false;
    }

    if (!impl_->symbolicLinkTargets.remove(canonicalLinkPath))
    {
        // Restore the edge if the mapping could not be removed.
        impl_->symbolicLinkGraph.addEdge(*sourceVertex, *targetVertex);

        return false;
    }

    if (!parent->symbolicLinks->remove(linkIndex))
    {
        throw std::runtime_error("Symbolic link metadata removal failed");
    }

    return true;
}

bool FileSystem::isSymbolicLink(const std::string &linkPath) const
{
    Directory *parent = nullptr;
    std::string linkName;

    if (!impl_->resolveFilePath(linkPath, parent, linkName))
    {
        return false;
    }

    if (parent == nullptr)
    {
        return false;
    }

    const std::string canonicalLinkPath = impl_->getDirectoryPath(parent) + "/" + linkName;

    return impl_->symbolicLinkTargets.contains(canonicalLinkPath);
}

bool FileSystem::resolveSymbolicLink(const std::string &linkPath, std::string &resolvedTargetPath) const
{
    resolvedTargetPath.clear();

    Directory *parent = nullptr;
    std::string linkName;

    if (!impl_->resolveFilePath(linkPath, parent, linkName))
    {
        return false;
    }

    if (parent == nullptr)
    {
        return false;
    }

    const std::string canonicalLinkPath = impl_->getDirectoryPath(parent) + "/" + linkName;

    if (!impl_->symbolicLinkTargets.contains(canonicalLinkPath))
    {
        return false;
    }

    return impl_->resolveSymbolicLinkTarget(canonicalLinkPath, resolvedTargetPath);
}

const LinkedList<SymbolicLink> *FileSystem::listSymbolicLinks(const std::string &directoryPath) const
{
    Directory *directory = impl_->resolveDirectory(directoryPath);

    if (directory == nullptr)
    {
        return nullptr;
    }

    if (directory->symbolicLinks == nullptr)
    {
        static const LinkedList<SymbolicLink> emptyLinks;
        return &emptyLinks;
    }

    return directory->symbolicLinks;
}