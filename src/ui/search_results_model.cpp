#include "search_results_model.h"
#include "style_icons.h"

#include "../filesystem/file_node.h"

#include <QString>
#include <algorithm>

SearchResultsModel::SearchResultsModel(QObject *parent)
    : QAbstractTableModel(parent),
      sortColumn_(-1),
      sortOrder_(Qt::AscendingOrder)
{
}

void SearchResultsModel::setResults(std::vector<FileSearchResult> results)
{
    beginResetModel();
    results_ = std::move(results);
    if (sortColumn_ >= 0 && sortColumn_ < ColumnCount)
    {
        sortRows();
    }
    endResetModel();
}

void SearchResultsModel::clear()
{
    beginResetModel();
    results_.clear();
    endResetModel();
}

const std::vector<FileSearchResult> &SearchResultsModel::results() const
{
    return results_;
}

QString SearchResultsModel::entryNameForRow(int row) const
{
    if (row < 0 || row >= static_cast<int>(results_.size()) || results_[row].file == nullptr)
    {
        return QString();
    }

    return QString::fromStdString(results_[row].file->name + results_[row].file->extension);
}

QString SearchResultsModel::fullPathForRow(int row) const
{
    if (row < 0 || row >= static_cast<int>(results_.size()))
    {
        return QString();
    }

    return QString::fromStdString(results_[row].fullPath);
}

bool SearchResultsModel::isSymbolicLinkRow(int row) const
{
    (void)row;
    return false;
}

std::string SearchResultsModel::targetPathForRow(int row) const
{
    (void)row;
    return std::string();
}

int SearchResultsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
    {
        return 0;
    }

    return static_cast<int>(results_.size());
}

int SearchResultsModel::columnCount(const QModelIndex &parent) const
{
    (void)parent;
    return ColumnCount;
}

QVariant SearchResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 ||
        index.row() >= static_cast<int>(results_.size()))
    {
        return QVariant();
    }

    const FileSearchResult &result = results_[index.row()];

    if (result.file == nullptr)
    {
        return QVariant();
    }

    const int column = index.column();

    if (role == Qt::DecorationRole && column == NameColumn)
    {
        return style_icons::icon(style_icons::Role::File);
    }

    if (role != Qt::DisplayRole)
    {
        return QVariant();
    }

    switch (column)
    {
        case NameColumn:
            return QString::fromStdString(result.file->name + result.file->extension);
        case TypeColumn:
            return QString::fromStdString(result.file->extension);
        case SizeColumn:
            return result.file->size;
        case BlocksColumn:
            return result.file->blockCount;
        case PathColumn:
            return QString::fromStdString(result.fullPath);
        default:
            return QVariant();
    }
}

QVariant SearchResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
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
        case PathColumn:
            return QStringLiteral("Path");
        default:
            return QVariant();
    }
}

int SearchResultsModel::sortColumn() const
{
    return sortColumn_;
}

Qt::SortOrder SearchResultsModel::sortOrder() const
{
    return sortOrder_;
}

void SearchResultsModel::sort(int column, Qt::SortOrder order)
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

void SearchResultsModel::sortRows()
{
    std::stable_sort(
        results_.begin(), results_.end(),
        [&](const FileSearchResult &a, const FileSearchResult &b)
        {
            if (a.file == nullptr || b.file == nullptr)
            {
                return false;
            }

            int comparison = 0;

            if (sortColumn_ == SizeColumn || sortColumn_ == BlocksColumn)
            {
                const int valueA = sortColumn_ == SizeColumn ? a.file->size : a.file->blockCount;
                const int valueB = sortColumn_ == SizeColumn ? b.file->size : b.file->blockCount;
                comparison = (valueA > valueB) - (valueA < valueB);
            }
            else if (sortColumn_ == PathColumn)
            {
                comparison = QString::compare(
                    QString::fromStdString(a.fullPath), QString::fromStdString(b.fullPath),
                    Qt::CaseInsensitive);
            }
            else
            {
                const QString textA = sortColumn_ == TypeColumn
                                          ? QString::fromStdString(a.file->extension)
                                          : QString::fromStdString(a.file->name + a.file->extension);
                const QString textB = sortColumn_ == TypeColumn
                                          ? QString::fromStdString(b.file->extension)
                                          : QString::fromStdString(b.file->name + b.file->extension);
                comparison = QString::compare(textA, textB, Qt::CaseInsensitive);
            }

            return sortOrder_ == Qt::AscendingOrder ? comparison < 0 : comparison > 0;
        });
}
