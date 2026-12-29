#include "error_reporter.h"

#include "../filesystem/file_system_errors.h"

#include <QMessageBox>

namespace ErrorReporter
{
    QString messageFor(const FileSystemException &error)
    {
        const QString detail = QString::fromUtf8(error.what());

        switch (error.kind())
        {
            case ErrorKind::DiskFull:
                return detail + QStringLiteral("\n\nDelete unused files or empty the Recycle Bin to free blocks.");
            case ErrorKind::DuplicateName:
                return detail + QStringLiteral("\n\nChoose another name for the entry.");
            case ErrorKind::InvalidPath:
                return detail + QStringLiteral("\n\nCheck the path and entry name, then try again.");
            case ErrorKind::PermissionDenied:
                return detail + QStringLiteral("\n\nUse Toggle Read-only in the context menu to allow changes.");
            case ErrorKind::NotFound:
                return detail + QStringLiteral("\n\nThe entry may have been moved or deleted.");
            case ErrorKind::CorruptState:
                return detail + QStringLiteral("\n\nThe save files were left untouched so you can recover them.");
            default:
                return detail;
        }
    }

    void show(QWidget *parent, const FileSystemException &error)
    {
        QString title;

        switch (error.kind())
        {
            case ErrorKind::DiskFull:
                title = QObject::tr("Disk Full");
                break;
            case ErrorKind::DuplicateName:
                title = QObject::tr("Name Already Used");
                break;
            case ErrorKind::InvalidPath:
                title = QObject::tr("Invalid Path");
                break;
            case ErrorKind::PermissionDenied:
                title = QObject::tr("Read-only Entry");
                break;
            case ErrorKind::NotFound:
                title = QObject::tr("Entry Not Found");
                break;
            case ErrorKind::CorruptState:
                title = QObject::tr("Save State Damaged");
                break;
            default:
                title = QObject::tr("Operation Failed");
                break;
        }

        QMessageBox::warning(parent, title, messageFor(error));
    }

    void showGeneric(QWidget *parent, const QString &message)
    {
        QMessageBox::warning(
            parent, QObject::tr("Operation Failed"),
            message.isEmpty() ? QObject::tr("The operation could not be completed.") : message);
    }
}
