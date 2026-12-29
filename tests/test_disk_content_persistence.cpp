#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/file_node.h"

namespace
{
    void overwriteLastByte(const std::filesystem::path &path)
    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        assert(file.is_open());

        file.seekg(-1, std::ios::end);
        char value = '\0';
        file.read(&value, 1);
        assert(file);

        value = static_cast<char>(value ^ 0x5a);
        file.seekp(-1, std::ios::end);
        file.write(&value, 1);
        file.flush();

        assert(file);
    }

    std::filesystem::path makeTestDirectory()
    {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path() / "intellifs_m71_persistence_tests";

        std::error_code error;
        std::filesystem::remove_all(path, error);
        error.clear();
        std::filesystem::create_directories(path, error);
        assert(!error);

        return path;
    }
}

int main()
{
    const std::filesystem::path testDirectory = makeTestDirectory();

    // Round trip: multi-block and empty files keep their disk content.
    {
        const std::filesystem::path snapshotPath = testDirectory / "roundtrip.blocks";
        FileSystem fileSystem(12);

        assert(fileSystem.createDirectory("/Root", "Documents") != nullptr);

        const std::string originalContent =
            std::string(64, 'A') + std::string(64, 'B') + std::string(17, 'C');

        FileNode *largeFile = fileSystem.createFile(
            "/Root/Documents", "large", ".txt", originalContent);
        FileNode *emptyFile = fileSystem.createFile(
            "/Root/Documents", "empty", ".txt", "");

        assert(largeFile != nullptr);
        assert(emptyFile != nullptr);
        assert(largeFile->blockCount == 3);
        assert(emptyFile->blockCount == 0);

        std::string error;
        assert(fileSystem.saveDiskContents(snapshotPath.string(), &error));

        const std::string replacementContent(originalContent.size(), 'Z');
        assert(fileSystem.writeFileContent(
            "/Root/Documents/large.txt", replacementContent));

        bool recovered = true;
        assert(fileSystem.loadDiskContents(
            snapshotPath.string(), &recovered, &error));
        assert(!recovered);

        std::string restored;
        assert(fileSystem.readFileContent(
            "/Root/Documents/large.txt", restored));
        assert(restored == originalContent);
        assert(largeFile->content == originalContent);
        assert(fileSystem.readFileContent(
            "/Root/Documents/empty.txt", restored));
        assert(restored.empty());
        assert(fileSystem.usedBlockCount() == 3);
    }

    // A corrupt primary snapshot is recovered from the previous verified backup.
    {
        const std::filesystem::path snapshotPath = testDirectory / "backup.blocks";
        FileSystem fileSystem(8);
        const std::string firstVersion = "version-one";
        const std::string secondVersion = "version-two";

        FileNode *file = fileSystem.createFile(
            "/Root", "notes", ".txt", firstVersion);
        assert(file != nullptr);

        std::string error;
        assert(fileSystem.saveDiskContents(snapshotPath.string(), &error));

        assert(fileSystem.writeFileContent("/Root/notes.txt", secondVersion));
        assert(fileSystem.saveDiskContents(snapshotPath.string(), &error));
        assert(std::filesystem::exists(snapshotPath.string() + ".bak"));

        overwriteLastByte(snapshotPath);

        bool recovered = false;
        assert(fileSystem.loadDiskContents(
            snapshotPath.string(), &recovered, &error));
        assert(recovered);

        std::string restored;
        assert(fileSystem.readFileContent("/Root/notes.txt", restored));
        assert(restored == firstVersion);
        assert(file->content == firstVersion);
    }

    // If both the primary and backup are absent/corrupt, loading fails without
    // changing the in-memory disk or file content.
    {
        const std::filesystem::path snapshotPath = testDirectory / "corrupt.blocks";
        FileSystem fileSystem(4);
        const std::string original = "original";
        const std::string changed = "changed!";

        assert(fileSystem.createFile("/Root", "note", ".txt", original) != nullptr);

        std::string error;
        assert(fileSystem.saveDiskContents(snapshotPath.string(), &error));
        overwriteLastByte(snapshotPath);

        assert(fileSystem.writeFileContent("/Root/note.txt", changed));
        const int usedBeforeLoad = fileSystem.usedBlockCount();

        bool recovered = false;
        assert(!fileSystem.loadDiskContents(
            snapshotPath.string(), &recovered, &error));
        assert(!recovered);
        assert(!error.empty());
        assert(fileSystem.usedBlockCount() == usedBeforeLoad);

        std::string stillChanged;
        assert(fileSystem.readFileContent("/Root/note.txt", stillChanged));
        assert(stillChanged == changed);
    }

    // A snapshot from a different metadata layout must not be applied.
    {
        const std::filesystem::path snapshotPath = testDirectory / "metadata-mismatch.blocks";
        FileSystem fileSystem(4);

        assert(fileSystem.createFile("/Root", "before", ".txt", "same size") != nullptr);

        std::string error;
        assert(fileSystem.saveDiskContents(snapshotPath.string(), &error));
        assert(fileSystem.renameFile("/Root/before.txt", "after", ".txt"));

        bool recovered = false;
        assert(!fileSystem.loadDiskContents(
            snapshotPath.string(), &recovered, &error));
        assert(!error.empty());

        std::string current;
        assert(fileSystem.readFileContent("/Root/after.txt", current));
        assert(current == "same size");
    }

    // A disk with a different capacity cannot consume the snapshot.
    {
        const std::filesystem::path snapshotPath = testDirectory / "capacity-mismatch.blocks";
        FileSystem savedDisk(4);
        FileSystem differentDisk(5);

        assert(savedDisk.createFile("/Root", "note", ".txt", "payload") != nullptr);
        assert(savedDisk.saveDiskContents(snapshotPath.string()));

        assert(differentDisk.createFile("/Root", "note", ".txt", "payload") != nullptr);
        bool recovered = false;
        std::string error;
        assert(!differentDisk.loadDiskContents(
            snapshotPath.string(), &recovered, &error));
        assert(!error.empty());
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(testDirectory, cleanupError);

    std::cout << "All disk-content persistence tests passed.\n";
    return 0;
}
