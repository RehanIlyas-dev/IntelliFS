#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "../src/filesystem/file_system.h"
#include "../src/filesystem/directory.h"
#include "../src/filesystem/symbolic_link.h"
#include "../src/core/linked_list.h"

namespace
{
    std::filesystem::path makeDirectory()
    {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path() / "intellifs_m71_state_tests";
        std::error_code error;
        std::filesystem::remove_all(path, error);
        error.clear();
        std::filesystem::create_directories(path, error);
        assert(!error);
        return path;
    }

    const Directory *findChildDirectory(const Directory *parent,
                                         const std::string &name)
    {
        if (parent == nullptr)
        {
            return nullptr;
        }

        for (const Directory *child = parent->firstChild;
             child != nullptr;
             child = child->nextSibling)
        {
            if (child->name == name)
            {
                return child;
            }
        }

        return nullptr;
    }

    const Directory *findRecycleBinDirectory(const FileSystem &fileSystem,
                                             const std::string &path)
    {
        const Directory *current = fileSystem.recycleBinRoot();
        if (current == nullptr || path.empty())
        {
            return nullptr;
        }

        std::size_t position = 0;
        while (position < path.size())
        {
            while (position < path.size() && path[position] == '/')
            {
                ++position;
            }

            if (position >= path.size())
            {
                break;
            }

            const std::size_t end = path.find('/', position);
            const std::string component = path.substr(
                position,
                end == std::string::npos ? std::string::npos : end - position);

            // Accept paths beginning with the RecycleBin root's own name.
            if (current->parent != nullptr || component != current->name)
            {
                current = findChildDirectory(current, component);
                if (current == nullptr)
                {
                    return nullptr;
                }
            }

            if (end == std::string::npos)
            {
                break;
            }
            position = end + 1;
        }

        return current;
    }

    void corruptLastByte(const std::filesystem::path &path)
    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        assert(file.is_open());
        file.seekg(-1, std::ios::end);
        char byte = '\0';
        file.read(&byte, 1);
        assert(file);
        byte = static_cast<char>(byte ^ 0x7f);
        file.seekp(-1, std::ios::end);
        file.write(&byte, 1);
        file.flush();
        assert(file);
    }
}

int main()
{
    const std::filesystem::path directory = makeDirectory();
    const std::filesystem::path metadata = directory / "filesystem.meta";
    const std::filesystem::path blocks = directory / "disk.blocks";

    // Full restart round trip for directories, files, links and Recycle Bin state.
    {
        FileSystem original(24);
        assert(original.createDirectory("/Root", "Documents") != nullptr);
        assert(original.createDirectory("/Root/Documents", "Reports") != nullptr);
        assert(original.createDirectory("/Root", "Archive") != nullptr);
        assert(original.createDirectory("/Root/Archive", "Nested") != nullptr);
        assert(original.createDirectory("/Root", "EmptyOnly") != nullptr);
        assert(original.createDirectory("/Root/EmptyOnly", "Deep") != nullptr);

        const std::string largeContent =
            std::string(64, 'A') + std::string(64, 'B') + std::string(29, 'C');
        assert(original.createFile("/Root/Documents", "notes", ".txt", largeContent) != nullptr);
        assert(original.createFile("/Root/Documents", "empty", ".txt", "") != nullptr);
        assert(original.createFile("/Root/Archive/Nested", "old", ".txt", "Archived text") != nullptr);
        assert(original.createFile("/Root/Documents", "trash", ".txt", "Trash text") != nullptr);
        assert(original.createSymbolicLink(
            "/Root/Documents", "notes-link", "/Root/Documents/notes.txt"));
        assert(original.moveToRecycleBin("/Root/Archive"));
        assert(original.moveToRecycleBin("/Root/Documents/trash.txt"));
        assert(original.moveToRecycleBin("/Root/EmptyOnly"));
        // The count represents files; the directory-only item is checked separately.
        assert(original.recycleBinEntryCount() == 2);

        std::string error;
        assert(original.saveState(metadata.string(), blocks.string(), &error));

        FileSystem restored(24);
        bool recovered = true;
        assert(restored.loadState(metadata.string(), blocks.string(), &recovered, &error));
        assert(!recovered);
        assert(restored.findDirectory("/Root/Documents/Reports") != nullptr);
        assert(restored.findDirectory("/Root/Archive") == nullptr);
        assert(findRecycleBinDirectory(restored, "/RecycleBin/Root/Archive/Nested") != nullptr);
        assert(findRecycleBinDirectory(restored, "/RecycleBin/Root/EmptyOnly/Deep") != nullptr);
        assert(restored.recycleBinEntryCount() == 2);

        std::string content;
        assert(restored.readFileContent("/Root/Documents/notes.txt", content));
        assert(content == largeContent);
        assert(restored.readFileContent("/Root/Documents/empty.txt", content));
        assert(content.empty());

        std::string target;
        assert(restored.resolveSymbolicLink("/Root/Documents/notes-link", target));
        assert(target == "/Root/Documents/notes.txt");
        const LinkedList<SymbolicLink> *links =
            restored.listSymbolicLinks("/Root/Documents");
        assert(links != nullptr && links->size() == 1);

        assert(restored.restoreFromRecycleBin("/RecycleBin/Root/EmptyOnly"));
        assert(restored.findDirectory("/Root/EmptyOnly") != nullptr);
        assert(restored.findDirectory("/Root/EmptyOnly/Deep") != nullptr);

        assert(restored.restoreFromRecycleBin("/RecycleBin/Root/Archive"));
        assert(restored.findDirectory("/Root/Archive/Nested") != nullptr);
        assert(restored.readFileContent("/Root/Archive/Nested/old.txt", content));
        assert(content == "Archived text");
        assert(restored.restoreFromRecycleBin("/RecycleBin/Root/Documents/trash.txt"));
        assert(restored.readFileContent("/Root/Documents/trash.txt", content));
        assert(content == "Trash text");
        assert(restored.recycleBinEntryCount() == 0);
    }

    // Corrupt current metadata and block files; load must use the paired old backup.
    {
        const std::filesystem::path meta = directory / "recovery.meta";
        const std::filesystem::path disk = directory / "recovery.blocks";
        FileSystem original(8);
        assert(original.createFile("/Root", "note", ".txt", "version-one") != nullptr);
        std::string error;
        assert(original.saveState(meta.string(), disk.string(), &error));
        assert(original.writeFileContent("/Root/note.txt", "version-two"));
        assert(original.saveState(meta.string(), disk.string(), &error));
        assert(std::filesystem::exists(meta.string() + ".bak"));
        assert(std::filesystem::exists(disk.string() + ".bak"));
        corruptLastByte(meta);
        corruptLastByte(disk);

        FileSystem recovered(8);
        bool usedBackup = false;
        assert(recovered.loadState(meta.string(), disk.string(), &usedBackup, &error));
        assert(usedBackup);
        std::string content;
        assert(recovered.readFileContent("/Root/note.txt", content));
        assert(content == "version-one");
    }

    // A corrupt primary block file must recover the matching metadata+block backup pair,
    // not combine the primary metadata with old blocks when their layout is identical.
    {
        const std::filesystem::path meta = directory / "block-only-corruption.meta";
        const std::filesystem::path disk = directory / "block-only-corruption.blocks";

        FileSystem original(8);
        assert(original.createFile("/Root", "note", ".txt", "version-one") != nullptr);

        std::string error;
        assert(original.saveState(meta.string(), disk.string(), &error));
        assert(original.writeFileContent("/Root/note.txt", "version-two"));
        assert(original.saveState(meta.string(), disk.string(), &error));

        // The primary metadata remains valid; only the primary block snapshot is damaged.
        corruptLastByte(disk);

        FileSystem recovered(8);
        bool usedBackup = false;
        assert(recovered.loadState(meta.string(), disk.string(), &usedBackup, &error));
        assert(usedBackup);

        std::string content;
        assert(recovered.readFileContent("/Root/note.txt", content));
        assert(content == "version-one");
    }

    // A corrupt metadata primary must restore the matching metadata+block backup pair.
    {
        const std::filesystem::path meta = directory / "metadata-only-corruption.meta";
        const std::filesystem::path disk = directory / "metadata-only-corruption.blocks";

        FileSystem original(8);
        assert(original.createFile("/Root", "note", ".txt", "version-one") != nullptr);

        std::string error;
        assert(original.saveState(meta.string(), disk.string(), &error));
        assert(original.writeFileContent("/Root/note.txt", "version-two"));
        assert(original.saveState(meta.string(), disk.string(), &error));

        // The primary block file remains valid; only the primary metadata is damaged.
        corruptLastByte(meta);

        FileSystem recovered(8);
        bool usedBackup = false;
        assert(recovered.loadState(meta.string(), disk.string(), &usedBackup, &error));
        assert(usedBackup);

        std::string content;
        assert(recovered.readFileContent("/Root/note.txt", content));
        assert(content == "version-one");
    }

    // Bad saves without usable backups do not partially replace an existing live filesystem.
    {
        const std::filesystem::path meta = directory / "bad.meta";
        const std::filesystem::path disk = directory / "bad.blocks";
        FileSystem source(4);
        assert(source.createFile("/Root", "saved", ".txt", "saved") != nullptr);
        std::string error;
        assert(source.saveState(meta.string(), disk.string(), &error));
        corruptLastByte(meta);

        FileSystem receiver(4);
        assert(receiver.createFile("/Root", "live", ".txt", "keep this data") != nullptr);
        bool recovered = false;
        assert(!receiver.loadState(meta.string(), disk.string(), &recovered, &error));
        assert(!error.empty());
        std::string content;
        assert(receiver.readFileContent("/Root/live.txt", content));
        assert(content == "keep this data");
    }

    // Disk capacity mismatch is rejected.
    {
        const std::filesystem::path meta = directory / "capacity.meta";
        const std::filesystem::path disk = directory / "capacity.blocks";
        FileSystem source(4);
        assert(source.createFile("/Root", "a", ".txt", "data") != nullptr);
        std::string error;
        assert(source.saveState(meta.string(), disk.string(), &error));
        FileSystem different(5);
        bool recovered = false;
        assert(!different.loadState(meta.string(), disk.string(), &recovered, &error));
        assert(!error.empty());
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    std::cout << "All integrated filesystem persistence tests passed.\n";
    return 0;
}
