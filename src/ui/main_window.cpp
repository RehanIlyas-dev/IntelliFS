#include "main_window.h"

#include "../filesystem/file_system.h"
#include "text_editor_widget.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

MainWindow::MainWindow(FileSystem &fileSystem, QWidget *parent)
    : QWidget(parent),
      fileSystem_(fileSystem),
      filePathEdit_(new QLineEdit("/Root/Documents/notes.txt", this)),
      statusLabel_(new QLabel(this)),
      editor_(nullptr)
{
    auto *layout = new QVBoxLayout(this);
    auto *pathRow = new QHBoxLayout();

    pathRow->addWidget(new QLabel(tr("File path:"), this));
    pathRow->addWidget(filePathEdit_, 1);

    auto *openButton = new QPushButton(tr("Open Text Editor"), this);

    layout->addLayout(pathRow);
    layout->addWidget(openButton);
    layout->addWidget(statusLabel_);
    layout->addStretch();

    statusLabel_->setText(tr("Enter a .txt path and open the editor."));

    connect(
        openButton,
        &QPushButton::clicked,
        this,
        [this]()
        {
            openEditor();
        });
}

void MainWindow::openEditor()
{
    const std::string path = filePathEdit_->text().toStdString();

    if (editor_ == nullptr)
    {
        editor_ = new TextEditorWidget(fileSystem_, path, this);
        editor_->setWindowFlag(Qt::Window);

        editor_->show();
        editor_->raise();

        if (editor_->currentFilePath().empty())
        {
            statusLabel_->setText(
                tr("Could not open file. Only .txt files are supported."));
            return;
        }
    }
    else
    {
        editor_->show();
        editor_->raise();

        if (editor_->isModified() && editor_->currentFilePath() != path)
        {
            statusLabel_->setText(
                tr("Save or discard current changes before opening another file."));
            return;
        }

        if (!editor_->openFile(path))
        {
            statusLabel_->setText(
                tr("Could not open file. Check the path and extension."));
            return;
        }
    }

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
