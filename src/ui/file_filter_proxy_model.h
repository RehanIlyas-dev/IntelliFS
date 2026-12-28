#pragma once

#include <QSortFilterProxyModel>
#include <QString>

class FileFilterProxyModel final : public QSortFilterProxyModel
{
public:
    explicit FileFilterProxyModel(QObject *parent = nullptr);

    void setExtensionFilter(const QString &extension);
    QString extensionFilter() const;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString extensionFilter_;
};
