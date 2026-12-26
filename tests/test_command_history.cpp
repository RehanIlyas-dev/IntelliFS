#include <cassert>
#include <iostream>
#include <memory>
#include <string>

#include "../src/commands/command_history.h"
#include "../src/commands/create_file_command.h"
#include "../src/commands/delete_file_command.h"
#include "../src/commands/rename_file_command.h"
#include "../src/commands/copy_file_command.h"
#include "../src/commands/move_file_command.h"
#include "../src/filesystem/file_system.h"

int main()
{
    FileSystem filesystem(32);

    assert(filesystem.createDirectory("/Root", "Documents") != nullptr);
    assert(filesystem.createDirectory("/Root", "Backup") != nullptr);
    assert(filesystem.createDirectory("/Root", "Archive") != nullptr);

    CommandHistory history;

    // Create command enters the undo history only after it succeeds.
    std::shared_ptr<Command> create = std::make_shared<CreateFileCommand>(
        filesystem, "/Root/Documents", "draft", ".txt", "History test content");

    assert(!history.canUndo());
    assert(!history.undo());
    assert(!history.redo());
    assert(history.executeCommand(create));
    assert(filesystem.findFile("/Root/Documents/draft.txt") != nullptr);
    assert(history.undoCount() == 1);
    assert(history.canUndo());

    // Rename command can be undone and redone.
    std::shared_ptr<Command> rename = std::make_shared<RenameFileCommand>(
        filesystem, "/Root/Documents/draft.txt", "report", ".txt");

    assert(history.executeCommand(rename));
    assert(filesystem.findFile("/Root/Documents/report.txt") != nullptr);
    assert(history.undo());
    assert(filesystem.findFile("/Root/Documents/draft.txt") != nullptr);
    assert(history.redo());
    assert(filesystem.findFile("/Root/Documents/report.txt") != nullptr);

    // Delete restores the saved content when undone.
    std::shared_ptr<Command> remove = std::make_shared<DeleteFileCommand>(
        filesystem, "/Root/Documents", "report", ".txt");

    assert(history.executeCommand(remove));
    assert(filesystem.findFile("/Root/Documents/report.txt") == nullptr);
    assert(history.undo());

    std::string restoredContent;
    assert(filesystem.readFileContent("/Root/Documents/report.txt", restoredContent));
    assert(restoredContent == "History test content");
    assert(history.redo());
    assert(filesystem.findFile("/Root/Documents/report.txt") == nullptr);
    assert(history.undo());

    // Copy creates an independent file and supports undo/redo.
    std::shared_ptr<Command> copy = std::make_shared<CopyFileCommand>(
        filesystem, "/Root/Documents/report.txt", "/Root/Backup");

    assert(history.executeCommand(copy));
    assert(filesystem.findFile("/Root/Backup/report.txt") != nullptr);
    assert(history.undo());
    assert(filesystem.findFile("/Root/Backup/report.txt") == nullptr);
    assert(history.redo());
    assert(filesystem.findFile("/Root/Backup/report.txt") != nullptr);

    // Move preserves the file and its content through undo/redo.
    std::shared_ptr<Command> move = std::make_shared<MoveFileCommand>(
        filesystem, "/Root/Backup/report.txt", "/Root/Archive");

    assert(history.executeCommand(move));
    assert(filesystem.findFile("/Root/Backup/report.txt") == nullptr);
    assert(filesystem.findFile("/Root/Archive/report.txt") != nullptr);
    assert(history.undo());
    assert(filesystem.findFile("/Root/Backup/report.txt") != nullptr);
    assert(filesystem.findFile("/Root/Archive/report.txt") == nullptr);
    assert(history.redo());
    assert(filesystem.findFile("/Root/Archive/report.txt") != nullptr);

    // Undo in reverse order and redo in original order.
    assert(history.undo()); // move
    assert(history.undo()); // copy
    assert(history.undo()); // delete (restores report)
    assert(filesystem.findFile("/Root/Documents/report.txt") != nullptr);
    assert(history.undo()); // rename
    assert(filesystem.findFile("/Root/Documents/draft.txt") != nullptr);
    assert(history.undo()); // create
    assert(filesystem.findFile("/Root/Documents/draft.txt") == nullptr);
    assert(!history.canUndo());

    assert(history.redo()); // create
    assert(history.redo()); // rename
    assert(history.redo()); // delete
    assert(filesystem.findFile("/Root/Documents/report.txt") == nullptr);
    assert(history.redo()); // copy
    assert(history.redo()); // move
    assert(filesystem.findFile("/Root/Archive/report.txt") != nullptr);
    assert(!history.canRedo());

    // A new successful operation clears the redo history.
    assert(history.undo());
    assert(history.canRedo());

    std::shared_ptr<Command> anotherCreate = std::make_shared<CreateFileCommand>(
        filesystem, "/Root/Documents", "notes", ".txt", "New branch of history");

    assert(history.executeCommand(anotherCreate));
    assert(!history.canRedo());
    assert(filesystem.findFile("/Root/Documents/notes.txt") != nullptr);

    // Failed commands must not enter history.
    const int previousUndoCount = history.undoCount();
    std::shared_ptr<Command> invalid = std::make_shared<CreateFileCommand>(
        filesystem, "/Root/Missing", "bad", ".txt", "No directory");

    assert(!history.executeCommand(invalid));
    assert(history.undoCount() == previousUndoCount);

    // clear releases both history stacks.
    history.clear();
    assert(!history.canUndo());
    assert(!history.canRedo());
    assert(history.undoCount() == 0);
    assert(history.redoCount() == 0);

    std::cout << "All CommandHistory tests passed.\n";
    return 0;
}
