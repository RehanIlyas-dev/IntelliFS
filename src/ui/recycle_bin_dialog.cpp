#include "recycle_bin_dialog.h"

#include "../core/linked_list.h"
#include "../filesystem/directory.h"
#include "../filesystem/file_node.h"
#include "../filesystem/file_system.h"
#include "style_icons.h"

#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTreeWidget>
#include <QVBoxLayout>

RecycleBinDialog::RecycleBinDialog(FileSystem &fileSystem, QWidget *parent)
    : QDialog(parent),
      fileSystem_(fileSystem),
      entriesTree_(new QTreeWidget(this)),
      summaryLabel_(new QLabel(this)),
      restoreButton_(new QPushButton(tr("Restore Selected"), this)),
      emptyButton_(new QPushButton(tr("Empty Recycle Bin"), this))
{
    setWindowTitle(tr("IntelliFS - Recycle Bin"));
    resize(900, 520);

    entriesTree_->setColumnCount(5);
    entriesTree_->setHeaderLabels(
        {tr("Name"), tr("Original Location"), tr("Type"), tr("Size"), tr("Blocks")});
    entriesTree_->setAlternatingRowColors(true);
    entriesTree_->setSelectionMode(QAbstractItemView::SingleSelection);
    entriesTree_->setUniformRowHeights(true);
    entriesTree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    entriesTree_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    entriesTree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    entriesTree_->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    entriesTree_->header()->setSectionResizeMode(4, QHeaderView::ResizeToContents);

    auto *buttonRow = new QHBoxLayout();
    auto *closeButton = new QPushButton(tr("Close"), this);
    buttonRow->addWidget(restoreButton_);
    buttonRow->addWidget(emptyButton_);
    buttonRow->addStretch();
    buttonRow->addWidget(closeButton);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(summaryLabel_);
    layout->addWidget(entriesTree_, 1);
    layout->addLayout(buttonRow);

    restoreButton_->setEnabled(false);
    connect(entriesTree_, &QTreeWidget::itemSelectionChanged, this,
            [this]()
            {
                restoreButton_->setEnabled(!entriesTree_->selectedItems().isEmpty());
            });
    connect(restoreButton_, &QPushButton::clicked, this,
            [this]() { restoreSelected(); });
    connect(emptyButton_, &QPushButton::clicked, this,
            [this]() { emptyBin(); });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    refreshEntries();
}

void RecycleBinDialog::refreshEntries()
{
    entriesTree_->clear();

    const Directory *root = fileSystem_.recycleBinRoot();
    if (root != nullptr)
    {
        appendDirectory(root, QStringLiteral("/RecycleBin"), nullptr);
    }

    const int count = fileSystem_.recycleBinEntryCount();
    summaryLabel_->setText(
        tr("%1 file(s) in the Recycle Bin. Empty directories are preserved too. Stored files keep their disk blocks until restored or permanently deleted.")
            .arg(count));
    // Empty may still be useful when restores have left empty folder nodes.
    emptyButton_->setEnabled(
        root != nullptr &&
        (root->firstChild != nullptr || (root->files != nullptr && !root->files->isEmpty())));
    restoreButton_->setEnabled(false);
    entriesTree_->expandAll();
}

void RecycleBinDialog::appendDirectory(const Directory *directory,
                                      const QString &binDirectoryPath,
                                      QTreeWidgetItem *parentItem)
{
    if (directory == nullptr)
    {
        return;
    }

    if (directory->files != nullptr)
    {
        directory->files->forEach(
            [&](const FileNode &file)
            {
                const QString fileName =
                    QString::fromStdString(file.name + file.extension);
                const QString binPath = binDirectoryPath + "/" + fileName;
                const QString originalPath =
                    binPath.mid(QStringLiteral("/RecycleBin").size());
                const QString fileType = file.extension.empty()
                                             ? tr("(none)")
                                             : QString::fromStdString(file.extension);

                auto *item = new QTreeWidgetItem(
                    QStringList{fileName,
                                originalPath,
                                fileType,
                                QString::number(file.size),
                                QString::number(file.blockCount)});
                item->setIcon(0, style_icons::icon(style_icons::Role::File));
                item->setData(0, Qt::UserRole, binPath);

                if (parentItem != nullptr)
                {
                    parentItem->addChild(item);
                }
                else
                {
                    entriesTree_->addTopLevelItem(item);
                }
            });
    }

    for (Directory *child = directory->firstChild;
         child != nullptr;
         child = child->nextSibling)
    {
        const QString directoryName = QString::fromStdString(child->name);
        const QString childBinPath = binDirectoryPath + "/" + directoryName;
        const QString originalPath =
            childBinPath.mid(QStringLiteral("/RecycleBin").size());

        auto *item = new QTreeWidgetItem(
            QStringList{directoryName,
                        originalPath,
                        tr("Directory"),
                        QStringLiteral("—"),
                        QStringLiteral("—")});
        item->setIcon(0, style_icons::icon(style_icons::Role::Directory));
        item->setData(0, Qt::UserRole, childBinPath);

        if (parentItem != nullptr)
        {
            parentItem->addChild(item);
        }
        else
        {
            entriesTree_->addTopLevelItem(item);
        }

        appendDirectory(child, childBinPath, item);
    }
}

void RecycleBinDialog::restoreSelected()
{
    const QList<QTreeWidgetItem *> selected = entriesTree_->selectedItems();
    if (selected.isEmpty())
    {
        return;
    }

    const QString binPath = selected.front()->data(0, Qt::UserRole).toString();
    if (binPath.isEmpty())
    {
        return;
    }

    if (fileSystem_.restoreFromRecycleBin(binPath.toStdString()))
    {
        QMessageBox::information(
            this,
            tr("Recycle Bin"),
            tr("The selected item was restored to its original location."));
        refreshEntries();
    }
    else
    {
        const std::string detail = fileSystem_.lastErrorText();
        const QString message =
            detail.empty()
                ? tr("The item could not be restored. Its original location may be occupied or its parent directory may be unavailable.")
                : QString::fromUtf8(detail);
        QMessageBox::warning(this, tr("Restore Failed"), message);
    }
}

void RecycleBinDialog::emptyBin()
{
    const Directory *root = fileSystem_.recycleBinRoot();
    if (root == nullptr || root->firstChild == nullptr)
    {
        refreshEntries();
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Empty Recycle Bin"),
        tr("Permanently delete every item in the Recycle Bin? This will release their virtual disk blocks and cannot be undone."),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (answer != QMessageBox::Yes)
    {
        return;
    }

    if (fileSystem_.emptyRecycleBin())
    {
        QMessageBox::information(
            this,
            tr("Recycle Bin"),
            tr("The Recycle Bin is now empty."));
        refreshEntries();
    }
    else
    {
        QMessageBox::warning(
            this,
            tr("Empty Recycle Bin"),
            tr("The Recycle Bin could not be emptied completely."));
        refreshEntries();
    }
}
