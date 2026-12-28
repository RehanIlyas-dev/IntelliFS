#pragma once

#include <QIcon>
#include <QStyle>

namespace style_icons
{
    enum class Role
    {
        Directory,
        File,
        Link,
        OpenEditor,
        CreateDirectory,
        CreateFile,
        Delete,
        Rename,
        Copy,
        Move,
        CreateLink,
        DeleteLink,
        Properties,
        Undo,
        Redo,
        SortAscending,
        SortDescending
    };

    QIcon icon(Role role);
}
