#include "duplicate_name_dialog.h"
#include "input_validation.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

DuplicateNameDialog::DuplicateNameDialog(const QString &desiredName,
                                         const QString &existingPath,
                                         const QStringList &existingNames,
                                         QWidget *parent)
    : QDialog(parent),
      existingNames_(existingNames),
      isDirectory_(!desiredName.contains('.')),
      nameEdit_(new QLineEdit(this)),
      errorLabel_(new QLabel(this)),
      buttons_(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(tr("Name Already Used"));
    setMinimumSize(520, 180);

    const QString suggestion =
        input_validation::suggestedUniqueName(desiredName, existingNames);
    nameEdit_->setText(suggestion);

    auto *form = new QFormLayout();
    form->addRow(new QLabel(
        tr("An entry named '%1' already exists at '%2'.")
            .arg(desiredName, existingPath),
        this));
    form->addRow(tr("New name:"), nameEdit_);

    errorLabel_->setVisible(false);
    errorLabel_->setStyleSheet(QStringLiteral("color: #b00020;"));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errorLabel_);
    layout->addWidget(buttons_);

    connect(nameEdit_, &QLineEdit::textChanged, this, &DuplicateNameDialog::validate);
    connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    validate();
    nameEdit_->setFocus();
    nameEdit_->selectAll();
}

QString DuplicateNameDialog::name() const
{
    return nameEdit_->text().trimmed();
}

void DuplicateNameDialog::validate()
{
    QString error = isDirectory_
                        ? input_validation::validateDirectoryName(name())
                        : input_validation::validateFileName(name());

    if (error.isEmpty() && existingNames_.contains(name(), Qt::CaseInsensitive))
    {
        error = tr("That name is also already used.");
    }

    errorLabel_->setText(error);
    errorLabel_->setVisible(!error.isEmpty());
    buttons_->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty());
}
