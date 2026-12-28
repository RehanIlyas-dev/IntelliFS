#include "file_list_model.h"
#include "style_icons.h"

#include "../core/linked_list.h"
#include "../filesystem/directory.h"
#include "../filesystem/file_node.h"
#include "../filesystem/symbolic_link.h"

#include <QString>

FileListModel::FileListModel(QObject *parent)
    : QAbstractTableModel(parent),
      directory_(nullptr)
{
}

int FileListModel::fileCount() const
{
    return directory_ != nullptr && directory_->files != nullptr
        ? directory_->files->size()
        : 0;
}

int FileListModel::linkCount() const
{
    return directory_ != nullptr && directory_->symbolicLinks != nullptr
        ? directory_->symbolicLinks->size()
        : 0;
}

void FileListModel::setDirectory(Directory *directory)
{
    beginResetModel();
    directory_ = directory;
    endResetModel();
}

Directory *FileListModel::directory() const
{
    return directory_;
}

QString FileListModel::entryNameForRow(int row) const
{
    const int files = fileCount();

    if (row < 0)
    {
        return QString();
    }

    if (row < files)
    {
        const FileNode &file = directory_->files->get(row);
        return QString::fromStdString(file.name + file.extension);
    }

    const int linkRow = row - files;

    if (linkRow >= 0 && linkRow < linkCount())
    {
        return QString::fromStdString(directory_->symbolicLinks->get(linkRow).name);
    }

    return QString();
}

bool FileListModel::isSymbolicLinkRow(int row) const
{
    return row >= fileCount() && row < fileCount() + linkCount();
}

std::string FileListModel::targetPathForRow(int row) const
{
    const int linkRow = row - fileCount();

    if (linkRow < 0 || linkRow >= linkCount())
    {
        return "";
    }

    return directory_->symbolicLinks->get(linkRow).targetPath;
}

int FileListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
    {
        return 0;
    }

    return fileCount() + linkCount();
}

int FileListModel::columnCount(const QModelIndex &parent) const
{
    (void)parent;
    return ColumnCount;
}

QVariant FileListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || directory_ == nullptr)
    {
        return QVariant();
    }

    const int row = index.row();
    const int column = index.column();
    const int files = fileCount();

    if (role == Qt::DecorationRole && column == NameColumn)
    {
        return style_icons::icon(row < files ? style_icons::Role::File : style_icons::Role::Link);
    }

    if (row < files)
    {
        const FileNode &file = directory_->files->get(row);

        if (role == Qt::DisplayRole)
        {
            switch (column)
            {
                case NameColumn:
                    return QString::fromStdString(file.name + file.extension);
                case TypeColumn:
                    return QString::fromStdString(file.extension);
                case SizeColumn:
                    return file.size;
                case BlocksColumn:
                    return file.blockCount;
                default:
                    return QVariant();
            }
        }

        return QVariant();
    }

    const int linkRow = row - files;

    if (linkRow < 0 || linkRow >= linkCount())
    {
        return QVariant();
    }

    const SymbolicLink &link = directory_->symbolicLinks->get(linkRow);

    if (role == Qt::ToolTipRole && column == NameColumn)
    {
        return QString::fromStdString(link.targetPath);
    }

    if (role == Qt::DisplayRole)
    {
        switch (column)
        {
            case NameColumn:
                return QString::fromStdString(link.name);
            case TypeColumn:
                return QStringLiteral("Link");
            default:
                return QVariant();
        }
    }

    return QVariant();
}

QVariant FileListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
    {
        return QVariant();
    }

    switch (section)
    {
        case NameColumn:
            return QStringLiteral("Name");
        case TypeColumn:
            return QStringLiteral("Type");
        case SizeColumn:
            return QStringLiteral("Size");
        case BlocksColumn:
            return QStringLiteral("Blocks");
        default:
            return QVariant();
    }
}
