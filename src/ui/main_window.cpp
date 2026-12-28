#include "main_window.h"

#include "../commands/copy_file_command.h"
#include "../commands/create_file_command.h"
#include "../commands/delete_file_command.h"
#include "../commands/move_file_command.h"
#include "../commands/rename_file_command.h"
#include "../filesystem/file_system.h"
#include "text_editor_widget.h"
#include "redo_text_edit.h"

#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

#include <memory>

namespace
{
    bool splitFilePath(
        const std::string &path,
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

    QString askForText(QWidget *parent, const QString &title, const QString &label, bool *accepted)
    {
        return QInputDialog::getText(parent, title, label, QLineEdit::Normal, QString(), accepted);
    }
}

MainWindow::MainWindow(FileSystem &fileSystem, QWidget *parent)
    : QWidget(parent),
      fileSystem_(fileSystem),
      filePathEdit_(new QLineEdit("/Root/Documents/notes.txt", this)),
      statusLabel_(new QLabel(this)),
      editor_(nullptr)
{
    auto *layout = new QVBoxLayout(this);
    auto *pathRow = new QHBoxLayout();
    auto *operationRow = new QHBoxLayout();

    pathRow->addWidget(new QLabel(tr("File path:"), this));
    pathRow->addWidget(filePathEdit_, 1);

    auto *openButton = new QPushButton(tr("Open Text Editor"), this);
    auto *createDirectoryButton = new QPushButton(tr("Create Directory"), this);
    auto *createButton = new QPushButton(tr("Create File"), this);
    auto *deleteButton = new QPushButton(tr("Delete File"), this);
    auto *renameButton = new QPushButton(tr("Rename File"), this);
    auto *copyButton = new QPushButton(tr("Copy File"), this);
    auto *moveButton = new QPushButton(tr("Move File"), this);
    auto *createLinkButton = new QPushButton(tr("Create Symbolic Link"), this);
    auto *deleteLinkButton = new QPushButton(tr("Delete Symbolic Link"), this);
    auto *undoButton = new QPushButton(tr("Undo (Ctrl+Z)"), this);
    auto *redoButton = new QPushButton(tr("Redo (Ctrl+Y)"), this);

    operationRow->addWidget(createDirectoryButton);
    operationRow->addWidget(createButton);
    operationRow->addWidget(deleteButton);
    operationRow->addWidget(renameButton);
    operationRow->addWidget(copyButton);
    operationRow->addWidget(moveButton);
    operationRow->addWidget(createLinkButton);
    operationRow->addWidget(deleteLinkButton);
    operationRow->addWidget(undoButton);
    operationRow->addWidget(redoButton);

    layout->addLayout(pathRow);
    layout->addWidget(openButton);
    layout->addLayout(operationRow);
    layout->addWidget(statusLabel_);
    layout->addStretch();

    statusLabel_->setText(tr("Choose a file path or an operation."));

    connect(openButton, &QPushButton::clicked, this, [this]()
            { openEditor(); });
    connect(createDirectoryButton, &QPushButton::clicked, this, [this]()
            { createDirectory(); });
    connect(createButton, &QPushButton::clicked, this, [this]()
            { createFile(); });
    connect(deleteButton, &QPushButton::clicked, this, [this]()
            { deleteFile(); });
    connect(renameButton, &QPushButton::clicked, this, [this]()
            { renameFile(); });
    connect(copyButton, &QPushButton::clicked, this, [this]()
            { copyFile(); });
    connect(moveButton, &QPushButton::clicked, this, [this]()
            { moveFile(); });
    connect(createLinkButton, &QPushButton::clicked, this, [this]()
            { createSymbolicLink(); });
    connect(deleteLinkButton, &QPushButton::clicked, this, [this]()
            { deleteSymbolicLink(); });
    connect(undoButton, &QPushButton::clicked, this, [this]()
            { undoOperation(); });
    connect(redoButton, &QPushButton::clicked, this, [this]()
            { redoOperation(); });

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

void MainWindow::showCommandResult(
    bool success,
    const QString &successMessage,
    const QString &failureMessage)
{
    statusLabel_->setText(success ? successMessage : failureMessage);
}

void MainWindow::createDirectory()
{
    bool accepted = false;

    const QString parentText = askForText(
        this, tr("Create Directory"),
        tr("Enter the parent directory path (example: /Root):"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString nameText = askForText(
        this, tr("Create Directory"),
        tr("Enter the new directory name:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const std::string name = nameText.trimmed().toStdString();

    if (name.empty() || name == "." || name == ".." || name.find('/') != std::string::npos)
    {
        statusLabel_->setText(tr("Enter a valid directory name without slashes."));
        return;
    }

    if (fileSystem_.findDirectory(parentText.toStdString()) == nullptr)
    {
        statusLabel_->setText(tr("Parent directory not found."));
        return;
    }

    if (fileSystem_.createDirectory(parentText.toStdString(), name) == nullptr)
    {
        statusLabel_->setText(
            tr("Could not create directory. The name may already be used by a directory, file or symbolic link."));
        return;
    }

    statusLabel_->setText(
        tr("Directory created. Directory operations are not part of command undo history yet."));
}

void MainWindow::createFile()
{
    bool accepted = false;
    const QString pathText = askForText(
        this, tr("Create File"), tr("Enter the new file path (example: /Root/Documents/new.txt):"), &accepted);
    if (!accepted)
    {
        return;
    }

    std::string directoryPath;
    std::string fileName;
    std::string extension;
    if (!splitFilePath(pathText.toStdString(), directoryPath, fileName, extension))
    {
        statusLabel_->setText(tr("Enter a valid file path with an extension."));
        return;
    }

    // Use the same redo-capable text input as the normal text editor.
    QDialog contentDialog(this);
    contentDialog.setWindowTitle(tr("Initial Content"));
    contentDialog.setMinimumSize(550, 400);

    auto *contentLayout = new QVBoxLayout(&contentDialog);
    contentLayout->addWidget(
        new QLabel(tr("Enter initial file content:"), &contentDialog));

    auto *contentEditor = new RedoTextEdit(&contentDialog);
    contentEditor->setObjectName("createFileContentEditor");
    contentEditor->setPlaceholderText(tr("Type the initial file content here..."));
    contentLayout->addWidget(contentEditor, 1);

    auto *contentButtons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        &contentDialog);
    contentLayout->addWidget(contentButtons);

    connect(contentButtons, &QDialogButtonBox::accepted,
            &contentDialog, &QDialog::accept);
    connect(contentButtons, &QDialogButtonBox::rejected,
            &contentDialog, &QDialog::reject);

    contentEditor->setFocus();

    if (contentDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const QString contentText = contentEditor->toPlainText();

    const auto command = std::make_shared<CreateFileCommand>(
        fileSystem_, directoryPath, fileName, extension, contentText.toUtf8().toStdString());

    showCommandResult(commandHistory_.executeCommand(command), tr("File created. You can undo this operation."));
}

void MainWindow::deleteFile()
{
    bool accepted = false;
    const QString pathText = askForText(
        this, tr("Delete File"), tr("Enter the file path to delete:"), &accepted);
    if (!accepted)
    {
        return;
    }

    std::string directoryPath;
    std::string fileName;
    std::string extension;
    if (!splitFilePath(pathText.toStdString(), directoryPath, fileName, extension))
    {
        statusLabel_->setText(tr("Enter a valid file path with an extension."));
        return;
    }

    const auto command = std::make_shared<DeleteFileCommand>(
        fileSystem_, directoryPath, fileName, extension);
    showCommandResult(commandHistory_.executeCommand(command), tr("File deleted. You can undo this operation."));
}

void MainWindow::renameFile()
{
    bool accepted = false;
    const QString pathText = askForText(
        this, tr("Rename File"), tr("Enter the current file path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    std::string directoryPath;
    std::string fileName;
    std::string extension;
    if (!splitFilePath(pathText.toStdString(), directoryPath, fileName, extension))
    {
        statusLabel_->setText(tr("Enter a valid current file path."));
        return;
    }

    const QString newNameText = askForText(
        this, tr("Rename File"), tr("Enter the new file name including extension:"), &accepted);
    if (!accepted)
    {
        return;
    }

    std::string newDirectory;
    std::string newName;
    std::string newExtension;
    if (!splitFilePath(directoryPath + "/" + newNameText.toStdString(),
                       newDirectory, newName, newExtension) ||
        newDirectory != directoryPath)
    {
        statusLabel_->setText(tr("Enter a valid new file name with extension."));
        return;
    }

    const auto command = std::make_shared<RenameFileCommand>(
        fileSystem_, pathText.toStdString(), newName, newExtension);
    showCommandResult(commandHistory_.executeCommand(command), tr("File renamed. You can undo this operation."));
}

void MainWindow::copyFile()
{
    bool accepted = false;
    const QString sourceText = askForText(
        this, tr("Copy File"), tr("Enter the source file path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString destinationText = askForText(
        this, tr("Copy File"), tr("Enter the destination directory path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString newNameText = askForText(
        this, tr("Copy File"), tr("New file name (optional; leave blank to keep the original):"), &accepted);
    if (!accepted)
    {
        return;
    }

    const std::string source = sourceText.trimmed().toStdString();
    const std::string destinationDirectory = destinationText.trimmed().toStdString();

    if (fileSystem_.findFile(source) == nullptr)
    {
        statusLabel_->setText(tr("Source file not found."));
        return;
    }

    if (fileSystem_.findDirectory(destinationDirectory) == nullptr)
    {
        statusLabel_->setText(tr("Destination directory not found."));
        return;
    }

    std::string sourceDirectory;
    std::string sourceName;
    std::string sourceExtension;

    if (splitFilePath(source, sourceDirectory, sourceName, sourceExtension))
    {
        const std::string copyBaseName = newNameText.trimmed().isEmpty()
            ? sourceName
            : newNameText.trimmed().toStdString();

        const std::string destinationPath = destinationDirectory + "/" + copyBaseName + sourceExtension;

        if (fileSystem_.findFile(destinationPath) != nullptr ||
            fileSystem_.isSymbolicLink(destinationPath))
        {
            statusLabel_->setText(
                tr("Destination already contains a file or symbolic link with this name."));
            return;
        }
    }

    const auto command = std::make_shared<CopyFileCommand>(
        fileSystem_, source, destinationDirectory, newNameText.trimmed().toStdString());
    showCommandResult(
        commandHistory_.executeCommand(command),
        tr("File copied. You can undo this operation."),
        tr("Copy failed. Check the new name, available disk space and link names."));
}

void MainWindow::moveFile()
{
    bool accepted = false;
    const QString sourceText = askForText(
        this, tr("Move File"), tr("Enter the source file path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString destinationText = askForText(
        this, tr("Move File"), tr("Enter the destination directory path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const std::string source = sourceText.trimmed().toStdString();
    const std::string destinationDirectory = destinationText.trimmed().toStdString();

    if (fileSystem_.findFile(source) == nullptr)
    {
        statusLabel_->setText(tr("Source file not found."));
        return;
    }

    if (fileSystem_.findDirectory(destinationDirectory) == nullptr)
    {
        statusLabel_->setText(tr("Destination directory not found."));
        return;
    }

    std::string sourceDirectory;
    std::string sourceName;
    std::string sourceExtension;

    if (splitFilePath(source, sourceDirectory, sourceName, sourceExtension))
    {
        const std::string destinationPath = destinationDirectory + "/" + sourceName + sourceExtension;

        if (fileSystem_.findFile(destinationPath) != nullptr ||
            fileSystem_.isSymbolicLink(destinationPath))
        {
            statusLabel_->setText(
                tr("Destination already contains a file or symbolic link with this name."));
            return;
        }
    }

    const auto command = std::make_shared<MoveFileCommand>(
        fileSystem_, source, destinationDirectory);
    showCommandResult(
        commandHistory_.executeCommand(command),
        tr("File moved. You can undo this operation."),
        tr("Move failed. Choose a different destination directory or a different file name."));
}

void MainWindow::createSymbolicLink()
{
    bool accepted = false;

    const QString directoryText = askForText(
        this, tr("Create Symbolic Link"),
        tr("Enter the directory where the link should be created:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString linkNameText = askForText(
        this, tr("Create Symbolic Link"),
        tr("Enter the new symbolic link name:"), &accepted);
    if (!accepted)
    {
        return;
    }

    const QString targetText = askForText(
        this, tr("Create Symbolic Link"),
        tr("Enter the target file or directory path:"), &accepted);
    if (!accepted)
    {
        return;
    }

    if (fileSystem_.createSymbolicLink(
            directoryText.toStdString(),
            linkNameText.toStdString(),
            targetText.toStdString()))
    {
        statusLabel_->setText(tr("Symbolic link created. Cycles are rejected automatically."));
    }
    else
    {
        statusLabel_->setText(
            tr("Could not create symbolic link. Check the paths and name; links that create a cycle are rejected."));
    }
}

void MainWindow::deleteSymbolicLink()
{
    bool accepted = false;
    const QString linkPathText = askForText(
        this, tr("Delete Symbolic Link"),
        tr("Enter the full symbolic link path to delete:"), &accepted);
    if (!accepted)
    {
        return;
    }

    if (fileSystem_.deleteSymbolicLink(linkPathText.toStdString()))
    {
        statusLabel_->setText(tr("Symbolic link deleted. Its target was not deleted."));
    }
    else
    {
        statusLabel_->setText(tr("Could not delete symbolic link. Check that the link path exists."));
    }
}

void MainWindow::undoOperation()
{
    if (!commandHistory_.canUndo())
    {
        statusLabel_->setText(tr("Nothing to undo."));
        return;
    }

    showCommandResult(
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

    showCommandResult(
        commandHistory_.redo(),
        tr("Redo successful."),
        tr("Redo failed. The original path or name may no longer be available."));
}

void MainWindow::openEditor()
{
    const std::string path = filePathEdit_->text().toStdString();

    if (editor_ == nullptr)
    {
        editor_ = new TextEditorWidget(fileSystem_, path, this);
        editor_->setWindowFlag(Qt::Window);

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

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (editor_ != nullptr && editor_->isVisible() && !editor_->close())
    {
        event->ignore();
        return;
    }

    event->accept();
}
