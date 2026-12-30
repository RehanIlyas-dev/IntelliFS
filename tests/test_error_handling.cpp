#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_system_errors.h"

#include <cassert>
#include <filesystem>
#include <string>

int main()
{
    // Custom exception hierarchy and typed lastError reporting.
    {
        FileSystem fs(4);
        assert(fs.createFile("/Root", "a", ".txt", "hello") != nullptr);
        assert(fs.lastErrorKind() == ErrorKind::None);

        assert(fs.createFile("/Root", "a", ".txt", "hi") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
        bool caught = false;
        try
        {
            fs.throwLastError();
        }
        catch (const DuplicateNameException &error)
        {
            caught = std::string(error.what()).find("a.txt") != std::string::npos;
        }
        assert(caught);

        assert(fs.createFile("/Root", "", ".txt", "x") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::InvalidPath);
        caught = false;
        try
        {
            fs.throwLastError();
        }
        catch (const InvalidPathException &)
        {
            caught = true;
        }
        assert(caught);

        assert(fs.createDirectory("/Root", "Docs") != nullptr);
        assert(fs.createDirectory("/Root", "Docs") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
        assert(fs.createDirectory("/Root/Missing", "Sub") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::InvalidPath);
        assert(fs.createSymbolicLink("/Root", "link", "/Root/a.txt"));
        assert(fs.createSymbolicLink("/Root", "link", "/Root/a.txt") == false);
        assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
        assert(fs.renameFile("/Root/a.txt", "b", ".txt"));
        assert(fs.createFile("/Root", "c", ".txt", "third") != nullptr);
        assert(fs.renameFile("/Root/b.txt", "c", ".txt") == false);
        assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
    }

    // Full disk handling and boundary content sizes.
    {
        FileSystem fs(2);
        assert(fs.requiredBlocksFor(0) == 0);
        assert(fs.requiredBlocksFor(64) == 1);
        assert(fs.requiredBlocksFor(65) == 2);
        assert(fs.requiredBlocksFor(129) == 3);

        assert(fs.createFile("/Root", "empty", ".txt", "") != nullptr);
        assert(fs.usedBlockCount() == 0);
        assert(fs.createFile("/Root", "one", ".txt", std::string(64, 'A')) != nullptr);
        assert(fs.usedBlockCount() == 1);
        assert(fs.createFile("/Root", "two", ".txt", std::string(64, 'B')) != nullptr);
        assert(fs.usedBlockCount() == 2);
        assert(fs.freeBlockCount() == 0);

        const int usedBefore = fs.usedBlockCount();
        assert(fs.createFile("/Root", "tooBig", ".txt", "x") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::DiskFull);
        assert(fs.usedBlockCount() == usedBefore);
        assert(fs.findFile("/Root/tooBig.txt") == nullptr);

        bool caught = false;
        try
        {
            fs.throwLastError();
        }
        catch (const DiskFullException &)
        {
            caught = true;
        }
        assert(caught);

        assert(!fs.writeFileContent("/Root/two.txt", std::string(65, 'C')));
        assert(fs.lastErrorKind() == ErrorKind::DiskFull);
        std::string original;
        assert(fs.readFileContent("/Root/two.txt", original));
        assert(original == std::string(64, 'B'));
    }

    // Permission simulation, exception type and persistence round-trip.
    {
        const std::filesystem::path testDirectory =
            std::filesystem::temp_directory_path() / "intellifs_error_handling_test";
        std::filesystem::create_directories(testDirectory);
        const std::string meta = (testDirectory / "test_m72_meta.bin").string();
        const std::string blocks = (testDirectory / "test_m72_blocks.bin").string();

        {
            FileSystem fs(8);
            assert(fs.createDirectory("/Root", "Docs") != nullptr);
            assert(fs.createFile("/Root/Docs", "locked", ".txt", "secret") != nullptr);
            assert(fs.setReadOnly("/Root/Docs/locked.txt", true));
            assert(fs.isReadOnly("/Root/Docs/locked.txt"));

            assert(!fs.writeFileContent("/Root/Docs/locked.txt", "changed"));
            assert(fs.lastErrorKind() == ErrorKind::PermissionDenied);
            bool caught = false;
            try
            {
                fs.throwLastError();
            }
            catch (const PermissionDeniedException &)
            {
                caught = true;
            }
            assert(caught);

            assert(!fs.deleteFile("/Root/Docs/locked.txt"));
            assert(!fs.renameFile("/Root/Docs/locked.txt", "other", ".txt"));
            assert(!fs.moveFile("/Root/Docs/locked.txt", "/Root"));
            assert(!fs.moveToRecycleBin("/Root/Docs/locked.txt"));
            assert(fs.lastErrorKind() == ErrorKind::PermissionDenied);

            std::string content;
            assert(fs.readFileContent("/Root/Docs/locked.txt", content));
            assert(content == "secret");

            assert(fs.setReadOnly("/Root/Docs", true));
            assert(fs.isReadOnly("/Root/Docs"));
            assert(!fs.createFile("/Root/Docs", "new", ".txt", "x"));
            assert(fs.lastErrorKind() == ErrorKind::PermissionDenied);
            assert(!fs.createDirectory("/Root/Docs", "Sub"));
            assert(fs.lastErrorKind() == ErrorKind::PermissionDenied);

            assert(fs.setReadOnly("/Root/Docs", false));
            assert(fs.setReadOnly("/Root/Docs/locked.txt", false));
            assert(fs.writeFileContent("/Root/Docs/locked.txt", "updated"));
            assert(fs.setReadOnly("/Root/Docs/locked.txt", true));
            assert(fs.saveState(meta, blocks));
        }

        {
            FileSystem restored(8);
            assert(restored.loadState(meta, blocks));
            assert(restored.isReadOnly("/Root/Docs/locked.txt"));
            assert(!restored.writeFileContent("/Root/Docs/locked.txt", "bad"));
            assert(restored.lastErrorKind() == ErrorKind::PermissionDenied);
            std::string content;
            assert(restored.readFileContent("/Root/Docs/locked.txt", content));
            assert(content == "updated");
        }

        std::error_code cleanupError;
        std::filesystem::remove_all(testDirectory, cleanupError);
    }

    // Copy and index consistency after a rejected duplicate.
    {
        FileSystem fs(16);
        assert(fs.createFile("/Root", "source", ".txt", "payload") != nullptr);
        assert(fs.createDirectory("/Root", "Docs") != nullptr);
        assert(fs.copyFile("/Root/source.txt", "/Root/Docs") != nullptr);
        assert(fs.indexedFileCount() == 2);

        assert(fs.copyFile("/Root/source.txt", "/Root/Docs") == nullptr);
        assert(fs.lastErrorKind() == ErrorKind::DuplicateName);
        assert(fs.indexedFileCount() == 2);
        assert(fs.usedBlockCount() == 2);
    }

    return 0;
}
