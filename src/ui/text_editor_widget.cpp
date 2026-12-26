#include "text_editor_widget.h"

#include "../filesystem/file_system.h"
#include "../filesystem/file_node.h"

#include <QByteArray>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QKeySequence>
#include <QShortcut>
#include <QVBoxLayout>

#include <cctype>
#include <cstddef>

TextEditorWidget::TextEditorWidget(
    FileSystem &fileSystem,
    const std::string &filePath,
    QWidget *parent)
    : QWidget(parent),
      fileSystem_(fileSystem),
      editor_(new QPlainTextEdit(this)),
      filePathLabel_(new QLabel(this)),
      statusLabel_(new QLabel(this)),
      saveButton_(new QPushButton(tr("Save"), this))
{
    setWindowTitle(tr("IntelliFS Text Editor"));
    setMinimumSize(700, 500);

    auto *mainLayout = new QVBoxLayout(this);
    auto *topLayout = new QHBoxLayout();

    editor_->setObjectName("textEditor");

    // Text editing has its own undo and redo history.
    auto *redoShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Y), this);
    redoShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(redoShortcut, &QShortcut::activated, editor_, &QPlainTextEdit::redo);

    auto *standardRedoShortcut = new QShortcut(QKeySequence::Redo, this);
    standardRedoShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(standardRedoShortcut, &QShortcut::activated, editor_, &QPlainTextEdit::redo);

    topLayout->addWidget(filePathLabel_, 1);
    topLayout->addWidget(saveButton_);

    mainLayout->addLayout(topLayout);
    mainLayout->addWidget(editor_, 1);
    mainLayout->addWidget(statusLabel_);

    connect(
        saveButton_,
        &QPushButton::clicked,
        this,
        [this]()
        {
            saveFile();
        });

    saveButton_->setEnabled(false);

    openFile(filePath);
}

bool TextEditorWidget::isTxtExtension(
    const std::string &extension)
{
    std::string normalized = extension;

    for (char &character : normalized)
    {
        character = static_cast<char>(
            std::tolower(
                static_cast<unsigned char>(character)));
    }

    return normalized == ".txt";
}

bool TextEditorWidget::openFile(
    const std::string &filePath)
{
    if (isModified())
    {
        statusLabel_->setText(
            tr("Save the current file before opening another."));
        return false;
    }

    FileNode *file = fileSystem_.findFile(filePath);

    if (file == nullptr)
    {
        statusLabel_->setText(tr("File not found."));
        return false;
    }

    if (!isTxtExtension(file->extension))
    {
        statusLabel_->setText(
            tr("Only .txt files are supported."));
        return false;
    }

    std::string content;

    if (!fileSystem_.readFileContent(filePath, content))
    {
        statusLabel_->setText(
            tr("Unable to read file content."));
        return false;
    }

    editor_->setPlainText(
        QString::fromUtf8(
            content.data(),
            static_cast<qsizetype>(content.size())));

    editor_->document()->setModified(false);

    currentFilePath_ = filePath;

    filePathLabel_->setText(
        QString::fromUtf8(
            filePath.data(),
            static_cast<qsizetype>(filePath.size())));

    statusLabel_->setText(tr("File opened."));
    saveButton_->setEnabled(true);

    return true;
}

bool TextEditorWidget::saveFile()
{
    if (currentFilePath_.empty())
    {
        statusLabel_->setText(tr("No file is open."));
        return false;
    }

    QByteArray encodedText =
        editor_->toPlainText().toUtf8();

    std::string content(
        encodedText.constData(),
        static_cast<std::size_t>(encodedText.size()));

    if (!fileSystem_.writeFileContent(
            currentFilePath_,
            content))
    {
        statusLabel_->setText(
            tr("Unable to save file."));
        return false;
    }

    editor_->document()->setModified(false);
    statusLabel_->setText(tr("File saved."));

    return true;
}

bool TextEditorWidget::isModified() const
{
    return editor_->document()->isModified();
}

const std::string &TextEditorWidget::currentFilePath() const
{
    return currentFilePath_;
}

void TextEditorWidget::closeEvent(QCloseEvent *event)
{
    if (!isModified())
    {
        event->accept();
        return;
    }

    QMessageBox::StandardButton choice = QMessageBox::question(
        this,
        tr("Unsaved changes"),
        tr("Save changes to %1 before closing?")
            .arg(QString::fromUtf8(
                currentFilePath_.data(),
                static_cast<qsizetype>(currentFilePath_.size()))),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (choice == QMessageBox::Save)
    {
        if (saveFile())
        {
            event->accept();
        }
        else
        {
            event->ignore();
        }

        return;
    }

    if (choice == QMessageBox::Discard)
    {
        editor_->document()->setModified(false);
        event->accept();
        return;
    }

    event->ignore();
}