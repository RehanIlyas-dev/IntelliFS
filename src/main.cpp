#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QStandardPaths>

#include <string>

#include "filesystem/file_system.h"
#include "ui/main_window.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("IntelliFS");

    const QString dataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDirectory.isEmpty() || !QDir().mkpath(dataDirectory))
    {
        QMessageBox::critical(
            nullptr, QObject::tr("IntelliFS Storage Error"),
            QObject::tr("Could not create the application's save-data directory."));
        return 1;
    }

    const QString metadataPath =
        QDir(dataDirectory).filePath(QStringLiteral("filesystem.meta"));
    const QString blockContentsPath =
        QDir(dataDirectory).filePath(QStringLiteral("disk.blocks"));
    const bool hasSavedState =
        QFileInfo::exists(metadataPath) ||
        QFileInfo::exists(metadataPath + QStringLiteral(".bak")) ||
        QFileInfo::exists(blockContentsPath) ||
        QFileInfo::exists(blockContentsPath + QStringLiteral(".bak"));

    FileSystem fileSystem(32);
    bool recoveredFromBackup = false;
    std::string persistenceError;
    if (hasSavedState)
    {
        if (!fileSystem.loadState(
                metadataPath.toStdString(), blockContentsPath.toStdString(),
                &recoveredFromBackup, &persistenceError))
        {
            QMessageBox::critical(
                nullptr, QObject::tr("IntelliFS Recovery Failed"),
                QObject::tr("The saved state could not be restored. The save files "
                             "have been left untouched.\n\n%1")
                    .arg(QString::fromStdString(persistenceError)));
            return 1;
        }
        if (recoveredFromBackup)
        {
            QMessageBox::warning(
                nullptr, QObject::tr("IntelliFS Recovered"),
                QObject::tr("The primary save was damaged. IntelliFS restored "
                             "the previous verified backup."));
        }
    }
    else
    {
        // Seed example files only on the first launch.
        fileSystem.createDirectory("/Root", "Documents");
        fileSystem.createFile(
            "/Root/Documents", "notes", ".txt", "Hello from IntelliFS.");
    }

    MainWindow window(fileSystem);
    window.setPersistenceFiles(
        metadataPath.toStdString(), blockContentsPath.toStdString());
    window.setWindowTitle("IntelliFS");
    window.resize(1000, 650);
    window.show();

    return app.exec();
}
