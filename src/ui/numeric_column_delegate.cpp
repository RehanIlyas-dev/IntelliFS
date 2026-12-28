#include "numeric_column_delegate.h"

#include <QStyleOptionViewItem>

NumericColumnDelegate::NumericColumnDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void NumericColumnDelegate::initStyleOption(
    QStyleOptionViewItem *option, const QModelIndex &index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
    option->displayAlignment = Qt::AlignRight | Qt::AlignVCenter;
}
