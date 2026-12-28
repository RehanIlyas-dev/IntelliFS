#pragma once

#include <QAbstractTableModel>
#include <QVariant>
#include "../filesystem/file_search_result.h"

#include <vector>

class SearchResultsModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column
    {
        NameColumn = 0,
        TypeColumn,
        SizeColumn,
        BlocksColumn,
        PathColumn,
        ColumnCount
    };

    explicit SearchResultsModel(QObject *parent = nullptr);

    void setResults(std::vector<FileSearchResult> results);
    void clear();
    const std::vector<FileSearchResult> &results() const;

    QString entryNameForRow(int row) const;
    QString fullPathForRow(int row) const;
    bool isSymbolicLinkRow(int row) const;
    std::string targetPathForRow(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;
    int sortColumn() const;
    Qt::SortOrder sortOrder() const;

private:
    void sortRows();

    std::vector<FileSearchResult> results_;
    int sortColumn_;
    Qt::SortOrder sortOrder_;
};
