#include "file_properties_dialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

FilePropertiesDialog::FilePropertiesDialog(
    const QString &name,
    const QString &fullPath,
    const QString &type,
    const QString &size,
    const QString &blocks,
    const QString &created,
    const QString &modified,
    const QString &extra,
    const QString &readOnly,
    QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Properties"));
    setMinimumSize(460, 260);

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();

    form->addRow(tr("Name:"), new QLabel(name, this));
    form->addRow(tr("Path:"), new QLabel(fullPath, this));
    form->addRow(tr("Type:"), new QLabel(type, this));
    form->addRow(tr("Size (bytes):"), new QLabel(size, this));
    form->addRow(tr("Blocks:"), new QLabel(blocks, this));
    form->addRow(tr("Created:"), new QLabel(created, this));
    form->addRow(tr("Modified:"), new QLabel(modified, this));

    if (!readOnly.isEmpty())
    {
        form->addRow(tr("Read-only:"), new QLabel(readOnly, this));
    }

    if (!extra.isEmpty())
    {
        form->addRow(new QLabel(extra, this));
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);

    layout->addLayout(form);
    layout->addStretch();
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
}
