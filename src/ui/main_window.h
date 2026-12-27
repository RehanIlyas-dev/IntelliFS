#pragma once

#include <QWidget>
#include <QString>
#include <string>

#include "../commands/command_history.h"

class FileSystem;
class QCloseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class TextEditorWidget;

class MainWindow final : public QWidget
{
public:
    explicit MainWindow(FileSystem &fileSystem, QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openEditor();
    void createDirectory();
    void createFile();
    void deleteFile();
    void renameFile();
    void copyFile();
    void moveFile();
    void createSymbolicLink();
    void deleteSymbolicLink();
    void undoOperation();
    void redoOperation();
    void showCommandResult(
        bool success,
        const QString &successMessage,
        const QString &failureMessage = QStringLiteral("Operation failed. Check the file path, name and available disk space."));

    FileSystem &fileSystem_;
    CommandHistory commandHistory_;
    QLineEdit *filePathEdit_;
    QLabel *statusLabel_;
    TextEditorWidget *editor_;
};
