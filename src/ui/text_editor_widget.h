#pragma once

#include <QWidget>
#include <string>

class CodeSyntaxHighlighter;
class FileSystem;
class QCloseEvent;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QString;

class TextEditorWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit TextEditorWidget(FileSystem &fileSystem, const std::string &filePath, QWidget *parent = nullptr);

    bool openFile(const std::string &filePath);
    bool saveFile();
    void clearOpenFile();

    QString statusText() const;
    bool isModified() const;
    const std::string &currentFilePath() const;

signals:
    void fileSaved();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    FileSystem &fileSystem_;
    std::string currentFilePath_;

    QPlainTextEdit *editor_;
    CodeSyntaxHighlighter *highlighter_;
    QLabel *filePathLabel_;
    QLabel *statusLabel_;
    QPushButton *saveButton_;
};