#include "directory_tree_model.h"
#include "style_icons.h"

#include "../filesystem/directory.h"

#include <QString>
#include <vector>

namespace
{
    Directory *childAt(Directory *parent, int row)
    {
        if (parent == nullptr || row < 0)
        {
            return nullptr;
        }

        Directory *current = parent->firstChild;

        for (int i = 0; current != nullptr && i < row; i++)
        {
            current = current->nextSibling;
        }

        return current;
    }

    int rowOf(Directory *directory)
    {
        if (directory == nullptr || directory->parent == nullptr)
        {
            return 0;
        }

        int row = 0;

        for (Directory *current = directory->parent->firstChild;
             current != nullptr && current != directory;
             current = current->nextSibling)
        {
            row++;
        }

        return row;
    }
}

DirectoryTreeModel::DirectoryTreeModel(Directory *root, QObject *parent)
    : QAbstractItemModel(parent),
      root_(root)
{
}

QModelIndex DirectoryTreeModel::index(int row, int column, const QModelIndex &parent) const
{
    if (row < 0 || column != 0)
    {
        return QModelIndex();
    }

    Directory *parentDirectory = parent.isValid()
                                     ? static_cast<Directory *>(parent.internalPointer())
                                     : root_;

    Directory *child = childAt(parentDirectory, row);

    if (child == nullptr)
    {
        return QModelIndex();
    }

    return createIndex(row, column, child);
}

QModelIndex DirectoryTreeModel::parent(const QModelIndex &child) const
{
    if (!child.isValid())
    {
        return QModelIndex();
    }

    Directory *directory = static_cast<Directory *>(child.internalPointer());
    Directory *parentDirectory = directory == nullptr ? nullptr : directory->parent;

    if (parentDirectory == nullptr || parentDirectory == root_)
    {
        return QModelIndex();
    }

    return createIndex(rowOf(parentDirectory), 0, parentDirectory);
}

int DirectoryTreeModel::rowCount(const QModelIndex &parent) const
{
    if (parent.column() > 0)
    {
        return 0;
    }

    Directory *directory = parent.isValid()
                               ? static_cast<Directory *>(parent.internalPointer())
                               : root_;

    if (directory == nullptr)
    {
        return 0;
    }

    int count = 0;

    for (Directory *current = directory->firstChild;
         current != nullptr;
         current = current->nextSibling)
    {
        count++;
    }

    return count;
}

int DirectoryTreeModel::columnCount(const QModelIndex &parent) const
{
    (void)parent;
    return 1;
}

QVariant DirectoryTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
    {
        return QVariant();
    }

    Directory *directory = static_cast<Directory *>(index.internalPointer());

    if (directory == nullptr)
    {
        return QVariant();
    }

    if (role == Qt::DisplayRole || role == Qt::ToolTipRole)
    {
        return QString::fromStdString(directory->name);
    }

    if (role == Qt::DecorationRole)
    {
        return style_icons::icon(style_icons::Role::Directory);
    }

    return QVariant();
}

QVariant DirectoryTreeModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == 0)
    {
        return QStringLiteral("Directories");
    }

    return QVariant();
}

Qt::ItemFlags DirectoryTreeModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

Directory *DirectoryTreeModel::directoryForIndex(const QModelIndex &index) const
{
    return index.isValid()
               ? static_cast<Directory *>(index.internalPointer())
               : root_;
}

QModelIndex DirectoryTreeModel::indexForDirectory(Directory *directory) const
{
    if (directory == nullptr || directory == root_)
    {
        return QModelIndex();
    }

    std::vector<Directory *> chain;

    for (Directory *current = directory;
         current != nullptr && current != root_;
         current = current->parent)
    {
        chain.push_back(current);
    }

    QModelIndex result;

    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
    {
        result = createIndex(rowOf(*it), 0, *it);
    }

    return result;
}

void DirectoryTreeModel::setRoot(Directory *root)
{
    beginResetModel();
    root_ = root;
    endResetModel();
}

void DirectoryTreeModel::refresh()
{
    beginResetModel();
    endResetModel();
}
