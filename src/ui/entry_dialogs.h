#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;

class CreateEntryDialog final : public QDialog
{
public:
    enum class Kind
    {
        Directory,
        File
    };

    explicit CreateEntryDialog(Kind kind, const QString &parentPath, QWidget *parent = nullptr);

    Kind kind() const;
    QString parentPath() const;
    QString name() const;
    QString baseName() const;
    QString extension() const;

private:
    void validate();

    QComboBox *kindCombo_;
    QLineEdit *parentEdit_;
    QLineEdit *nameEdit_;
    QLabel *errorLabel_;
    QDialogButtonBox *buttons_;
};

class RenameEntryDialog final : public QDialog
{
public:
    explicit RenameEntryDialog(const QString &currentName, QWidget *parent = nullptr);

    QString baseName() const;
    QString extension() const;

private:
    void validate();

    QLineEdit *baseEdit_;
    QLineEdit *extensionEdit_;
    QLabel *errorLabel_;
    QDialogButtonBox *buttons_;
};

class DeleteConfirmDialog final : public QDialog
{
public:
    explicit DeleteConfirmDialog(const QString &path, QWidget *parent = nullptr);
};
