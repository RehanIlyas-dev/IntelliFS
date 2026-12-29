#include "input_validation.h"

namespace input_validation
{
    QString validateDirectoryName(const QString &name)
    {
        const QString trimmed = name.trimmed();

        if (trimmed.isEmpty() || trimmed == QStringLiteral(".") ||
            trimmed == QStringLiteral("..") || trimmed.contains('/'))
        {
            return QStringLiteral("Enter a directory name without slashes.");
        }

        return QString();
    }

    QString validateFileName(const QString &fullName)
    {
        const QString trimmed = fullName.trimmed();
        const QString nameError = validateDirectoryName(trimmed);

        if (!nameError.isEmpty())
        {
            return QStringLiteral("Enter a file name without slashes.");
        }

        const int dot = trimmed.lastIndexOf('.');

        if (dot <= 0 || dot + 1 >= trimmed.size())
        {
            return QStringLiteral("Enter a file name with an extension, for example main.cpp or notes.txt.");
        }

        const QString extension = trimmed.mid(dot + 1);

        for (QChar character : extension)
        {
            if (!character.isLetterOrNumber() && character != '_' &&
                character != '+' && character != '-')
            {
                return QStringLiteral("Use letters, numbers, '_', '+' or '-' in the extension.");
            }
        }

        return QString();
    }

    QString validatePath(const QString &path)
    {
        if (path.trimmed().isEmpty())
        {
            return QStringLiteral("Enter a path.");
        }

        return QString();
    }

    QString suggestedUniqueName(const QString &desiredName, const QStringList &existingNames)
    {
        if (!existingNames.contains(desiredName, Qt::CaseInsensitive))
        {
            return desiredName;
        }

        const int dot = desiredName.lastIndexOf('.');
        const QString base = dot > 0 ? desiredName.left(dot) : desiredName;
        const QString extension = dot > 0 ? desiredName.mid(dot) : QString();

        for (int number = 1; number < 10000; ++number)
        {
            const QString candidate =
                QStringLiteral("%1 (%2)%3").arg(base).arg(number).arg(extension);

            if (!existingNames.contains(candidate, Qt::CaseInsensitive))
            {
                return candidate;
            }
        }

        return QString();
    }
}
