#include "file_filter_proxy_model.h"

FileFilterProxyModel::FileFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setFilterCaseSensitivity(Qt::CaseInsensitive);
    setSortCaseSensitivity(Qt::CaseInsensitive);
}

void FileFilterProxyModel::setExtensionFilter(const QString &extension)
{
    beginFilterChange();
    extensionFilter_ = extension.trimmed();
    endFilterChange();
}

QString FileFilterProxyModel::extensionFilter() const
{
    return extensionFilter_;
}

bool FileFilterProxyModel::filterAcceptsRow(
    int sourceRow, const QModelIndex &sourceParent) const
{
    if (extensionFilter_.isEmpty())
    {
        return true;
    }

    const QModelIndex index = sourceModel()->index(sourceRow, 1, sourceParent);
    const QString type = sourceModel()->data(index, Qt::DisplayRole).toString().trimmed();

    return type.compare(extensionFilter_, Qt::CaseInsensitive) == 0;
}
