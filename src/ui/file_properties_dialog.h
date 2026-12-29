#pragma once

#include <QDialog>
#include <QString>

class FilePropertiesDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit FilePropertiesDialog(
        const QString &name,
        const QString &fullPath,
        const QString &type,
        const QString &size,
        const QString &blocks,
        const QString &created,
        const QString &modified,
        const QString &extra = QString(),
        const QString &readOnly = QString(),
        QWidget *parent = nullptr);
};
