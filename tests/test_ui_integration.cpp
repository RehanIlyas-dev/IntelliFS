#include <QApplication>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>

#include <cassert>
#include <iostream>

#include "../src/filesystem/file_system.h"
#include "../src/ui/directory_tree_model.h"
#include "../src/ui/file_list_model.h"
#include "../src/ui/main_window.h"

namespace
{
    QComboBox *comboWithItem(QWidget *parent, const QString &itemText)
    {
        for (QComboBox *combo : parent->findChildren<QComboBox *>())
        {
            if (combo->findText(itemText) >= 0)
            {
                return combo;
            }
        }
        return nullptr;
    }

    QAction *actionWithText(QToolBar *toolBar, const QString &text)
    {
        for (QAction *action : toolBar->actions())
        {
            if (action->text() == text)
            {
                return action;
            }
        }
        return nullptr;
    }

    QPushButton *buttonWithText(QWidget *parent, const QString &text)
    {
        for (QPushButton *button : parent->findChildren<QPushButton *>())
        {
            if (button->text() == text)
            {
                return button;
            }
        }
        return nullptr;
    }

    QStringList visibleNames(QTableView *table)
    {
        QStringList names;
        auto *proxy = qobject_cast<QSortFilterProxyModel *>(table->model());
        assert(proxy != nullptr);

        for (int row = 0; row < proxy->rowCount(); row++)
        {
            names.append(proxy->index(row, 0).data(Qt::DisplayRole).toString());
        }
        return names;
    }

    int rowForName(QTableView *table, const QString &name)
    {
        const QStringList names = visibleNames(table);
        return names.indexOf(name);
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    bool propertiesShown = false;
    QStringList contextMenuTitles;
    int recycleBinDialogs = 0;
    int editorWindows = 0;

    // Close or accept any modal/popup so exec() calls return during the harness.
    auto *closer = new QTimer(&app);
    QObject::connect(closer, &QTimer::timeout, [&]()
                     {
                         if (QWidget *popup = QApplication::activePopupWidget())
                         {
                             if (auto *menu = qobject_cast<QMenu *>(popup))
                             {
                                 contextMenuTitles.clear();
                                 for (QAction *action : menu->actions())
                                 {
                                     contextMenuTitles.append(action->text());
                                 }
                                 menu->close();
                                 return;
                             }
                         }

                         if (QWidget *modal = QApplication::activeModalWidget())
                         {
                             if (auto *box = qobject_cast<QMessageBox *>(modal))
                             {
                                 for (QPushButton *button : box->findChildren<QPushButton *>())
                                 {
                                     if (button->text().contains("Yes") || button->text().contains("OK"))
                                     {
                                         button->click();
                                         return;
                                     }
                                 }
                             }
                             if (qobject_cast<QDialog *>(modal) != nullptr)
                             {
                                 if (modal->windowTitle().contains("Properties"))
                                 {
                                     for (QLabel *label : modal->findChildren<QLabel *>())
                                     {
                                         if (label->text().startsWith("Read-only:"))
                                         {
                                             propertiesShown = true;
                                         }
                                     }
                                 }
                                 if (modal->windowTitle().contains("Recycle Bin") &&
                                     modal->windowTitle().contains("IntelliFS"))
                                 {
                                     recycleBinDialogs++;
                                 }
                                 qobject_cast<QDialog *>(modal)->accept();
                                 return;
                             }
                         }

                         for (QWidget *top : QApplication::topLevelWidgets())
                         {
                             if (top->windowTitle().contains("Text Editor"))
                             {
                                 editorWindows++;
                                 top->close();
                                 break;
                             }
                         }
                     });
    closer->start(10);

    FileSystem fs(32);
    assert(fs.createDirectory("/Root", "Docs") != nullptr);
    assert(fs.createFile("/Root/Docs", "a", ".txt", "hello") != nullptr);
    assert(fs.createFile("/Root/Docs", "b", ".cpp", "int main(){}") != nullptr);
    assert(fs.createFile("/Root/Docs", "c", ".log", "log line") != nullptr);
    assert(fs.createSymbolicLink("/Root/Docs", "shortcut", "/Root/Docs/a.txt"));

    MainWindow window(fs);
    window.show();

    auto *tree = window.findChild<QTreeView *>();
    auto *table = window.findChild<QTableView *>();
    auto *toolBar = window.findChild<QToolBar *>();
    assert(tree != nullptr && table != nullptr && toolBar != nullptr);

    auto *sortCombo = comboWithItem(&window, QStringLiteral("Sort: Name"));
    auto *viewCombo = comboWithItem(&window, QStringLiteral("Search Results"));
    auto *categoryCombo = comboWithItem(&window, QStringLiteral("Code"));
    auto *extensionCombo = comboWithItem(&window, QStringLiteral("All extensions"));
    assert(sortCombo != nullptr && viewCombo != nullptr &&
           categoryCombo != nullptr && extensionCombo != nullptr);

    QLineEdit *searchEdit = nullptr;

    for (QLineEdit *edit : window.findChildren<QLineEdit *>())
    {
        if (edit->placeholderText().contains("Search"))
        {
            searchEdit = edit;
        }
    }
    assert(searchEdit != nullptr);

    auto *treeModel = qobject_cast<DirectoryTreeModel *>(tree->model());
    Directory *docs = fs.findDirectory("/Root/Docs");
    assert(treeModel != nullptr && docs != nullptr);

    tree->setCurrentIndex(treeModel->indexForDirectory(docs));
    QApplication::processEvents();
    assert(visibleNames(table).size() == 4);

    // Sorting by Size then toggling order.
    sortCombo->setCurrentIndex(FileListModel::SizeColumn);
    QApplication::processEvents();
    assert(visibleNames(table).first() == "shortcut");
    actionWithText(toolBar, QStringLiteral("Ascending"))->trigger();
    QApplication::processEvents();
    assert(visibleNames(table).last() == "shortcut");

    // Extension filter.
    extensionCombo->setCurrentIndex(extensionCombo->findData(QStringLiteral(".cpp")));
    QApplication::processEvents();
    assert(visibleNames(table) == QStringList(QStringLiteral("b.cpp")));
    extensionCombo->setCurrentIndex(0);
    QApplication::processEvents();
    assert(visibleNames(table).size() == 4);

    // Category view.
    viewCombo->setCurrentIndex(1);
    QApplication::processEvents();
    assert(visibleNames(table).size() == 2 &&
           visibleNames(table).contains(QStringLiteral("a.txt")) &&
           visibleNames(table).contains(QStringLiteral("c.log")));
    categoryCombo->setCurrentIndex(categoryCombo->findText(QStringLiteral("Code")));
    QApplication::processEvents();
    assert(visibleNames(table) == QStringList(QStringLiteral("b.cpp")));
    categoryCombo->setCurrentIndex(categoryCombo->findText(QStringLiteral("Data")));
    QApplication::processEvents();
    assert(visibleNames(table).isEmpty());

    // Search and Clear.
    searchEdit->setText(QStringLiteral("a"));
    buttonWithText(&window, QStringLiteral("Search"))->click();
    QApplication::processEvents();
    assert(viewCombo->currentIndex() == 2);
    assert(visibleNames(table).contains(QStringLiteral("a.txt")));
    buttonWithText(&window, QStringLiteral("Clear"))->click();
    QApplication::processEvents();
    assert(viewCombo->currentIndex() == 0);
    assert(visibleNames(table).size() == 4);

    // Properties dialog and context menu.
    const int row = rowForName(table, QStringLiteral("a.txt"));
    assert(row >= 0);
    table->selectRow(row);
    QApplication::processEvents();
    actionWithText(toolBar, QStringLiteral("Properties"))->trigger();
    QApplication::processEvents();
    assert(propertiesShown);

    emit table->customContextMenuRequested(
        table->visualRect(table->model()->index(row, 0)).center());
    QApplication::processEvents();
    assert(contextMenuTitles.contains(QStringLiteral("Properties")) &&
           contextMenuTitles.contains(QStringLiteral("Toggle Read-only")));

    // Move to Bin and Recycle Bin dialog.
    actionWithText(toolBar, QStringLiteral("Move to Bin"))->trigger();
    QApplication::processEvents();
    assert(visibleNames(table).size() == 3);
    assert(!visibleNames(table).contains(QStringLiteral("a.txt")));
    actionWithText(toolBar, QStringLiteral("Recycle Bin"))->trigger();
    QApplication::processEvents();
    assert(recycleBinDialogs == 1);

    // Open Editor on an existing file.
    const int cppRow = rowForName(table, QStringLiteral("b.cpp"));
    assert(cppRow >= 0);
    table->selectRow(cppRow);
    QApplication::processEvents();
    actionWithText(toolBar, QStringLiteral("Open Editor"))->trigger();
    for (QWidget *top : QApplication::topLevelWidgets())
    {
        if (top->windowTitle().contains("Text Editor"))
        {
            editorWindows++;
            top->close();
            break;
        }
    }
    QApplication::processEvents();
    assert(editorWindows >= 1);

    closer->stop();
    std::cout << "M8.1 UI integration checks OK\n";
    return 0;
}
