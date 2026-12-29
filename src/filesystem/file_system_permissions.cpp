#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "directory.h"
#include "file_node.h"

bool FileSystem::setReadOnly(const std::string &path, bool readOnly)
{
    impl_->clearError();

    Directory *directory = nullptr;
    std::string entryName;

    if (impl_->resolveFilePath(path, directory, entryName) && directory != nullptr)
    {
        const std::string canonical = impl_->getDirectoryPath(directory) + "/" + entryName;

        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); i++)
            {
                FileNode &file = directory->files->get(i);

                if (file.name + file.extension == entryName)
                {
                    file.readOnly = readOnly;
                    return true;
                }
            }
        }

        for (Directory *child = directory->firstChild;
             child != nullptr;
             child = child->nextSibling)
        {
            if (child->name == entryName)
            {
                child->readOnly = readOnly;
                return true;
            }
        }

        if (impl_->symbolicLinkTargets.contains(canonical))
        {
            return impl_->fail(ErrorKind::InvalidPath,
                               "Permission flags do not apply to symbolic links: " + path);
        }
    }

    Directory *target = impl_->resolveDirectory(path);

    if (target != nullptr && target != impl_->directoryTree.getRoot())
    {
        target->readOnly = readOnly;
        return true;
    }

    return impl_->fail(ErrorKind::NotFound, "Entry not found: " + path);
}

bool FileSystem::isReadOnly(const std::string &path) const
{
    Directory *directory = nullptr;
    std::string entryName;

    if (impl_->resolveFilePath(path, directory, entryName) && directory != nullptr)
    {
        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); i++)
            {
                const FileNode &file = directory->files->get(i);

                if (file.name + file.extension == entryName)
                {
                    return file.readOnly;
                }
            }
        }

        for (const Directory *child = directory->firstChild;
             child != nullptr;
             child = child->nextSibling)
        {
            if (child->name == entryName)
            {
                return child->readOnly;
            }
        }
    }

    const Directory *target = impl_->resolveDirectory(path);

    return target != nullptr && target->readOnly;
}
