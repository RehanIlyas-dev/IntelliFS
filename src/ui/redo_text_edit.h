#pragma once

#include <QKeyEvent>
#include <QPlainTextEdit>

// A multiline editor that explicitly supports Ctrl+Y and Ctrl+Shift+Z redo.
class RedoTextEdit final : public QPlainTextEdit
{
public:
    explicit RedoTextEdit(QWidget *parent = nullptr)
        : QPlainTextEdit(parent)
    {
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        const Qt::KeyboardModifiers modifiers = event->modifiers();

        const bool controlY =
            event->key() == Qt::Key_Y &&
            modifiers.testFlag(Qt::ControlModifier) &&
            !modifiers.testFlag(Qt::AltModifier) &&
            !modifiers.testFlag(Qt::MetaModifier);

        const bool controlShiftZ =
            event->key() == Qt::Key_Z &&
            modifiers.testFlag(Qt::ControlModifier) &&
            modifiers.testFlag(Qt::ShiftModifier) &&
            !modifiers.testFlag(Qt::AltModifier) &&
            !modifiers.testFlag(Qt::MetaModifier);

        if (controlY || controlShiftZ)
        {
            redo();
            event->accept();
            return;
        }

        QPlainTextEdit::keyPressEvent(event);
    }
};
