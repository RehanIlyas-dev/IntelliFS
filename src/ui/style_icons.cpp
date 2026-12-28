#include "style_icons.h"

#include <QApplication>

namespace style_icons
{
    QIcon icon(Role role)
    {
        QStyle::StandardPixmap pixmap = QStyle::SP_FileIcon;

        switch (role)
        {
            case Role::Directory:
                pixmap = QStyle::SP_DirIcon;
                break;
            case Role::File:
            case Role::CreateFile:
                pixmap = QStyle::SP_FileIcon;
                break;
            case Role::Link:
            case Role::CreateLink:
                pixmap = QStyle::SP_FileLinkIcon;
                break;
            case Role::OpenEditor:
                pixmap = QStyle::SP_DialogOpenButton;
                break;
            case Role::CreateDirectory:
                pixmap = QStyle::SP_FileDialogNewFolder;
                break;
            case Role::Delete:
            case Role::DeleteLink:
                pixmap = QStyle::SP_TrashIcon;
                break;
            case Role::Rename:
                pixmap = QStyle::SP_DialogResetButton;
                break;
            case Role::Copy:
                pixmap = QStyle::SP_DialogSaveButton;
                break;
            case Role::Move:
                pixmap = QStyle::SP_ArrowRight;
                break;
            case Role::Properties:
                pixmap = QStyle::SP_MessageBoxInformation;
                break;
            case Role::Undo:
                pixmap = QStyle::SP_ArrowBack;
                break;
            case Role::Redo:
                pixmap = QStyle::SP_ArrowForward;
                break;
            case Role::SortAscending:
                pixmap = QStyle::SP_ArrowUp;
                break;
            case Role::SortDescending:
                pixmap = QStyle::SP_ArrowDown;
                break;
        }

        return QApplication::style()->standardIcon(pixmap);
    }
}
