#pragma once

#include <QAbstractTableModel>
#include <QVariant>
#include <string>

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
    Directory *directory() const;

    QString entryNameForRow(int row) const;
    bool isSymbolicLinkRow(int row) const;
    std::string targetPathForRow(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    Directory *directory_;

    int fileCount() const;
    int linkCount() const;
};
