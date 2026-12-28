#include "advanced_filter_dialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

AdvancedFilterDialog::AdvancedFilterDialog(const QString &currentDirectoryPath, QWidget *parent)
    : QDialog(parent),
      nameEdit_(new QLineEdit(this)),
      extensionEdit_(new QLineEdit(this)),
      categoryCombo_(new QComboBox(this)),
      minSizeSpin_(new QSpinBox(this)),
      maxSizeSpin_(new QSpinBox(this)),
      scopeCombo_(new QComboBox(this)),
      rootPathEdit_(new QLineEdit(currentDirectoryPath, this)),
      errorLabel_(new QLabel(this)),
      buttons_(new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this))
{
    setWindowTitle(tr("Advanced Filter"));
    setMinimumSize(520, 280);

    categoryCombo_->addItems({tr("Any"), tr("Code"), tr("Text"), tr("Data"), tr("Web"), tr("Other"), tr("Links")});
    scopeCombo_->addItem(tr("Whole disk"), QStringLiteral("/Root"));
    scopeCombo_->addItem(tr("Current directory subtree"), currentDirectoryPath);

    minSizeSpin_->setRange(0, 1000000000);
    maxSizeSpin_->setRange(-1, 1000000000);
    maxSizeSpin_->setSpecialValueText(tr("No limit"));
    maxSizeSpin_->setValue(-1);

    auto *form = new QFormLayout();
    form->addRow(tr("Name contains:"), nameEdit_);
    form->addRow(tr("Extension:"), extensionEdit_);
    form->addRow(tr("Category:"), categoryCombo_);
    form->addRow(tr("Minimum size (bytes):"), minSizeSpin_);
    form->addRow(tr("Maximum size (bytes):"), maxSizeSpin_);
    form->addRow(tr("Search scope:"), scopeCombo_);
    form->addRow(tr("Root path:"), rootPathEdit_);

    errorLabel_->setVisible(false);
    errorLabel_->setStyleSheet(QStringLiteral("color: #b00020;"));

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(errorLabel_);
    layout->addWidget(buttons_);

    connect(scopeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int)
            { rootPathEdit_->setText(scopeCombo_->currentData().toString()); validate(); });
    connect(nameEdit_, &QLineEdit::textChanged, this, &AdvancedFilterDialog::validate);
    connect(extensionEdit_, &QLineEdit::textChanged, this, &AdvancedFilterDialog::validate);
    connect(minSizeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &AdvancedFilterDialog::validate);
    connect(maxSizeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &AdvancedFilterDialog::validate);
    connect(rootPathEdit_, &QLineEdit::textChanged, this, &AdvancedFilterDialog::validate);
    connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    validate();
}

FileFilterSpec AdvancedFilterDialog::filterSpec() const
{
    FileFilterSpec spec;
    spec.name = nameEdit_->text().trimmed();
    spec.extension = extensionEdit_->text().trimmed();
    if (spec.extension.startsWith('.'))
    {
        spec.extension = spec.extension.mid(1);
    }
    spec.category = categoryCombo_->currentText();
    spec.rootPath = rootPathEdit_->text().trimmed();
    spec.minSize = minSizeSpin_->value();
    spec.maxSize = maxSizeSpin_->value();
    return spec;
}

void AdvancedFilterDialog::validate()
{
    QString error;

    if (rootPathEdit_->text().trimmed().isEmpty())
    {
        error = tr("Enter a root path.");
    }
    else if (maxSizeSpin_->value() >= 0 && minSizeSpin_->value() > maxSizeSpin_->value())
    {
        error = tr("Minimum size cannot be greater than maximum size.");
    }

    errorLabel_->setText(error);
    errorLabel_->setVisible(!error.isEmpty());
    buttons_->button(QDialogButtonBox::Ok)->setEnabled(error.isEmpty());
}
