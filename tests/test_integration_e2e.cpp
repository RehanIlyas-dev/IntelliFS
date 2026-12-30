#include "../src/commands/command_history.h"
#include "../src/commands/copy_file_command.h"
#include "../src/commands/create_file_command.h"
#include "../src/commands/delete_file_command.h"
#include "../src/commands/move_file_command.h"
#include "../src/commands/rename_file_command.h"
#include "../src/filesystem/file_node.h"
#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_system_errors.h"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
    std::string readContent(FileSystem &fs, const std::string &path)
    {
        std::string content;
        assert(fs.readFileContent(path, content));
        return content;
    }
}

int main()
{
    const std::filesystem::path testDirectory =
        std::filesystem::temp_directory_path() / "intellifs_m81_e2e_test";
    std::error_code setupError;
    std::filesystem::remove_all(testDirectory, setupError);
    std::filesystem::create_directories(testDirectory);

    const std::string meta = (testDirectory / "m81_e2e_meta.bin").string();
    const std::string blocks = (testDirectory / "m81_e2e_blocks.bin").string();

    FileSystem fs(32);
    CommandHistory history;

    // 1. Directory and file creation, block-backed content.
    assert(fs.createDirectory("/Root", "Docs") != nullptr);
    assert(fs.createDirectory("/Root/Docs", "Code") != nullptr);
    assert(fs.createDirectory("/Root/Docs", "Notes") != nullptr);

    assert(history.executeCommand(
        std::make_shared<CreateFileCommand>(fs, "/Root/Docs/Notes", "hello", ".txt",
                                            "Hello from IntelliFS.")));
    assert(history.executeCommand(
        std::make_shared<CreateFileCommand>(fs, "/Root/Docs/Code", "main", ".cpp",
                                            "int main() { return 0; }")));
    assert(fs.indexedFileCount() == 2);
    assert(fs.usedBlockCount() == 2);
    assert(readContent(fs, "/Root/Docs/Notes/hello.txt") == "Hello from IntelliFS.");

    assert(fs.writeFileContent("/Root/Docs/Notes/hello.txt", "Updated content for M8.1."));
    assert(readContent(fs, "/Root/Docs/Notes/hello.txt") == "Updated content for M8.1.");

    // 2. Search and recursive listing.
    const auto byName = fs.searchByName("main");
    assert(byName.size() == 1 && byName[0].fullPath == "/Root/Docs/Code/main.cpp");
    const auto byExt = fs.searchByExtension("txt");
    assert(byExt.size() == 1 && byExt[0].fullPath == "/Root/Docs/Notes/hello.txt");
    const auto recursive = fs.listFilesRecursive("/Root");
    assert(recursive.size() == 2);

    // 3. Rename, copy, move and undo/redo through CommandHistory.
    assert(history.executeCommand(
        std::make_shared<RenameFileCommand>(fs, "/Root/Docs/Notes/hello.txt", "greeting", ".txt")));
    assert(fs.findFile("/Root/Docs/Notes/greeting.txt") != nullptr);
    assert(history.undo());
    assert(fs.findFile("/Root/Docs/Notes/hello.txt") != nullptr);
    assert(history.redo());
    assert(fs.findFile("/Root/Docs/Notes/greeting.txt") != nullptr);

    assert(history.executeCommand(
        std::make_shared<CopyFileCommand>(fs, "/Root/Docs/Notes/greeting.txt", "/Root/Docs/Code", "copy")));
    assert(fs.indexedFileCount() == 3);
    assert(readContent(fs, "/Root/Docs/Code/copy.txt") == "Updated content for M8.1.");
    assert(history.undo());
    assert(fs.indexedFileCount() == 2);

    assert(history.executeCommand(
        std::make_shared<MoveFileCommand>(fs, "/Root/Docs/Code/main.cpp", "/Root/Docs/Notes")));
    assert(fs.findFile("/Root/Docs/Notes/main.cpp") != nullptr);
    assert(fs.findFile("/Root/Docs/Code/main.cpp") == nullptr);
    assert(history.undo());
    assert(fs.findFile("/Root/Docs/Code/main.cpp") != nullptr);

    // 4. Symbolic links and cycle rejection.
    assert(fs.createSymbolicLink("/Root/Docs", "shortcut", "/Root/Docs/Code/main.cpp"));
    std::string resolved;
    assert(fs.resolveSymbolicLink("/Root/Docs/shortcut", resolved));
    assert(resolved == "/Root/Docs/Code/main.cpp");
    assert(!fs.createSymbolicLink("/Root/Docs/Code", "cycle", "/Root/Docs/Code/cycle"));
    assert(readContent(fs, "/Root/Docs/shortcut") == "int main() { return 0; }");

    // 5. Typed duplicate and read-only errors do not corrupt state.
    assert(fs.createFile("/Root/Docs/Notes", "greeting", ".txt", "duplicate") == nullptr);
    assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
    assert(fs.setReadOnly("/Root/Docs/Notes/greeting.txt", true));
    assert(!fs.writeFileContent("/Root/Docs/Notes/greeting.txt", "blocked"));
    assert(fs.lastErrorKind() == ErrorKind::PermissionDenied);
    assert(fs.setReadOnly("/Root/Docs/Notes/greeting.txt", false));
    assert(fs.writeFileContent("/Root/Docs/Notes/greeting.txt", "Allowed now."));

    const int indexedBeforeDelete = fs.indexedFileCount();
    const int blocksBeforeDelete = fs.usedBlockCount();

    // 6. Delete with undo, then Recycle Bin move, restore and empty.
    assert(history.executeCommand(
        std::make_shared<DeleteFileCommand>(fs, "/Root/Docs/Notes", "greeting", ".txt")));
    assert(fs.indexedFileCount() == indexedBeforeDelete - 1);
    assert(fs.usedBlockCount() == blocksBeforeDelete - 1);
    assert(history.undo());
    assert(readContent(fs, "/Root/Docs/Notes/greeting.txt") == "Allowed now.");

    assert(fs.moveToRecycleBin("/Root/Docs/Code/main.cpp"));
    assert(fs.findFile("/Root/Docs/Code/main.cpp") == nullptr);
    assert(fs.recycleBinEntryCount() == 1);
    assert(fs.restoreFromRecycleBin("/RecycleBin/Root/Docs/Code/main.cpp"));
    assert(readContent(fs, "/Root/Docs/Code/main.cpp") == "int main() { return 0; }");
    assert(fs.recycleBinEntryCount() == 0);

    assert(fs.moveToRecycleBin("/Root/Docs/Notes/greeting.txt"));
    assert(fs.emptyRecycleBin());
    assert(fs.recycleBinEntryCount() == 0);
    assert(fs.findFile("/Root/Docs/Notes/greeting.txt") == nullptr);

    // 7. Persistence round-trip across a full restart.
    assert(fs.setReadOnly("/Root/Docs/Code/main.cpp", true));
    assert(fs.saveState(meta, blocks));

    {
        FileSystem restored(32);
        bool recovered = false;
        assert(restored.loadState(meta, blocks, &recovered));
        assert(!recovered);
        assert(restored.indexedFileCount() == fs.indexedFileCount());
        assert(restored.usedBlockCount() == fs.usedBlockCount());
        assert(restored.isReadOnly("/Root/Docs/Code/main.cpp"));
        assert(readContent(restored, "/Root/Docs/Code/main.cpp") == "int main() { return 0; }");
        assert(!restored.writeFileContent("/Root/Docs/Code/main.cpp", "blocked"));
        assert(restored.lastErrorKind() == ErrorKind::PermissionDenied);
        assert(restored.searchByName("main").size() == 1);
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(testDirectory, cleanupError);

    std::cout << "M8.1 backend E2E checks OK\n";
    return 0;
}
