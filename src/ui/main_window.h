#pragma once

#include <QMainWindow>
#include <QString>
#include <memory>
#include <string>

#include "../commands/command.h"
#include "../commands/command_history.h"

class FileSystem;
class QAction;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPoint;
class QTableView;
class QTreeView;
class DirectoryTreeModel;
class FileListModel;
class TextEditorWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(FileSystem &fileSystem, QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void setupViews();
    void setupToolBar();
    void setupContextMenus();
    void setupStatusBar();
    void setupShortcuts();
    void setupConnections();

    void refreshViews();
    void updateStatusBar();
    void showDirectoryContextMenu(const QPoint &position);
    void showFileContextMenu(const QPoint &position);
    void updatePathDisplay();
    void finishOperation(bool success, const QString &successMessage,
                         const QString &failureMessage = QString());
    void runCommand(std::shared_ptr<Command> command,
                    const QString &successMessage,
                    const QString &failureMessage = QString());
    QString validateTransfer(const std::string &source,
                             const std::string &destinationDirectory,
                             const std::string &destinationPath) const;
    bool askText(const QString &title, const QString &label, QString &value);
    bool splitSelectedFileName(QString &baseName, QString &extension) const;
    std::string selectedDirectoryPath() const;

    void onDirectorySelected(const QModelIndex &index);
    void onFileSelected(const QModelIndex &index);
    void onFileDoubleClicked(const QModelIndex &index);

    void openEditor();
    void createDirectory();
    void createFile();
    void deleteSelectedFile();
    void deleteFileByDialog();
    void renameFile();
    void copyFile();
    void moveFile();
    void createSymbolicLink();
    void deleteSymbolicLink();
    void undoOperation();
    void redoOperation();

    FileSystem &fileSystem_;
    CommandHistory commandHistory_;
    DirectoryTreeModel *directoryModel_;
    FileListModel *fileModel_;
    QTreeView *directoryTreeView_;
    QTableView *fileTableView_;
    QLineEdit *pathEdit_;
    QLabel *statusLabel_;
    QLabel *diskStatusLabel_;
    QLabel *entryStatusLabel_;
    TextEditorWidget *editor_;

    QAction *openEditorAction_;
    QAction *createDirectoryAction_;
    QAction *createFileAction_;
    QAction *deleteAction_;
    QAction *renameAction_;
    QAction *copyAction_;
    QAction *moveAction_;
    QAction *createLinkAction_;
    QAction *deleteLinkAction_;
    QAction *undoAction_;
    QAction *redoAction_;

    QString currentDirectoryPath_;
    QString selectedEntryName_;
    bool selectedEntryIsLink_;
};
