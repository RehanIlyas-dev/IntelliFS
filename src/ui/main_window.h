#pragma once

#include <QWidget>
#include <string>

class FileSystem;
class QLabel;
class QLineEdit;
class QPushButton;
class TextEditorWidget;

class MainWindow final : public QWidget
{
public:
    explicit MainWindow(FileSystem &fileSystem, QWidget *parent = nullptr);

private:
    void openEditor();

    FileSystem &fileSystem_;
    QLineEdit *filePathEdit_;
    QLabel *statusLabel_;
    TextEditorWidget *editor_;
};
