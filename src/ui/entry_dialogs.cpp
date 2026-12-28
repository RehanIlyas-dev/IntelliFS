#include "entry_dialogs.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

CreateEntryDialog::CreateEntryDialog(Kind kind, const QString &parentPath, QWidget *parent)
    : QDialog(parent),
      kindCombo_(new QComboBox(this)),
      parentEdit_(new QLineEdit(parentPath, this)),
      nameEdit_(new QLineEdit(this)),
      errorLabel_(new QLabel(this)),
      buttons_(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(QObject::tr("Create Directory or File"));
    setMinimumSize(520, 200);

    kindCombo_->addItem(QObject::tr("Directory"), static_cast<int>(Kind::Directory));
    kindCombo_->addItem(QObject::tr("File"), static_cast<int>(Kind::File));
    kindCombo_->setCurrentIndex(static_cast<int>(kind));
    nameEdit_->setPlaceholderText(
        kind == Kind::File ? QObject::tr("main.cpp") : QObject::tr("Documents"));

    auto *form = new QFormLayout();
    form->addRow(QObject::tr("Type:"), kindCombo_);
    form->addRow(QObject::tr("Parent path:"), parentEdit_);
    form->addRow(QObject::tr("Name:"), nameEdit_);

    errorLabel_->setVisible(false);
    errorLabel_->setStyleSheet(QStringLiteral("color: #b00020;"));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errorLabel_);
    layout->addWidget(buttons_);

    connect(kindCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int)
            { validate(); });
    connect(parentEdit_, &QLineEdit::textChanged, this, &CreateEntryDialog::validate);
    connect(nameEdit_, &QLineEdit::textChanged, this, &CreateEntryDialog::validate);
    connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    validate();
    nameEdit_->setFocus();
    nameEdit_->selectAll();
}

CreateEntryDialog::Kind CreateEntryDialog::kind() const
{
    return static_cast<Kind>(kindCombo_->currentData().toInt());
}

QString CreateEntryDialog::parentPath() const
{
    return parentEdit_->text().trimmed();
}

QString CreateEntryDialog::name() const
{
    return nameEdit_->text().trimmed();
}

QString CreateEntryDialog::baseName() const
{
    const QString fullName = name();

    if (kind() != Kind::File)
    {
        return fullName;
    }

    return fullName.left(fullName.lastIndexOf('.'));
}

QString CreateEntryDialog::extension() const
{
    const QString fullName = name();

    if (kind() != Kind::File)
    {
        return QString();
    }

    return fullName.mid(fullName.lastIndexOf('.'));
}

void CreateEntryDialog::validate()
{
    QString error;

    if (parentPath().isEmpty())
    {
        error = QObject::tr("Enter a parent directory path.");
    }
    else
    {
        const QString value = name();

        if (value.isEmpty() || value == QStringLiteral(".") || value == QStringLiteral("..") ||
            value.contains('/'))
        {
            error = QObject::tr("Enter a name without slashes.");
        }
        else if (kind() == Kind::File)
        {
            const int dot = value.lastIndexOf('.');
            const bool hasBase = dot > 0 && dot + 1 < value.size();
            bool validExtension = hasBase;

            if (hasBase)
            {
                const QString extension = value.mid(dot + 1);

                for (QChar character : extension)
                {
                    if (!character.isLetterOrNumber() && character != '_' &&
                        character != '+' && character != '-')
                    {
                        validExtension = false;
                        break;
                    }
                }
            }

            if (!validExtension)
            {
                error = QObject::tr(
                    "Enter a file name with an extension, for example main.cpp or notes.txt.");
            }
        }
    }

    errorLabel_->setText(error);
    errorLabel_->setVisible(!error.isEmpty());
    buttons_->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty());
}

RenameEntryDialog::RenameEntryDialog(const QString &currentName, QWidget *parent)
    : QDialog(parent),
      baseEdit_(new QLineEdit(this)),
      extensionEdit_(new QLineEdit(this)),
      errorLabel_(new QLabel(this)),
      buttons_(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(QObject::tr("Rename File"));
    setMinimumSize(460, 170);

    const int dot = currentName.lastIndexOf('.');
    baseEdit_->setText(dot > 0 ? currentName.left(dot) : currentName);
    extensionEdit_->setText(dot > 0 ? currentName.mid(dot) : QString());

    auto *form = new QFormLayout();
    form->addRow(QObject::tr("Name:"), baseEdit_);
    form->addRow(QObject::tr("Extension:"), extensionEdit_);

    errorLabel_->setVisible(false);
    errorLabel_->setStyleSheet(QStringLiteral("color: #b00020;"));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errorLabel_);
    layout->addWidget(buttons_);

    connect(baseEdit_, &QLineEdit::textChanged, this, &RenameEntryDialog::validate);
    connect(extensionEdit_, &QLineEdit::textChanged, this, &RenameEntryDialog::validate);
    connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    validate();
    baseEdit_->setFocus();
    baseEdit_->selectAll();
}

QString RenameEntryDialog::baseName() const
{
    return baseEdit_->text().trimmed();
}

QString RenameEntryDialog::extension() const
{
    return extensionEdit_->text().trimmed();
}

void RenameEntryDialog::validate()
{
    QString error;
    const QString base = baseName();
    const QString extensionValue = extension();

    if (base.isEmpty() || base == QStringLiteral(".") || base == QStringLiteral("..") ||
        base.contains('/'))
    {
        error = QObject::tr("Enter a valid name without slashes.");
    }
    else if (extensionValue.size() < 2 || !extensionValue.startsWith('.') ||
             extensionValue.contains('/') || extensionValue.contains(' '))
    {
        error = QObject::tr("Enter an extension starting with a dot, for example .txt.");
    }

    errorLabel_->setText(error);
    errorLabel_->setVisible(!error.isEmpty());
    buttons_->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty());
}

DeleteConfirmDialog::DeleteConfirmDialog(const QString &path, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QObject::tr("Confirm Delete"));
    setMinimumSize(520, 140);

    auto *pathEdit = new QLineEdit(path, this);
    pathEdit->setReadOnly(true);

    auto *form = new QFormLayout();
    form->addRow(QObject::tr("Delete:"), pathEdit);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("Delete"));

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QObject::tr("This deletion can be undone."), this));
    layout->addLayout(form);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pathEdit->setFocus();
}
