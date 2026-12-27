#include "main_window.h"

#include "../commands/copy_file_command.h"
#include "../commands/create_file_command.h"
#include "../commands/delete_file_command.h"
#include "../commands/move_file_command.h"
#include "../commands/rename_file_command.h"
#include "../filesystem/file_node.h"
#include "../filesystem/file_system.h"
#include "../filesystem/path_resolver.h"
#include "directory_tree_model.h"
#include "entry_dialogs.h"
#include "file_list_model.h"
#include "file_properties_dialog.h"
#include "redo_text_edit.h"
#include "text_editor_widget.h"
#include "style_icons.h"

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
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <functional>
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
      directoryTreeView_(new QTreeView(this)),
      fileTableView_(new QTableView(this)),
      sortComboBox_(new QComboBox(this)),
      pathEdit_(new QLineEdit(this)),
      statusLabel_(new QLabel(this)),
      diskStatusLabel_(nullptr),
      entryStatusLabel_(nullptr),
      sortStatusLabel_(nullptr),
      editor_(nullptr),
      openEditorAction_(nullptr),
      createDirectoryAction_(nullptr),
      createFileAction_(nullptr),
      deleteAction_(nullptr),
      renameAction_(nullptr),
      copyAction_(nullptr),
      moveAction_(nullptr),
      createLinkAction_(nullptr),
      deleteLinkAction_(nullptr),
      propertiesAction_(nullptr),
      undoAction_(nullptr),
      redoAction_(nullptr),
      currentDirectoryPath_(QStringLiteral("/Root")),
      selectedEntryName_(),
      selectedEntryIsLink_(false),
      sortColumn_(FileListModel::NameColumn),
      sortOrder_(Qt::AscendingOrder)
{
    setupViews();
    setupToolBar();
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

    fileTableView_->setModel(fileModel_);
    fileTableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    fileTableView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    fileTableView_->horizontalHeader()->setStretchLastSection(true);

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
    propertiesAction_ = addAction(tr("Properties"), style_icons::Role::Properties, [this]()
                                  { showProperties(); });

    toolBar->addSeparator();

    undoAction_ = addAction(tr("Undo"), style_icons::Role::Undo, [this]()
                            { undoOperation(); });
    redoAction_ = addAction(tr("Redo"), style_icons::Role::Redo, [this]()
                            { redoOperation(); });
}

void MainWindow::setupContextMenus()
{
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
        tr("Entries: %1").arg(fileModel_->rowCount()));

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
        menu.addAction(deleteAction_);
        menu.addSeparator();
        menu.addAction(createLinkAction_);
        menu.addAction(propertiesAction_);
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

    fileModel_->setDirectory(directory);
    applySort();
    directoryTreeView_->setCurrentIndex(directoryModel_->indexForDirectory(directory));
    updatePathDisplay();
    updateStatusBar();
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

void MainWindow::applySort()
{
    fileModel_->sort(sortColumn_, sortOrder_);
    updateStatusBar();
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
    refreshViews();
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

    finishOperation(commandHistory_.executeCommand(command), successMessage, failureMessage);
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
    return trimTrailingSlash(currentDirectoryPath_.toStdString());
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
    fileModel_->setDirectory(directory);
    updatePathDisplay();
    updateStatusBar();
}

void MainWindow::onFileSelected(const QModelIndex &index)
{
    if (!index.isValid())
    {
        return;
    }

    selectedEntryName_ = fileModel_->entryNameForRow(index.row());
    selectedEntryIsLink_ = fileModel_->isSymbolicLinkRow(index.row());
    updatePathDisplay();
}

void MainWindow::onFileDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid())
    {
        return;
    }

    if (fileModel_->isSymbolicLinkRow(index.row()))
    {
        pathEdit_->setText(QString::fromStdString(fileModel_->targetPathForRow(index.row())));
        selectedEntryName_.clear();
        selectedEntryIsLink_ = false;
        openEditor();
        return;
    }

    onFileSelected(index);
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

    const std::string cleanName = dialog.name().toStdString();
    const std::string parent = trimTrailingSlash(dialog.parentPath().toStdString());

    if (fileSystem_.findDirectory(parent) == nullptr)
    {
        statusLabel_->setText(tr("Parent directory not found."));
        return;
    }

    finishOperation(
        fileSystem_.createDirectory(parent, cleanName) != nullptr,
        tr("Directory created. Directory operations are not part of command undo history yet."),
        tr("Could not create directory. The name may already be used."));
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

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (editor_ != nullptr && editor_->isVisible() && !editor_->close())
    {
        event->ignore();
        return;
    }

    event->accept();
}
