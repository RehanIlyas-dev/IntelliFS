#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

class QDialogButtonBox;
class QLabel;
class QLineEdit;

class DuplicateNameDialog final : public QDialog
{
public:
    explicit DuplicateNameDialog(const QString &desiredName,
                                 const QString &existingPath,
                                 const QStringList &existingNames,
                                 QWidget *parent = nullptr);

    QString name() const;

private:
    void validate();

    QStringList existingNames_;
    bool isDirectory_;
    QLineEdit *nameEdit_;
    QLabel *errorLabel_;
    QDialogButtonBox *buttons_;
};
