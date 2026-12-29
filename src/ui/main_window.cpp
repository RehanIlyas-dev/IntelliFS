#include "main_window.h"

#include "../commands/copy_file_command.h"
#include "../commands/create_file_command.h"
#include "../commands/delete_file_command.h"
#include "../commands/move_file_command.h"
#include "../commands/rename_file_command.h"
#include "../core/linked_list.h"
#include "../filesystem/directory.h"
#include "../filesystem/file_node.h"
#include "../filesystem/file_system.h"
#include "../filesystem/path_resolver.h"
#include "../filesystem/symbolic_link.h"
#include "directory_tree_model.h"
#include "duplicate_name_dialog.h"
#include "entry_dialogs.h"
#include "error_reporter.h"
#include "file_filter_proxy_model.h"
#include "file_list_model.h"
#include "file_properties_dialog.h"
#include "numeric_column_delegate.h"
#include "redo_text_edit.h"
#include "recycle_bin_dialog.h"
#include "search_results_model.h"
#include "style_icons.h"
#include "text_editor_widget.h"

#include <QAbstractItemView>
#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>

namespace
{
    QString genericFailure()
    {
        return QObject::tr("Operation failed. Check the file path, name and available disk space.");
    }

    std::string trimTrailingSlash(std::string path)
    {
        while (path.size() > 1 && path.back() == '/')
        {
            path.pop_back();
        }

        return path;
    }

    bool splitFilePath(const std::string &path,
                       std::string &directoryPath,
                       std::string &fileName,
                       std::string &extension)
    {
        const std::size_t slash = path.find_last_of('/');

        if (slash == std::string::npos || slash + 1 >= path.size())
        {
            return false;
        }

        const std::string fullName = path.substr(slash + 1);
        const std::size_t dot = fullName.find_last_of('.');

        if (dot == std::string::npos || dot == 0 || dot + 1 >= fullName.size())
        {
            return false;
        }

        directoryPath = path.substr(0, slash);
        fileName = fullName.substr(0, dot);
        extension = fullName.substr(dot);

        return !directoryPath.empty();
    }

    bool askValidatedText(QWidget *parent,
                          const QString &title,
                          const QString &label,
                          QString &value,
                          const std::function<QString(const QString &)> &validator)
    {
        QDialog dialog(parent);
        dialog.setWindowTitle(title);
        dialog.setMinimumSize(520, 140);

        auto *layout = new QVBoxLayout(&dialog);
        auto *input = new QLineEdit(value, &dialog);
        auto *errorLabel = new QLabel(&dialog);
        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);

        errorLabel->setVisible(false);
        errorLabel->setStyleSheet("color: #b00020;");

        layout->addWidget(new QLabel(label, &dialog));
        layout->addWidget(input);
        layout->addWidget(errorLabel);
        layout->addWidget(buttons);

        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]()
                {
                    const QString text = input->text().trimmed();
                    const QString error = validator(text);

                    if (!error.isEmpty())
                    {
                        errorLabel->setText(error);
                        errorLabel->setVisible(true);
                        input->setFocus();
                        return;
                    }

                    value = text;
                    dialog.accept();
                });

        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

        input->setFocus();
        input->selectAll();

        return dialog.exec() == QDialog::Accepted;
    }
}

MainWindow::MainWindow(FileSystem &fileSystem, QWidget *parent)
    : QMainWindow(parent),
      fileSystem_(fileSystem),
      directoryModel_(new DirectoryTreeModel(fileSystem_.rootDirectory(), this)),
      fileModel_(new FileListModel(this)),
      searchModel_(new SearchResultsModel(this)),
      proxyModel_(new FileFilterProxyModel(this)),
      directoryTreeView_(new QTreeView(this)),
      fileTableView_(new QTableView(this)),
      sortComboBox_(new QComboBox(this)),
      viewModeCombo_(new QComboBox(this)),
      categoryCombo_(new QComboBox(this)),
      extensionFilterCombo_(new QComboBox(this)),
      searchLineEdit_(new QLineEdit(this)),
      pathEdit_(new QLineEdit(this)),
      statusLabel_(new QLabel(this)),
      diskStatusLabel_(nullptr),
      entryStatusLabel_(nullptr),
      sortStatusLabel_(nullptr),
      numericDelegate_(new NumericColumnDelegate(this)),
      editor_(nullptr),
      openEditorAction_(nullptr),
      createDirectoryAction_(nullptr),
      createFileAction_(nullptr),
      deleteAction_(nullptr),
      renameAction_(nullptr),
      copyAction_(nullptr),
      moveAction_(nullptr),
      moveToBinAction_(nullptr),
      recycleBinAction_(nullptr),
      toggleReadOnlyAction_(nullptr),
      createLinkAction_(nullptr),
      deleteLinkAction_(nullptr),
      propertiesAction_(nullptr),
      undoAction_(nullptr),
      redoAction_(nullptr),
      currentDirectoryPath_(QStringLiteral("/Root")),
      selectedEntryName_(),
      selectedEntryIsLink_(false),
      sortColumn_(FileListModel::NameColumn),
      sortOrder_(Qt::AscendingOrder),
      viewMode_(ViewMode::Directory)
{
    setupViews();
    setupToolBar();
    setupFilterBar();
    setupContextMenus();
    setupStatusBar();
    setupSortControls();
    setupShortcuts();
    setupConnections();

    statusBar()->addWidget(statusLabel_);
    refreshViews();
}

void MainWindow::setupViews()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);

    auto *layout = new QVBoxLayout(central);
    auto *pathRow = new QHBoxLayout();

    pathRow->addWidget(new QLabel(tr("Current path:"), central));
    pathRow->addWidget(pathEdit_, 1);
    layout->addLayout(pathRow);

    directoryTreeView_->setModel(directoryModel_);
    directoryTreeView_->setHeaderHidden(false);

    proxyModel_->setSourceModel(fileModel_);
    fileTableView_->setModel(proxyModel_);
    fileTableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    fileTableView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    fileTableView_->horizontalHeader()->setStretchLastSection(true);
    fileTableView_->setSortingEnabled(false);
    fileTableView_->setItemDelegateForColumn(FileListModel::SizeColumn, numericDelegate_);
    fileTableView_->setItemDelegateForColumn(FileListModel::BlocksColumn, numericDelegate_);

    auto *splitter = new QSplitter(Qt::Horizontal, central);
    splitter->addWidget(directoryTreeView_);
    splitter->addWidget(fileTableView_);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    layout->addWidget(splitter, 1);

    setWindowTitle(tr("IntelliFS"));
    resize(1000, 650);
}

void MainWindow::setupToolBar()
{
    auto *toolBar = addToolBar(tr("File System"));

    auto addAction = [&](const QString &text, style_icons::Role role, auto handler) -> QAction *
    {
        QAction *action = toolBar->addAction(style_icons::icon(role), text);
        connect(action, &QAction::triggered, this, handler);
        return action;
    };

    openEditorAction_ = addAction(tr("Open Editor"), style_icons::Role::OpenEditor, [this]()
                                  { openEditor(); });
    createDirectoryAction_ = addAction(tr("Create Directory"), style_icons::Role::CreateDirectory, [this]()
                                       { createDirectory(); });
    createFileAction_ = addAction(tr("Create File"), style_icons::Role::CreateFile, [this]()
                                  { createFile(); });
    deleteAction_ = addAction(tr("Delete"), style_icons::Role::Delete, [this]()
                              { deleteSelectedFile(); });
    renameAction_ = addAction(tr("Rename"), style_icons::Role::Rename, [this]()
                              { renameFile(); });
    copyAction_ = addAction(tr("Copy"), style_icons::Role::Copy, [this]()
                            { copyFile(); });
    moveAction_ = addAction(tr("Move"), style_icons::Role::Move, [this]()
                            { moveFile(); });
    createLinkAction_ = addAction(tr("Create Link"), style_icons::Role::CreateLink, [this]()
                                  { createSymbolicLink(); });
    deleteLinkAction_ = addAction(tr("Delete Link"), style_icons::Role::DeleteLink, [this]()
                                  { deleteSymbolicLink(); });
    moveToBinAction_ = addAction(tr("Move to Bin"), style_icons::Role::Delete, [this]()
                                 { moveSelectedToRecycleBin(); });
    recycleBinAction_ = addAction(tr("Recycle Bin"), style_icons::Role::Move, [this]()
                                  { openRecycleBin(); });
    propertiesAction_ = addAction(tr("Properties"), style_icons::Role::Properties, [this]()
                                  { showProperties(); });

    toolBar->addSeparator();

    undoAction_ = addAction(tr("Undo"), style_icons::Role::Undo, [this]()
                            { undoOperation(); });
    redoAction_ = addAction(tr("Redo"), style_icons::Role::Redo, [this]()
                            { redoOperation(); });
}

void MainWindow::setupFilterBar()
{
    auto *central = centralWidget();
    auto *layout = qobject_cast<QVBoxLayout *>(central->layout());

    if (layout == nullptr)
    {
        return;
    }

    auto *filterRow = new QHBoxLayout();
    viewModeCombo_->addItem(tr("Directory"), static_cast<int>(ViewMode::Directory));
    viewModeCombo_->addItem(tr("Category"), static_cast<int>(ViewMode::Category));
    viewModeCombo_->addItem(tr("Search Results"), static_cast<int>(ViewMode::SearchResults));

    categoryCombo_->addItems({tr("Code"), tr("Text"), tr("Data"), tr("Web"), tr("Other")});
    categoryCombo_->setCurrentIndex(1); // default to Text category (app starts with .txt files)
    categoryCombo_->setEnabled(false);

    extensionFilterCombo_->addItem(tr("All extensions"), QString());
    searchLineEdit_->setPlaceholderText(tr("Search by name or extension"));

    auto *searchButton = new QPushButton(tr("Search"), central);
    auto *advancedButton = new QPushButton(tr("Advanced Filter"), central);
    auto *clearButton = new QPushButton(tr("Clear"), central);

    filterRow->addWidget(new QLabel(tr("View:"), central));
    filterRow->addWidget(viewModeCombo_);
    filterRow->addWidget(new QLabel(tr("Category:"), central));
    filterRow->addWidget(categoryCombo_);
    filterRow->addWidget(new QLabel(tr("Extension:"), central));
    filterRow->addWidget(extensionFilterCombo_);
    filterRow->addWidget(searchLineEdit_, 1);
    filterRow->addWidget(searchButton);
    filterRow->addWidget(advancedButton);
    filterRow->addWidget(clearButton);

    layout->insertLayout(1, filterRow);

    connect(searchButton, &QPushButton::clicked, this, &MainWindow::showSearchResults);
    connect(searchLineEdit_, &QLineEdit::returnPressed, this, &MainWindow::showSearchResults);
    connect(advancedButton, &QPushButton::clicked, this, &MainWindow::showAdvancedFilter);
    connect(clearButton, &QPushButton::clicked, this, &MainWindow::clearFilter);
    connect(viewModeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int)
            {
                const ViewMode mode = static_cast<ViewMode>(viewModeCombo_->currentData().toInt());
                setViewMode(mode);
                if (mode == ViewMode::Category)
                {
                    showCategoryResults();
                }
                else if (mode == ViewMode::SearchResults)
                {
                    showSearchResults();
                }
                else
                {
                    refreshViews();
                }
            });
    connect(categoryCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int)
            {
                if (viewMode_ == ViewMode::Category)
                {
                    showCategoryResults();
                }
            });
    connect(extensionFilterCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int)
            { applyExtensionFilter(); });
}

void MainWindow::setupContextMenus()
{
    toggleReadOnlyAction_ = new QAction(
        style_icons::icon(style_icons::Role::Properties), tr("Toggle Read-only"), this);
    connect(toggleReadOnlyAction_, &QAction::triggered,
            this, &MainWindow::toggleReadOnlyForSelected);

    directoryTreeView_->setContextMenuPolicy(Qt::CustomContextMenu);
    fileTableView_->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(directoryTreeView_, &QWidget::customContextMenuRequested,
            this, &MainWindow::showDirectoryContextMenu);
    connect(fileTableView_, &QWidget::customContextMenuRequested,
            this, &MainWindow::showFileContextMenu);
}

void MainWindow::setupStatusBar()
{
    diskStatusLabel_ = new QLabel(this);
    entryStatusLabel_ = new QLabel(this);
    sortStatusLabel_ = new QLabel(this);

    statusBar()->addPermanentWidget(diskStatusLabel_);
    statusBar()->addPermanentWidget(entryStatusLabel_);
    statusBar()->addPermanentWidget(sortStatusLabel_);
}

void MainWindow::updateStatusBar()
{
    diskStatusLabel_->setText(
        tr("Disk: %1 / %2 blocks used (%3 free)")
            .arg(fileSystem_.usedBlockCount())
            .arg(fileSystem_.diskCapacity())
            .arg(fileSystem_.freeBlockCount()));

    entryStatusLabel_->setText(
        tr("Entries: %1").arg(proxyModel_->rowCount()));

    const QString sortField = sortColumn_ == FileListModel::TypeColumn
                                  ? tr("Type")
                                  : (sortColumn_ == FileListModel::SizeColumn ? tr("Size")
                                                                              : tr("Name"));
    sortStatusLabel_->setText(
        tr("Sort: %1 %2")
            .arg(sortField, sortOrder_ == Qt::AscendingOrder ? tr("asc") : tr("desc")));
}

void MainWindow::showDirectoryContextMenu(const QPoint &position)
{
    const QModelIndex index = directoryTreeView_->indexAt(position);

    if (index.isValid())
    {
        directoryTreeView_->setCurrentIndex(index);
    }

    QMenu menu(this);
    menu.addAction(createDirectoryAction_);

    if (index.isValid())
    {
        if (currentDirectoryPath_ != QStringLiteral("/Root"))
        {
            QAction *moveDirectoryToBin = menu.addAction(tr("Move Directory to Recycle Bin"));
            connect(moveDirectoryToBin, &QAction::triggered, this,
                    [this]() { moveCurrentDirectoryToRecycleBin(); });
            QAction *toggleDirectoryReadOnly = menu.addAction(tr("Toggle Directory Read-only"));
            connect(toggleDirectoryReadOnly, &QAction::triggered, this,
                    [this]() { toggleReadOnlyForDirectory(); });
            menu.addSeparator();
        }

        menu.addAction(createFileAction_);
        menu.addAction(createLinkAction_);
    }

    menu.exec(directoryTreeView_->viewport()->mapToGlobal(position));
}

void MainWindow::showFileContextMenu(const QPoint &position)
{
    const QModelIndex index = fileTableView_->indexAt(position);
    QMenu menu(this);

    if (!index.isValid())
    {
        fileTableView_->clearSelection();
        selectedEntryName_.clear();
        selectedEntryIsLink_ = false;
        updatePathDisplay();

        menu.addAction(createDirectoryAction_);
        menu.addAction(createFileAction_);
        menu.addAction(createLinkAction_);
        menu.exec(fileTableView_->viewport()->mapToGlobal(position));
        return;
    }

    fileTableView_->setCurrentIndex(index);

    if (fileModel_->isSymbolicLinkRow(index.row()))
    {
        const QString targetPath =
            QString::fromStdString(fileModel_->targetPathForRow(index.row()));
        QAction *openTarget = menu.addAction(
            style_icons::icon(style_icons::Role::OpenEditor), tr("Open Target in Editor"));

        connect(openTarget, &QAction::triggered, this, [this, targetPath]()
                {
                    pathEdit_->setText(targetPath);
                    openEditor();
                });

        menu.addAction(deleteLinkAction_);
        menu.addAction(propertiesAction_);
    }
    else
    {
        menu.addAction(openEditorAction_);
        menu.addSeparator();
        menu.addAction(renameAction_);
        menu.addAction(copyAction_);
        menu.addAction(moveAction_);
        menu.addAction(moveToBinAction_);
        menu.addAction(deleteAction_);
        menu.addSeparator();
        menu.addAction(createLinkAction_);
        menu.addAction(propertiesAction_);
        menu.addAction(toggleReadOnlyAction_);
    }

    menu.exec(fileTableView_->viewport()->mapToGlobal(position));
}

void MainWindow::setupSortControls()
{
    auto *toolBar = findChild<QToolBar *>();

    if (toolBar == nullptr)
    {
        return;
    }

    sortComboBox_->addItem(tr("Sort: Name"), FileListModel::NameColumn);
    sortComboBox_->addItem(tr("Sort: Type"), FileListModel::TypeColumn);
    sortComboBox_->addItem(tr("Sort: Size"), FileListModel::SizeColumn);
    toolBar->addWidget(sortComboBox_);

    connect(sortComboBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int)
            {
                sortColumn_ = sortComboBox_->currentData().toInt();
                applySort();
            });

    auto *orderAction = toolBar->addAction(
        style_icons::icon(style_icons::Role::SortAscending), tr("Ascending"));

    connect(orderAction, &QAction::triggered, this, [this, orderAction]()
            {
                sortOrder_ = sortOrder_ == Qt::AscendingOrder
                    ? Qt::DescendingOrder
                    : Qt::AscendingOrder;
                orderAction->setText(
                    sortOrder_ == Qt::AscendingOrder ? tr("Ascending") : tr("Descending"));
                orderAction->setIcon(style_icons::icon(
                    sortOrder_ == Qt::AscendingOrder
                        ? style_icons::Role::SortAscending
                        : style_icons::Role::SortDescending));
                applySort();
            });
}

void MainWindow::setupShortcuts()
{
    auto *undoShortcut = new QShortcut(QKeySequence::Undo, this);
    auto *redoShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Y), this);

    undoShortcut->setContext(Qt::WindowShortcut);
    redoShortcut->setContext(Qt::WindowShortcut);

    connect(undoShortcut, &QShortcut::activated, this, [this]()
            {
        if (editor_ != nullptr && editor_->isActiveWindow())
        {
            statusLabel_->setText(
                tr("Text editor is active: Ctrl+Z edits text. Focus the main window for file undo."));
            return;
        }

        undoOperation(); });

    connect(redoShortcut, &QShortcut::activated, this, [this]()
            {
        if (editor_ != nullptr && editor_->isActiveWindow())
        {
            statusLabel_->setText(
                tr("Text editor is active: Ctrl+Y redoes text. Focus the main window for file redo."));
            return;
        }

        redoOperation(); });
}

void MainWindow::setupConnections()
{
    connect(directoryTreeView_->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &index)
            { onDirectorySelected(index); });
    connect(fileTableView_->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &index)
            { onFileSelected(index); });
    connect(fileTableView_, &QTableView::doubleClicked,
            this, [this](const QModelIndex &index)
            { onFileDoubleClicked(index); });
}

bool MainWindow::isSearchMode() const
{
    return viewMode_ != ViewMode::Directory;
}

void MainWindow::setViewMode(ViewMode mode)
{
    viewMode_ = mode;
    categoryCombo_->setEnabled(mode == ViewMode::Category);
}

void MainWindow::applySort()
{
    if (isSearchMode())
    {
        searchModel_->sort(sortColumn_, sortOrder_);
        proxyModel_->setSortCaseSensitivity(Qt::CaseInsensitive);
        proxyModel_->sort(sortColumn_, sortOrder_);
    }
    else
    {
        // FileListModel::sort() treats symbolic links as size 0; keep its order.
        fileModel_->sort(sortColumn_, sortOrder_);
        proxyModel_->sort(-1, Qt::AscendingOrder);
    }

    updateStatusBar();
}

void MainWindow::applyExtensionFilter()
{
    const QString extension = extensionFilterCombo_->currentData().toString();
    proxyModel_->setExtensionFilter(extension);
    entryStatusLabel_->setText(
        tr("Entries: %1").arg(proxyModel_->rowCount()));
}

void MainWindow::rebuildExtensionFilter()
{
    const QString previous = extensionFilterCombo_->currentData().toString();
    QSet<QString> extensions;

    QAbstractItemModel *source = proxyModel_->sourceModel();

    if (source != nullptr)
    {
        for (int row = 0; row < source->rowCount(); row++)
        {
            const QString type = source->index(row, 1).data(Qt::DisplayRole).toString().trimmed();
            if (!type.isEmpty())
            {
                extensions.insert(type);
            }
        }
    }

    QList<QString> sorted = extensions.values();
    std::sort(sorted.begin(), sorted.end(), [](const QString &a, const QString &b)
              { return QString::compare(a, b, Qt::CaseInsensitive) < 0; });

    extensionFilterCombo_->blockSignals(true);
    extensionFilterCombo_->clear();
    extensionFilterCombo_->addItem(tr("All extensions"), QString());

    for (const QString &ext : sorted)
    {
        extensionFilterCombo_->addItem(ext, ext);
    }

    int index = extensionFilterCombo_->findData(previous);
    if (index < 0)
    {
        index = 0;
    }

    extensionFilterCombo_->setCurrentIndex(index);
    extensionFilterCombo_->blockSignals(false);
    proxyModel_->setExtensionFilter(extensionFilterCombo_->currentData().toString());
}

void MainWindow::refreshViews()
{
    directoryModel_->refresh();

    Directory *directory = fileSystem_.findDirectory(currentDirectoryPath_.toStdString());

    if (directory == nullptr)
    {
        PathResolver resolver;
        currentDirectoryPath_ = QString::fromStdString(
            resolver.canonicalPath(fileSystem_.rootDirectory()));
        selectedEntryName_.clear();
        selectedEntryIsLink_ = false;
        directory = fileSystem_.rootDirectory();
    }

    if (viewMode_ == ViewMode::Category)
    {
        showCategoryResults();
    }
    else if (viewMode_ == ViewMode::SearchResults)
    {
        showSearchResults();
    }
    else
    {
        fileModel_->setDirectory(directory);
        proxyModel_->setSourceModel(fileModel_);
        applySort();
        rebuildExtensionFilter();
        directoryTreeView_->setCurrentIndex(directoryModel_->indexForDirectory(directory));
        updatePathDisplay();
        updateStatusBar();
        statusLabel_->setText(tr("Showing directory contents."));
    }
}

void MainWindow::setCurrentDirectory(const std::string &directoryPath)
{
    Directory *directory = fileSystem_.findDirectory(directoryPath);

    if (directory == nullptr)
    {
        return;
    }

    PathResolver resolver;
    currentDirectoryPath_ = QString::fromStdString(resolver.canonicalPath(directory));
    selectedEntryName_.clear();
    selectedEntryIsLink_ = false;
}

void MainWindow::showProperties()
{
    if (selectedEntryName_.isEmpty())
    {
        statusLabel_->setText(tr("Select a file or symbolic link first."));
        return;
    }

    int selectedRow = -1;

    for (int i = 0; i < fileModel_->rowCount(); i++)
    {
        if (fileModel_->entryNameForRow(i) == selectedEntryName_)
        {
            selectedRow = i;
            break;
        }
    }

    if (selectedRow == -1)
    {
        statusLabel_->setText(tr("Selected entry is no longer available."));
        return;
    }

    QString path = currentDirectoryPath_;

    if (!path.endsWith('/'))
    {
        path += '/';
    }

    path += selectedEntryName_;

    auto formatTime = [](std::time_t value) -> QString
    {
        if (value == 0)
        {
            return QStringLiteral("Unknown");
        }

        return QDateTime::fromSecsSinceEpoch(static_cast<qint64>(value))
            .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    };

    if (fileModel_->isSymbolicLinkRow(selectedRow))
    {
        const QString target = QString::fromStdString(
            fileModel_->targetPathForRow(selectedRow));

        FilePropertiesDialog dialog(
            selectedEntryName_,
            path,
            tr("Symbolic Link"),
            QStringLiteral("N/A"),
            QStringLiteral("N/A"),
            QStringLiteral("Unknown"),
            QStringLiteral("Unknown"),
            tr("Target: %1").arg(target),
            QStringLiteral("N/A"),
            this);
        dialog.exec();
        return;
    }

    FileNode *node = fileSystem_.findFile(path.toStdString());

    if (node == nullptr)
    {
        statusLabel_->setText(tr("File not found."));
        return;
    }

    PathResolver resolver;
    Directory *directory = fileSystem_.findDirectory(selectedDirectoryPath());
    const QString displayPath = QString::fromStdString(resolver.canonicalPath(directory))
        + "/" + selectedEntryName_;

    const int firstBlockId = node->firstBlock == nullptr ? -1 : node->firstBlock->blockId;
    const QString type = node->extension.empty()
        ? QStringLiteral("(none)")
        : QString::fromStdString(node->extension);

    FilePropertiesDialog dialog(
        QString::fromStdString(node->name + node->extension),
        displayPath,
        type,
        QString::number(node->size),
        QString::number(node->blockCount),
        formatTime(node->createdAt),
        formatTime(node->modifiedAt),
        tr("First block: %1").arg(firstBlockId),
        node->readOnly ? tr("Yes") : tr("No"),
        this);
    dialog.exec();
}

void MainWindow::updatePathDisplay()
{
    QString path = currentDirectoryPath_;

    if (!selectedEntryName_.isEmpty())
    {
        if (!path.endsWith('/'))
        {
            path += '/';
        }

        path += selectedEntryName_;
    }

    pathEdit_->setText(path);
}

void MainWindow::finishOperation(bool success,
                                 const QString &successMessage,
                                 const QString &failureMessage)
{
    statusLabel_->setText(success ? successMessage
                                  : (failureMessage.isEmpty() ? genericFailure() : failureMessage));

    try
    {
        refreshViews();
    }
    catch (const FileSystemException &error)
    {
        statusLabel_->setText(QString::fromUtf8(error.what()));
        ErrorReporter::show(this, error);
    }
    catch (const std::exception &error)
    {
        statusLabel_->setText(QString::fromUtf8(error.what()));
        ErrorReporter::showGeneric(this, QString::fromUtf8(error.what()));
    }
}

void MainWindow::runCommand(std::shared_ptr<Command> command,
                            const QString &successMessage,
                            const QString &failureMessage)
{
    if (command == nullptr)
    {
        finishOperation(false, successMessage, failureMessage);
        return;
    }

    bool executed = false;

    try
    {
        executed = commandHistory_.executeCommand(command);
    }
    catch (const FileSystemException &error)
    {
        finishOperation(false, successMessage, QString::fromUtf8(error.what()));
        ErrorReporter::show(this, error);
        return;
    }
    catch (const std::exception &error)
    {
        const QString detail = QString::fromUtf8(error.what());
        finishOperation(false, successMessage, detail);
        ErrorReporter::showGeneric(this, detail);
        return;
    }

    finishOperation(executed, successMessage, failureMessage);
}

QString MainWindow::failureText(const QString &fallback) const
{
    const std::string detail = fileSystem_.lastErrorText();
    return detail.empty() ? fallback : QString::fromUtf8(detail);
}

QStringList MainWindow::entryNamesIn(const std::string &directoryPath) const
{
    QStringList names;
    Directory *directory = fileSystem_.findDirectory(directoryPath);

    if (directory == nullptr)
    {
        return names;
    }

    if (directory->files != nullptr)
    {
        for (int i = 0; i < directory->files->size(); i++)
        {
            const FileNode &file = directory->files->get(i);
            names.append(QString::fromStdString(file.name + file.extension));
        }
    }

    for (Directory *child = directory->firstChild;
         child != nullptr;
         child = child->nextSibling)
    {
        names.append(QString::fromStdString(child->name));
    }

    const LinkedList<SymbolicLink> *links = fileSystem_.listSymbolicLinks(directoryPath);

    if (links != nullptr)
    {
        for (int i = 0; i < links->size(); i++)
        {
            names.append(QString::fromStdString(links->get(i).name));
        }
    }

    return names;
}

QString MainWindow::validateTransfer(const std::string &source,
                                     const std::string &destinationDirectory,
                                     const std::string &destinationPath) const
{
    if (fileSystem_.findFile(source) == nullptr)
    {
        return tr("Source file not found.");
    }

    if (fileSystem_.findDirectory(destinationDirectory) == nullptr)
    {
        return tr("Destination directory not found.");
    }

    if (fileSystem_.findFile(destinationPath) != nullptr ||
        fileSystem_.isSymbolicLink(destinationPath))
    {
        return tr("Destination already contains a file or symbolic link with this name.");
    }

    return QString();
}

bool MainWindow::askText(const QString &title, const QString &label, QString &value)
{
    return askValidatedText(this, title, label, value,
                            [](const QString &) { return QString(); });
}

bool MainWindow::splitSelectedFileName(QString &baseName, QString &extension) const
{
    const int dot = selectedEntryName_.lastIndexOf('.');

    if (dot <= 0 || dot == selectedEntryName_.size() - 1)
    {
        return false;
    }

    baseName = selectedEntryName_.left(dot);
    extension = selectedEntryName_.mid(dot);
    return true;
}

std::string MainWindow::selectedDirectoryPath() const
{
    if (isSearchMode())
    {
        const QModelIndex proxyIndex = fileTableView_->selectionModel() != nullptr
                                           ? fileTableView_->selectionModel()->currentIndex()
                                           : QModelIndex();

        if (proxyIndex.isValid())
        {
            const QModelIndex sourceIndex = proxyModel_->mapToSource(proxyIndex);
            const SelectedEntry entry = selectedEntryForRow(sourceIndex.row());
            const std::string fullPath = entry.fullPath.toStdString();
            const std::size_t slash = fullPath.find_last_of('/');

            if (slash != std::string::npos && slash > 0)
            {
                return trimTrailingSlash(fullPath.substr(0, slash));
            }
        }
    }

    return trimTrailingSlash(currentDirectoryPath_.toStdString());
}

MainWindow::SelectedEntry MainWindow::selectedEntryForRow(int row) const
{
    SelectedEntry entry;

    if (row < 0)
    {
        return entry;
    }

    if (isSearchMode())
    {
        if (row >= searchModel_->rowCount())
        {
            return entry;
        }

        entry.name = searchModel_->entryNameForRow(row);
        entry.fullPath = searchModel_->fullPathForRow(row);
        entry.isLink = false;
        entry.valid = !entry.fullPath.isEmpty();
        return entry;
    }

    if (row >= fileModel_->rowCount())
    {
        return entry;
    }

    entry.name = fileModel_->entryNameForRow(row);
    entry.isLink = fileModel_->isSymbolicLinkRow(row);

    QString path = currentDirectoryPath_;
    if (!path.endsWith('/'))
    {
        path += '/';
    }
    path += entry.name;
    entry.fullPath = path;

    if (entry.isLink)
    {
        entry.linkTarget = QString::fromStdString(fileModel_->targetPathForRow(row));
    }

    entry.valid = !entry.name.isEmpty();
    return entry;
}

bool MainWindow::matchesCategory(const QString &extension, const QString &category)
{
    const QString ext = extension.toLower();

    auto in = [&](std::initializer_list<const char *> values)
    {
        for (const char *value : values)
        {
            if (ext == QString::fromLatin1(value))
            {
                return true;
            }
        }
        return false;
    };

    if (category == QStringLiteral("Code"))
    {
        return in({".c", ".cc", ".cpp", ".h", ".hpp", ".cs", ".java", ".js", ".jsx", ".mjs", ".py", ".pyw", ".sql", ".ts", ".tsx", ".sh", ".bash", ".zsh"});
    }
    if (category == QStringLiteral("Text"))
    {
        return in({".txt", ".md", ".log"});
    }
    if (category == QStringLiteral("Data"))
    {
        return in({".json", ".xml", ".yml", ".yaml", ".csv", ".ini"});
    }
    if (category == QStringLiteral("Web"))
    {
        return in({".html", ".htm", ".css"});
    }
    if (category == QStringLiteral("Other"))
    {
        return !matchesCategory(extension, QStringLiteral("Code")) &&
               !matchesCategory(extension, QStringLiteral("Text")) &&
               !matchesCategory(extension, QStringLiteral("Data")) &&
               !matchesCategory(extension, QStringLiteral("Web"));
    }

    return false;
}

std::vector<FileSearchResult> MainWindow::collectCategoryResults(const QString &category) const
{
    std::vector<FileSearchResult> results;

    const std::vector<FileSearchResult> all = fileSystem_.listFilesRecursive("/Root");

    for (const FileSearchResult &result : all)
    {
        if (result.file == nullptr)
        {
            continue;
        }

        if (matchesCategory(QString::fromStdString(result.file->extension), category))
        {
            results.push_back(result);
        }
    }

    return results;
}

std::vector<FileSearchResult> MainWindow::collectAdvancedResults(const FileFilterSpec &spec) const
{
    std::vector<FileSearchResult> base = fileSystem_.listFilesRecursive(spec.rootPath.toStdString());
    std::vector<FileSearchResult> filtered;

    for (const FileSearchResult &result : base)
    {
        if (result.file == nullptr)
        {
            continue;
        }

        const QString name = QString::fromStdString(result.file->name + result.file->extension);
        const QString ext = QString::fromStdString(result.file->extension);

        if (!spec.name.isEmpty() && !name.contains(spec.name, Qt::CaseInsensitive))
        {
            continue;
        }

        if (!spec.extension.isEmpty())
        {
            QString wanted = spec.extension;
            if (!wanted.startsWith('.'))
            {
                wanted = "." + wanted;
            }

            if (ext.compare(wanted, Qt::CaseInsensitive) != 0)
            {
                continue;
            }
        }

        if (spec.category != QStringLiteral("Any") &&
            !matchesCategory(ext, spec.category))
        {
            continue;
        }

        if (result.file->size < spec.minSize)
        {
            continue;
        }

        if (spec.maxSize >= 0 && result.file->size > spec.maxSize)
        {
            continue;
        }

        filtered.push_back(result);
    }

    return filtered;
}

void MainWindow::showCategoryResults()
{
    const QString category = categoryCombo_->currentText();
    const std::vector<FileSearchResult> results = collectCategoryResults(category);

    searchModel_->setResults(results);
    proxyModel_->setSourceModel(searchModel_);
    applySort();
    rebuildExtensionFilter();
    selectedEntryName_.clear();
    selectedEntryIsLink_ = false;
    updatePathDisplay();
    updateStatusBar();

    statusLabel_->setText(
        tr("Category '%1': %2 result(s).")
            .arg(category)
            .arg(proxyModel_->rowCount()));
}

void MainWindow::showSearchResults()
{
    const QString query = searchLineEdit_->text().trimmed();

    if (query.isEmpty())
    {
        statusLabel_->setText(tr("Enter a name or extension to search."));
        return;
    }

    std::vector<FileSearchResult> results;
    const QString extensionQuery = query.startsWith('.') ? query.mid(1) : query;
    const bool looksLikeExtension = !query.contains(' ') && !query.contains('/') && extensionQuery.size() <= 10;

    if (looksLikeExtension)
    {
        results = fileSystem_.searchByExtension(extensionQuery.toStdString());
    }

    if (results.empty())
    {
        results = fileSystem_.searchByName(query.toStdString());
    }

    viewModeCombo_->blockSignals(true);
    viewModeCombo_->setCurrentIndex(2);
    viewModeCombo_->blockSignals(false);
    setViewMode(ViewMode::SearchResults);

    searchModel_->setResults(results);
    proxyModel_->setSourceModel(searchModel_);
    applySort();
    rebuildExtensionFilter();
    selectedEntryName_.clear();
    selectedEntryIsLink_ = false;
    updatePathDisplay();
    updateStatusBar();
    statusLabel_->setText(tr("Search '%1': %2 result(s).").arg(query).arg(proxyModel_->rowCount()));
}

void MainWindow::showAdvancedFilter()
{
    AdvancedFilterDialog dialog(currentDirectoryPath_, this);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const FileFilterSpec spec = dialog.filterSpec();

    if (fileSystem_.findDirectory(spec.rootPath.toStdString()) == nullptr)
    {
        statusLabel_->setText(tr("Search root directory not found."));
        return;
    }

    const std::vector<FileSearchResult> results = collectAdvancedResults(spec);

    viewModeCombo_->blockSignals(true);
    viewModeCombo_->setCurrentIndex(2);
    viewModeCombo_->blockSignals(false);
    setViewMode(ViewMode::SearchResults);

    searchModel_->setResults(results);
    proxyModel_->setSourceModel(searchModel_);
    applySort();
    rebuildExtensionFilter();
    selectedEntryName_.clear();
    selectedEntryIsLink_ = false;
    updatePathDisplay();
    updateStatusBar();
    statusLabel_->setText(tr("Advanced filter: %1 result(s).").arg(proxyModel_->rowCount()));
}

void MainWindow::clearFilter()
{
    searchLineEdit_->clear();
    extensionFilterCombo_->blockSignals(true);
    extensionFilterCombo_->setCurrentIndex(0);
    extensionFilterCombo_->blockSignals(false);
    proxyModel_->setExtensionFilter(QString());
    viewModeCombo_->blockSignals(true);
    viewModeCombo_->setCurrentIndex(0);
    viewModeCombo_->blockSignals(false);
    setViewMode(ViewMode::Directory);
    refreshViews();
    statusLabel_->setText(tr("Filters cleared."));
}

void MainWindow::onDirectorySelected(const QModelIndex &index)
{
    Directory *directory = directoryModel_->directoryForIndex(index);

    if (directory == nullptr)
    {
        return;
    }

    PathResolver resolver;
    currentDirectoryPath_ = QString::fromStdString(resolver.canonicalPath(directory));
    selectedEntryName_.clear();
    selectedEntryIsLink_ = false;

    if (viewMode_ != ViewMode::Directory)
    {
        viewModeCombo_->blockSignals(true);
        viewModeCombo_->setCurrentIndex(0);
        viewModeCombo_->blockSignals(false);
        setViewMode(ViewMode::Directory);
    }

    fileModel_->setDirectory(directory);
    proxyModel_->setSourceModel(fileModel_);
    applySort();
    rebuildExtensionFilter();
    updatePathDisplay();
    updateStatusBar();
}

void MainWindow::onFileSelected(const QModelIndex &index)
{
    if (!index.isValid())
    {
        return;
    }

    const QModelIndex sourceIndex = proxyModel_->mapToSource(index);
    const SelectedEntry entry = selectedEntryForRow(sourceIndex.row());

    selectedEntryName_ = entry.name;
    selectedEntryIsLink_ = entry.isLink;

    if (entry.valid)
    {
        pathEdit_->setText(entry.fullPath);
    }
}

void MainWindow::onFileDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid())
    {
        return;
    }

    const QModelIndex sourceIndex = proxyModel_->mapToSource(index);
    const SelectedEntry entry = selectedEntryForRow(sourceIndex.row());

    if (!entry.valid)
    {
        return;
    }

    if (entry.isLink)
    {
        pathEdit_->setText(entry.linkTarget);
        selectedEntryName_.clear();
        selectedEntryIsLink_ = false;
        openEditor();
        return;
    }

    selectedEntryName_ = entry.name;
    selectedEntryIsLink_ = false;
    pathEdit_->setText(entry.fullPath);
    openEditor();
}

void MainWindow::openEditor()
{
    const std::string path = pathEdit_->text().trimmed().toStdString();

    if (editor_ == nullptr)
    {
        editor_ = new TextEditorWidget(fileSystem_, path, this);
        editor_->setWindowFlag(Qt::Window);
        connect(editor_, &TextEditorWidget::fileSaved, this, [this]()
                { refreshViews(); });

        if (editor_->currentFilePath().empty())
        {
            statusLabel_->setText(editor_->statusText());
            delete editor_;
            editor_ = nullptr;
            return;
        }

        editor_->show();
        editor_->raise();
        statusLabel_->setText(tr("Text editor open."));
        return;
    }

    if (editor_->isModified())
    {
        editor_->show();
        editor_->raise();
        statusLabel_->setText(
            tr("Save or discard current changes before opening another file."));
        return;
    }

    if (!editor_->openFile(path))
    {
        statusLabel_->setText(editor_->statusText());
        editor_->clearOpenFile();
        editor_->hide();
        return;
    }

    editor_->show();
    editor_->raise();
    statusLabel_->setText(tr("Text editor open."));
}

void MainWindow::createDirectory()
{
    CreateEntryDialog dialog(
        CreateEntryDialog::Kind::Directory, currentDirectoryPath_, this);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    std::string cleanName = dialog.name().toStdString();
    const std::string parent = trimTrailingSlash(dialog.parentPath().toStdString());

    if (fileSystem_.findDirectory(parent) == nullptr)
    {
        statusLabel_->setText(tr("Parent directory not found."));
        return;
    }

    Directory *created = fileSystem_.createDirectory(parent, cleanName);

    if (created == nullptr && fileSystem_.lastErrorKind() == ErrorKind::DuplicateName)
    {
        DuplicateNameDialog duplicate(
            QString::fromStdString(cleanName),
            QString::fromStdString(parent + "/" + cleanName),
            entryNamesIn(parent),
            this);

        if (duplicate.exec() == QDialog::Accepted)
        {
            cleanName = duplicate.name().toStdString();
            created = fileSystem_.createDirectory(parent, cleanName);
        }
    }

    const QString directoryFailure = failureText(
        tr("Could not create directory. The name may already be used."));

    finishOperation(
        created != nullptr,
        tr("Directory created. Directory operations are not part of command undo history yet."),
        directoryFailure);
}

void MainWindow::createFile()
{
    CreateEntryDialog dialog(
        CreateEntryDialog::Kind::File, currentDirectoryPath_, this);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QString path = dialog.parentPath() + "/" + dialog.name();

    std::string directoryPath;
    std::string fileName;
    std::string extension;

    splitFilePath(path.toStdString(), directoryPath, fileName, extension);

    const std::string destinationPath = directoryPath + "/" + fileName + extension;

    if (fileSystem_.findFile(destinationPath) != nullptr ||
        fileSystem_.isSymbolicLink(destinationPath))
    {
        DuplicateNameDialog duplicate(
            QString::fromStdString(fileName + extension),
            QString::fromStdString(destinationPath),
            entryNamesIn(directoryPath),
            this);

        if (duplicate.exec() != QDialog::Accepted)
        {
            return;
        }

        const QString resolvedPath = dialog.parentPath() + "/" + duplicate.name();

        if (!splitFilePath(resolvedPath.toStdString(), directoryPath, fileName, extension))
        {
            statusLabel_->setText(tr("Enter a valid file name with an extension."));
            return;
        }
    }

    QDialog contentDialog(this);
    contentDialog.setWindowTitle(tr("Initial Content"));
    contentDialog.setMinimumSize(550, 400);

    auto *layout = new QVBoxLayout(&contentDialog);
    layout->addWidget(new QLabel(tr("Enter initial file content:"), &contentDialog));

    auto *contentEditor = new RedoTextEdit(&contentDialog);
    contentEditor->setPlaceholderText(tr("Type the initial file content here..."));
    layout->addWidget(contentEditor, 1);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &contentDialog);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, &contentDialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &contentDialog, &QDialog::reject);
    contentEditor->setFocus();

    if (contentDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const std::string content = contentEditor->toPlainText().toUtf8().toStdString();

    setCurrentDirectory(directoryPath);

    runCommand(
        std::make_shared<CreateFileCommand>(fileSystem_, directoryPath, fileName, extension, content),
        tr("File created. You can undo this operation."));
}

void MainWindow::deleteSelectedFile()
{
    QString baseName;
    QString extension;

    if (!selectedEntryIsLink_ && splitSelectedFileName(baseName, extension))
    {
        const QString path = QString::fromStdString(selectedDirectoryPath()) + "/" + selectedEntryName_;
        DeleteConfirmDialog dialog(path, this);

        if (dialog.exec() != QDialog::Accepted)
        {
            return;
        }

        runCommand(
            std::make_shared<DeleteFileCommand>(
                fileSystem_, selectedDirectoryPath(), baseName.toStdString(), extension.toStdString()),
            tr("File deleted. You can undo this operation."));
        return;
    }

    deleteFileByDialog();
}

void MainWindow::deleteFileByDialog()
{
    DeleteConfirmDialog dialog(pathEdit_->text().trimmed(), this);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QString path = pathEdit_->text().trimmed();

    std::string directoryPath;
    std::string fileName;
    std::string extension;

    if (!splitFilePath(path.trimmed().toStdString(), directoryPath, fileName, extension))
    {
        statusLabel_->setText(tr("Enter a valid file path with an extension."));
        return;
    }

    runCommand(
        std::make_shared<DeleteFileCommand>(fileSystem_, directoryPath, fileName, extension),
        tr("File deleted. You can undo this operation."));
}

void MainWindow::renameFile()
{
    const QString currentPath = pathEdit_->text().trimmed();

    std::string directoryPath;
    std::string fileName;
    std::string extension;

    if (!splitFilePath(currentPath.toStdString(), directoryPath, fileName, extension))
    {
        statusLabel_->setText(tr("Enter a valid current file path."));
        return;
    }

    RenameEntryDialog dialog(QString::fromStdString(fileName + extension), this);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    runCommand(
        std::make_shared<RenameFileCommand>(
            fileSystem_, currentPath.toStdString(),
            dialog.baseName().toStdString(), dialog.extension().toStdString()),
        tr("File renamed. You can undo this operation."));
}

void MainWindow::copyFile()
{
    QString source = pathEdit_->text();

    if (!askText(tr("Copy File"), tr("Source file path:"), source))
    {
        return;
    }

    QString destination = currentDirectoryPath_;

    if (!askText(tr("Copy File"), tr("Destination directory path:"), destination))
    {
        return;
    }

    QString newBaseName;

    if (!askText(tr("Copy File"),
                 tr("New file name (optional; leave blank to keep the original):"),
                 newBaseName))
    {
        return;
    }

    const std::string src = source.trimmed().toStdString();
    const std::string destDir = trimTrailingSlash(destination.trimmed().toStdString());

    std::string srcDir;
    std::string srcName;
    std::string srcExtension;

    if (splitFilePath(src, srcDir, srcName, srcExtension))
    {
        const std::string copyName = newBaseName.trimmed().isEmpty()
                                         ? srcName
                                         : newBaseName.trimmed().toStdString();
        const std::string destPath = destDir + "/" + copyName + srcExtension;
        const QString problem = validateTransfer(src, destDir, destPath);

        if (!problem.isEmpty())
        {
            statusLabel_->setText(problem);
            return;
        }
    }

    runCommand(
        std::make_shared<CopyFileCommand>(fileSystem_, src, destDir, newBaseName.trimmed().toStdString()),
        tr("File copied. You can undo this operation."),
        tr("Copy failed. Check the new name, available disk space and link names."));
}

void MainWindow::moveFile()
{
    QString source = pathEdit_->text();

    if (!askText(tr("Move File"), tr("Source file path:"), source))
    {
        return;
    }

    QString destination = currentDirectoryPath_;

    if (!askText(tr("Move File"), tr("Destination directory path:"), destination))
    {
        return;
    }

    const std::string src = source.trimmed().toStdString();
    const std::string destDir = trimTrailingSlash(destination.trimmed().toStdString());

    std::string srcDir;
    std::string srcName;
    std::string srcExtension;

    if (splitFilePath(src, srcDir, srcName, srcExtension))
    {
        const QString problem = validateTransfer(src, destDir, destDir + "/" + srcName + srcExtension);

        if (!problem.isEmpty())
        {
            statusLabel_->setText(problem);
            return;
        }
    }

    runCommand(
        std::make_shared<MoveFileCommand>(fileSystem_, src, destDir),
        tr("File moved. You can undo this operation."),
        tr("Move failed. Choose a different destination directory or a different file name."));
}


void MainWindow::moveSelectedToRecycleBin()
{
    if (selectedEntryName_.isEmpty())
    {
        statusLabel_->setText(
            tr("Select a file first. To move a directory, right-click it in the directory tree."));
        return;
    }

    if (selectedEntryIsLink_)
    {
        statusLabel_->setText(tr("Symbolic links cannot be moved to the Recycle Bin."));
        return;
    }

    const std::string parentPath = selectedDirectoryPath();
    const std::string filePath = trimTrailingSlash(parentPath) + "/" +
                                 selectedEntryName_.toStdString();

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Move to Recycle Bin"),
        tr("Move '%1' to the Recycle Bin? Its disk blocks will remain allocated until the bin is emptied.")
            .arg(selectedEntryName_),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (answer != QMessageBox::Yes)
    {
        return;
    }

    const bool moved = fileSystem_.moveToRecycleBin(filePath);
    const QString failure = failureText(
        tr("Could not move this entry to the Recycle Bin. It may no longer exist or may be a symbolic link."));

    finishOperation(
        moved,
        tr("'%1' was moved to the Recycle Bin. You can restore it from the Recycle Bin window.")
            .arg(selectedEntryName_),
        failure);
}

void MainWindow::moveCurrentDirectoryToRecycleBin()
{
    const std::string directoryPath = trimTrailingSlash(currentDirectoryPath_.trimmed().toStdString());

    if (directoryPath.empty() || directoryPath == "/Root")
    {
        statusLabel_->setText(tr("The Root directory cannot be moved to the Recycle Bin."));
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Move Directory to Recycle Bin"),
        tr("Move '%1' and all its files to the Recycle Bin? Disk blocks will remain allocated until the bin is emptied.")
            .arg(QString::fromStdString(directoryPath)),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (answer != QMessageBox::Yes)
    {
        return;
    }

    const std::size_t slash = directoryPath.find_last_of('/');
    const std::string parentPath =
        slash == std::string::npos || slash == 0 ? "/" : directoryPath.substr(0, slash);

    const bool moved = fileSystem_.moveToRecycleBin(directoryPath);

    if (moved)
    {
        setCurrentDirectory(parentPath);
    }

    const QString failure = failureText(
        tr("Could not move this directory. The Root directory and directories containing symbolic links cannot be moved."));

    finishOperation(
        moved,
        tr("Directory moved to the Recycle Bin."),
        failure);
}

void MainWindow::openRecycleBin()
{
    RecycleBinDialog dialog(fileSystem_, this);
    dialog.exec();

    refreshViews();
    statusLabel_->setText(
        tr("Recycle Bin: %1 file(s).").arg(fileSystem_.recycleBinEntryCount()));
}

void MainWindow::toggleReadOnlyForSelected()
{
    if (selectedEntryName_.isEmpty())
    {
        statusLabel_->setText(tr("Select a file first."));
        return;
    }

    const std::string path = pathEdit_->text().trimmed().toStdString();
    const bool current = fileSystem_.isReadOnly(path);

    if (!fileSystem_.setReadOnly(path, !current))
    {
        statusLabel_->setText(
            tr("Could not change permissions: %1")
                .arg(QString::fromStdString(fileSystem_.lastErrorText())));
        return;
    }

    finishOperation(
        true,
        current ? tr("Read-only flag removed.")
                : tr("Read-only flag set."));
}

void MainWindow::toggleReadOnlyForDirectory()
{
    const std::string path =
        trimTrailingSlash(currentDirectoryPath_.trimmed().toStdString());

    if (path == "/Root")
    {
        statusLabel_->setText(
            tr("The Root directory's permissions cannot be changed."));
        return;
    }

    const bool current = fileSystem_.isReadOnly(path);

    if (!fileSystem_.setReadOnly(path, !current))
    {
        statusLabel_->setText(
            tr("Could not change permissions: %1")
                .arg(QString::fromStdString(fileSystem_.lastErrorText())));
        return;
    }

    finishOperation(
        true,
        current ? tr("Read-only flag removed.")
                : tr("Read-only flag set."));
}

void MainWindow::createSymbolicLink()
{
    QString directoryPath = currentDirectoryPath_;

    if (!askText(tr("Create Symbolic Link"), tr("Directory for the link:"), directoryPath))
    {
        return;
    }

    QString linkName;

    if (!askText(tr("Create Symbolic Link"), tr("New symbolic link name:"), linkName))
    {
        return;
    }

    QString targetPath;

    if (!askText(tr("Create Symbolic Link"), tr("Target file or directory path:"), targetPath))
    {
        return;
    }

    const std::string linkDirectory =
        trimTrailingSlash(directoryPath.trimmed().toStdString());
    const bool created = fileSystem_.createSymbolicLink(
        linkDirectory,
        linkName.trimmed().toStdString(),
        targetPath.trimmed().toStdString());

    if (created)
    {
        setCurrentDirectory(linkDirectory);
    }

    finishOperation(
        created,
        tr("Symbolic link created. Cycles are rejected automatically."),
        tr("Could not create symbolic link. Check the paths and name; links that create a cycle are rejected."));
}

void MainWindow::deleteSymbolicLink()
{
    QString linkPath = pathEdit_->text();

    if (!askText(tr("Delete Symbolic Link"), tr("Full symbolic link path:"), linkPath))
    {
        return;
    }

    finishOperation(
        fileSystem_.deleteSymbolicLink(linkPath.trimmed().toStdString()),
        tr("Symbolic link deleted. Its target was not deleted."),
        tr("Could not delete symbolic link. Check that the link path exists."));
}

void MainWindow::undoOperation()
{
    if (!commandHistory_.canUndo())
    {
        statusLabel_->setText(tr("Nothing to undo."));
        return;
    }

    finishOperation(
        commandHistory_.undo(),
        tr("Undo successful."),
        tr("Undo failed. The file may have changed since the operation."));
}

void MainWindow::redoOperation()
{
    if (!commandHistory_.canRedo())
    {
        statusLabel_->setText(tr("Nothing to redo."));
        return;
    }

    finishOperation(
        commandHistory_.redo(),
        tr("Redo successful."),
        tr("Redo failed. The original path or name may no longer be available."));
}

void MainWindow::setPersistenceFiles(
    const std::string &metadataPath,
    const std::string &blockContentsPath)
{
    metadataPersistencePath_ = metadataPath;
    blockPersistencePath_ = blockContentsPath;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (editor_ != nullptr && editor_->isVisible() && !editor_->close())
    {
        event->ignore();
        return;
    }

    if (!metadataPersistencePath_.empty() && !blockPersistencePath_.empty())
    {
        std::string errorMessage;
        if (!fileSystem_.saveState(
                metadataPersistencePath_, blockPersistencePath_, &errorMessage))
        {
            QMessageBox::warning(
                this, tr("Could Not Save IntelliFS"),
                tr("The state was not saved. The window will remain open so you can retry."
                   "\n\n%1").arg(QString::fromStdString(errorMessage)));
            event->ignore();
            return;
        }
    }
    event->accept();
}
