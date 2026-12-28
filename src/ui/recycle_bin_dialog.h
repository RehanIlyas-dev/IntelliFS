#pragma once

#include <QDialog>

class Directory;
class FileSystem;
class QLabel;
class QTreeWidget;
class QTreeWidgetItem;
class QPushButton;

class RecycleBinDialog final : public QDialog
{
public:
    explicit RecycleBinDialog(FileSystem &fileSystem, QWidget *parent = nullptr);

private:
    void refreshEntries();
    void appendDirectory(const Directory *directory,
                         const QString &binDirectoryPath,
                         QTreeWidgetItem *parentItem);
    void restoreSelected();
    void emptyBin();

    FileSystem &fileSystem_;
    QTreeWidget *entriesTree_;
    QLabel *summaryLabel_;
    QPushButton *restoreButton_;
    QPushButton *emptyButton_;
};
