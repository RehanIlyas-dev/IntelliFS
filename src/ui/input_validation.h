#pragma once

#include <QString>
#include <QStringList>

namespace input_validation
{
    QString validateDirectoryName(const QString &name);
    QString validateFileName(const QString &fullName);
    QString validatePath(const QString &path);
    QString suggestedUniqueName(const QString &desiredName, const QStringList &existingNames);
}
