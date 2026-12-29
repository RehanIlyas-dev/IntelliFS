#pragma once

#include <QMainWindow>
#include <QString>
#include <memory>
#include <string>
#include <vector>

#include "../commands/command.h"
#include "../commands/command_history.h"
#include "../filesystem/file_search_result.h"
#include "advanced_filter_dialog.h"

class FileSystem;
class QAction;
class QCloseEvent;
class QComboBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPoint;
class QTableView;
class QTreeView;
class DirectoryTreeModel;
class FileListModel;
class SearchResultsModel;
class FileFilterProxyModel;
class NumericColumnDelegate;
class TextEditorWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(FileSystem &fileSystem, QWidget *parent = nullptr);
    void setPersistenceFiles(const std::string &metadataPath,
                             const std::string &blockContentsPath);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    struct SelectedEntry
    {
        QString name;
        QString fullPath;
        bool isLink = false;
        QString linkTarget;
        bool valid = false;
    };

    enum class ViewMode
    {
        Directory,
        Category,
        SearchResults
    };

    void setupViews();
    void setupToolBar();
    void setupFilterBar();
    void setupContextMenus();
    void setupStatusBar();
    void setupSortControls();
    void setupShortcuts();
    void setupConnections();

    void refreshViews();
    void updateStatusBar();
    void showDirectoryContextMenu(const QPoint &position);
    void showFileContextMenu(const QPoint &position);
    void setCurrentDirectory(const std::string &directoryPath);
    void applySort();
    void showProperties();
    void updatePathDisplay();
    void finishOperation(bool success, const QString &successMessage,
                         const QString &failureMessage = QString());
    void runCommand(std::shared_ptr<Command> command,
                    const QString &successMessage,
                    const QString &failureMessage = QString());
    QString failureText(const QString &fallback) const;
    QStringList entryNamesIn(const std::string &directoryPath) const;
    QString validateTransfer(const std::string &source,
                             const std::string &destinationDirectory,
                             const std::string &destinationPath) const;
    bool askText(const QString &title, const QString &label, QString &value);
    bool splitSelectedFileName(QString &baseName, QString &extension) const;
    std::string selectedDirectoryPath() const;
    SelectedEntry selectedEntryForRow(int row) const;
    bool isSearchMode() const;
    void setViewMode(ViewMode mode);
    void rebuildExtensionFilter();
    void applyExtensionFilter();
    void showCategoryResults();
    void showSearchResults();
    void showAdvancedFilter();
    void clearFilter();
    std::vector<FileSearchResult> collectCategoryResults(const QString &category) const;
    std::vector<FileSearchResult> collectAdvancedResults(const FileFilterSpec &spec) const;
    static bool matchesCategory(const QString &extension, const QString &category);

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
    void moveSelectedToRecycleBin();
    void moveCurrentDirectoryToRecycleBin();
    void openRecycleBin();
    void toggleReadOnlyForSelected();
    void toggleReadOnlyForDirectory();
    void createSymbolicLink();
    void deleteSymbolicLink();
    void undoOperation();
    void redoOperation();

    FileSystem &fileSystem_;
    CommandHistory commandHistory_;
    DirectoryTreeModel *directoryModel_;
    FileListModel *fileModel_;
    SearchResultsModel *searchModel_;
    FileFilterProxyModel *proxyModel_;
    QTreeView *directoryTreeView_;
    QTableView *fileTableView_;
    QComboBox *sortComboBox_;
    QComboBox *viewModeCombo_;
    QComboBox *categoryCombo_;
    QComboBox *extensionFilterCombo_;
    QLineEdit *searchLineEdit_;
    QLineEdit *pathEdit_;
    QLabel *statusLabel_;
    QLabel *diskStatusLabel_;
    QLabel *entryStatusLabel_;
    QLabel *sortStatusLabel_;
    NumericColumnDelegate *numericDelegate_;
    TextEditorWidget *editor_;

    QAction *openEditorAction_;
    QAction *createDirectoryAction_;
    QAction *createFileAction_;
    QAction *deleteAction_;
    QAction *renameAction_;
    QAction *copyAction_;
    QAction *moveAction_;
    QAction *moveToBinAction_;
    QAction *recycleBinAction_;
    QAction *toggleReadOnlyAction_;
    QAction *createLinkAction_;
    QAction *deleteLinkAction_;
    QAction *propertiesAction_;
    QAction *undoAction_;
    QAction *redoAction_;

    QString currentDirectoryPath_;
    QString selectedEntryName_;
    bool selectedEntryIsLink_;
    int sortColumn_;
    Qt::SortOrder sortOrder_;
    ViewMode viewMode_;
    std::string metadataPersistencePath_;
    std::string blockPersistencePath_;
};
