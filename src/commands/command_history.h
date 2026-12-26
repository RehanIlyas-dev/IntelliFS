#pragma once

#include "command.h"
#include "../core/stack.h"

#include <memory>

class CommandHistory
{
private:
    Stack<std::shared_ptr<Command>> undoStack_;
    Stack<std::shared_ptr<Command>> redoStack_;

public:
    // Execute a command and remember it only when it succeeds.
    bool executeCommand(const std::shared_ptr<Command> &command)
    {
        if (command == nullptr || !command->execute())
        {
            return false;
        }

        undoStack_.push(command);
        redoStack_.clear();

        return true;
    }

    bool undo()
    {
        if (undoStack_.isEmpty())
        {
            return false;
        }

        std::shared_ptr<Command> command = undoStack_.top();

        if (!command->undo())
        {
            return false;
        }

        undoStack_.pop();
        redoStack_.push(command);

        return true;
    }

    bool redo()
    {
        if (redoStack_.isEmpty())
        {
            return false;
        }

        std::shared_ptr<Command> command = redoStack_.top();

        if (!command->execute())
        {
            return false;
        }

        redoStack_.pop();
        undoStack_.push(command);

        return true;
    }

    bool canUndo() const
    {
        return !undoStack_.isEmpty();
    }

    bool canRedo() const
    {
        return !redoStack_.isEmpty();
    }

    int undoCount() const
    {
        return undoStack_.size();
    }

    int redoCount() const
    {
        return redoStack_.size();
    }

    void clear()
    {
        undoStack_.clear();
        redoStack_.clear();
    }
};
