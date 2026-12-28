#pragma once

#include <QStyledItemDelegate>

class NumericColumnDelegate final : public QStyledItemDelegate
{
public:
    explicit NumericColumnDelegate(QObject *parent = nullptr);

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
};
