#pragma once

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QVariant>

struct Directory;

class DirectoryTreeModel final : public QAbstractItemModel
{
    Q_OBJECT

public:
    explicit DirectoryTreeModel(Directory *root, QObject *parent = nullptr);

    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    Directory *directoryForIndex(const QModelIndex &index) const;
    QModelIndex indexForDirectory(Directory *directory) const;

    void setRoot(Directory *root);
    void refresh();

private:
    Directory *root_;
};
