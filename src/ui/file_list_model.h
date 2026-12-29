#pragma once

#include <QAbstractTableModel>
#include <QVariant>
#include <string>
#include <vector>

struct Directory;

class FileListModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column
    {
        NameColumn = 0,
        TypeColumn,
        SizeColumn,
        BlocksColumn,
        ColumnCount
    };

    explicit FileListModel(QObject *parent = nullptr);

    void setDirectory(Directory *directory);
    void refresh();
    Directory *directory() const;

    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;
    int sortColumn() const;
    Qt::SortOrder sortOrder() const;

    QString entryNameForRow(int row) const;
    bool isSymbolicLinkRow(int row) const;
    std::string targetPathForRow(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    struct RowEntry
    {
        bool isLink = false;
        QString name;
        QString type;
        int size = 0;
        int blockCount = 0;
        std::string targetPath;
    };

    Directory *directory_;
    std::vector<RowEntry> rows_;
    int sortColumn_;
    Qt::SortOrder sortOrder_;

    void rebuildRows();
    void sortRows();
};
