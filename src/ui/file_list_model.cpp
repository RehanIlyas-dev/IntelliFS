#include "file_list_model.h"
#include "style_icons.h"

#include "../core/linked_list.h"
#include "../filesystem/directory.h"
#include "../filesystem/file_node.h"
#include "../filesystem/symbolic_link.h"

#include <QString>

#include <algorithm>

FileListModel::FileListModel(QObject *parent)
    : QAbstractTableModel(parent),
      directory_(nullptr),
      sortColumn_(-1),
      sortOrder_(Qt::AscendingOrder)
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
    rebuildRows();
    endResetModel();
}

void FileListModel::refresh()
{
    beginResetModel();
    rebuildRows();
    endResetModel();
}

Directory *FileListModel::directory() const
{
    return directory_;
}

int FileListModel::sortColumn() const
{
    return sortColumn_;
}

Qt::SortOrder FileListModel::sortOrder() const
{
    return sortOrder_;
}

void FileListModel::rebuildRows()
{
    rows_.clear();

    if (directory_ == nullptr)
    {
        return;
    }

    for (int i = 0; i < fileCount(); i++)
    {
        rows_.push_back({false, i});
    }

    for (int i = 0; i < linkCount(); i++)
    {
        rows_.push_back({true, i});
    }

    if (sortColumn_ >= 0 && sortColumn_ < ColumnCount)
    {
        sortRows();
    }
}

void FileListModel::sortRows()
{
    std::stable_sort(rows_.begin(), rows_.end(), [&](const RowRef &a, const RowRef &b)
                     {
                         int comparison = 0;

                         if (sortColumn_ == SizeColumn || sortColumn_ == BlocksColumn)
                         {
                             const int valueA = a.isLink
                                 ? 0
                                 : (sortColumn_ == SizeColumn
                                        ? directory_->files->get(a.index).size
                                        : directory_->files->get(a.index).blockCount);
                             const int valueB = b.isLink
                                 ? 0
                                 : (sortColumn_ == SizeColumn
                                        ? directory_->files->get(b.index).size
                                        : directory_->files->get(b.index).blockCount);

                             comparison = (valueA > valueB) - (valueA < valueB);
                         }
                         else
                         {
                             comparison = QString::compare(
                                 displayText(a, sortColumn_), displayText(b, sortColumn_),
                                 Qt::CaseInsensitive);
                         }

                         return sortOrder_ == Qt::AscendingOrder ? comparison < 0 : comparison > 0; });
}

QString FileListModel::displayText(const RowRef &row, int column) const
{
    if (directory_ == nullptr)
    {
        return QString();
    }

    if (!row.isLink)
    {
        const FileNode &file = directory_->files->get(row.index);

        if (column == NameColumn)
        {
            return QString::fromStdString(file.name + file.extension);
        }

        if (column == TypeColumn)
        {
            return QString::fromStdString(file.extension);
        }

        return QString();
    }

    const SymbolicLink &link = directory_->symbolicLinks->get(row.index);

    if (column == NameColumn)
    {
        return QString::fromStdString(link.name);
    }

    if (column == TypeColumn)
    {
        return QStringLiteral("Link");
    }

    return QString();
}

void FileListModel::sort(int column, Qt::SortOrder order)
{
    if (column < 0 || column >= ColumnCount)
    {
        return;
    }

    sortColumn_ = column;
    sortOrder_ = order;

    beginResetModel();
    sortRows();
    endResetModel();
}

QString FileListModel::entryNameForRow(int row) const
{
    if (row < 0 || row >= static_cast<int>(rows_.size()) || directory_ == nullptr)
    {
        return QString();
    }

    const RowRef &ref = rows_[row];

    return ref.isLink
               ? QString::fromStdString(directory_->symbolicLinks->get(ref.index).name)
               : displayText(ref, NameColumn);
}

bool FileListModel::isSymbolicLinkRow(int row) const
{
    return row >= 0 && row < static_cast<int>(rows_.size()) && rows_[row].isLink;
}

std::string FileListModel::targetPathForRow(int row) const
{
    if (!isSymbolicLinkRow(row) || directory_ == nullptr)
    {
        return "";
    }

    return directory_->symbolicLinks->get(rows_[row].index).targetPath;
}

int FileListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
    {
        return 0;
    }

    return static_cast<int>(rows_.size());
}

int FileListModel::columnCount(const QModelIndex &parent) const
{
    (void)parent;
    return ColumnCount;
}

QVariant FileListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || directory_ == nullptr ||
        index.row() < 0 || index.row() >= static_cast<int>(rows_.size()))
    {
        return QVariant();
    }

    const RowRef &ref = rows_[index.row()];
    const int column = index.column();

    if (role == Qt::DecorationRole && column == NameColumn)
    {
        return style_icons::icon(ref.isLink ? style_icons::Role::Link : style_icons::Role::File);
    }

    if (role == Qt::ToolTipRole && ref.isLink && column == NameColumn)
    {
        return QString::fromStdString(directory_->symbolicLinks->get(ref.index).targetPath);
    }

    if (role != Qt::DisplayRole)
    {
        return QVariant();
    }

    if (!ref.isLink)
    {
        const FileNode &file = directory_->files->get(ref.index);

        switch (column)
        {
        case NameColumn:
            return displayText(ref, NameColumn);
        case TypeColumn:
            return displayText(ref, TypeColumn);
        case SizeColumn:
            return file.size;
        case BlocksColumn:
            return file.blockCount;
        default:
            return QVariant();
        }
    }

    if (column == NameColumn || column == TypeColumn)
    {
        return displayText(ref, column);
    }

    return QVariant();
}

QVariant FileListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
    {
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

    return QVariant();
}
