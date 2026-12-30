#pragma once

#include <QString>

class QWidget;
class FileSystemException;

namespace ErrorReporter
{
    void show(QWidget *parent, const FileSystemException &error);
    void showGeneric(QWidget *parent, const QString &message);
    QString messageFor(const FileSystemException &error);
}
