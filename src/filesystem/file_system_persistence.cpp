#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "directory.h"
#include "file_node.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr char kMagic[8] = {'I', 'F', 'S', 'B', 'L', 'O', 'C', 'K'};
    constexpr std::uint32_t kFormatVersion = 1;
    constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

    struct FileManifestEntry
    {
        std::string path;
        FileNode *file = nullptr;
        int firstBlockId = -1;
    };

    void setError(std::string *errorMessage, const std::string &message)
    {
        if (errorMessage != nullptr)
        {
            *errorMessage = message;
        }
    }

    void updateHash(std::uint64_t &hash, const char *data, std::size_t length)
    {
        for (std::size_t i = 0; i < length; ++i)
        {
            hash ^= static_cast<unsigned char>(data[i]);
            hash *= kFnvPrime;
        }
    }

    void updateHashU64(std::uint64_t &hash, std::uint64_t value)
    {
        for (int i = 0; i < 8; ++i)
        {
            const char byte = static_cast<char>((value >> (i * 8)) & 0xffU);
            updateHash(hash, &byte, 1);
        }
    }

    void updateHashString(std::uint64_t &hash, const std::string &value)
    {
        updateHashU64(hash, static_cast<std::uint64_t>(value.size()));
        if (!value.empty())
        {
            updateHash(hash, value.data(), value.size());
        }
    }

    void collectFiles(Directory *directory,
                      const std::string &directoryPath,
                      std::vector<FileManifestEntry> &entries)
    {
        if (directory == nullptr)
        {
            return;
        }

        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); ++i)
            {
                FileNode &file = directory->files->get(i);
                entries.push_back({
                    directoryPath + "/" + file.name + file.extension,
                    &file,
                    -1
                });
            }
        }

        for (Directory *child = directory->firstChild;
             child != nullptr;
             child = child->nextSibling)
        {
            collectFiles(child, directoryPath + "/" + child->name, entries);
        }
    }

    int findBlockId(const FileSystem &fileSystem, const Block *block)
    {
        if (block == nullptr)
        {
            return -1;
        }

        for (int i = 0; i < fileSystem.diskCapacity(); ++i)
        {
            if (&fileSystem.blockAt(i) == block)
            {
                return i;
            }
        }

        return -1;
    }

    std::vector<FileManifestEntry> collectManifestFiles(const FileSystem &fileSystem)
    {
        std::vector<FileManifestEntry> entries;

        Directory *root = const_cast<Directory *>(fileSystem.rootDirectory());
        if (root != nullptr)
        {
            collectFiles(root, "/Root", entries);
        }

        const Directory *binRootConst = fileSystem.recycleBinRoot();
        Directory *binRoot = const_cast<Directory *>(binRootConst);
        if (binRoot != nullptr)
        {
            collectFiles(binRoot, "/RecycleBin", entries);
        }

        std::sort(entries.begin(), entries.end(),
                  [](const FileManifestEntry &left, const FileManifestEntry &right)
                  {
                      return left.path < right.path;
                  });

        for (FileManifestEntry &entry : entries)
        {
            entry.firstBlockId = findBlockId(fileSystem, entry.file->firstBlock);
        }

        return entries;
    }

    std::uint64_t calculateManifestHash(
        int diskCapacity,
        const std::vector<FileManifestEntry> &entries)
    {
        std::uint64_t hash = kFnvOffset;
        updateHashU64(hash, static_cast<std::uint64_t>(diskCapacity));
        updateHashU64(hash, static_cast<std::uint64_t>(BlockManager::BLOCK_SIZE));
        updateHashU64(hash, static_cast<std::uint64_t>(entries.size()));

        for (const FileManifestEntry &entry : entries)
        {
            updateHashString(hash, entry.path);
            updateHashU64(hash, static_cast<std::uint64_t>(
                                    static_cast<std::int64_t>(entry.file->size)));
            updateHashU64(hash, static_cast<std::uint64_t>(
                                    static_cast<std::int64_t>(entry.file->blockCount)));
            updateHashU64(hash, static_cast<std::uint64_t>(
                                    static_cast<std::int64_t>(entry.firstBlockId)));
        }

        return hash;
    }

    std::uint32_t calculateCrc32(const std::string &data)
    {
        std::uint32_t crc = 0xffffffffU;

        for (unsigned char byte : data)
        {
            crc ^= byte;
            for (int bit = 0; bit < 8; ++bit)
            {
                const std::uint32_t mask = 0U - (crc & 1U);
                crc = (crc >> 1U) ^ (0xedb88320U & mask);
            }
        }

        return ~crc;
    }

    template <typename Integer>
    bool writeLittleEndian(std::ostream &output, Integer value)
    {
        static_assert(std::is_unsigned<Integer>::value, "Unsigned integer required");

        char bytes[sizeof(Integer)];
        for (std::size_t i = 0; i < sizeof(Integer); ++i)
        {
            bytes[i] = static_cast<char>((value >> (i * 8U)) & 0xffU);
        }

        output.write(bytes, static_cast<std::streamsize>(sizeof(bytes)));
        return static_cast<bool>(output);
    }

    template <typename Integer>
    bool readLittleEndian(std::istream &input, Integer &value)
    {
        static_assert(std::is_unsigned<Integer>::value, "Unsigned integer required");

        char bytes[sizeof(Integer)];
        input.read(bytes, static_cast<std::streamsize>(sizeof(bytes)));
        if (!input)
        {
            return false;
        }

        value = 0;
        for (std::size_t i = 0; i < sizeof(Integer); ++i)
        {
            value |= static_cast<Integer>(
                         static_cast<unsigned char>(bytes[i]))
                     << (i * 8U);
        }

        return true;
    }

    template <typename Integer>
    void appendLittleEndian(std::string &output, Integer value)
    {
        static_assert(std::is_unsigned<Integer>::value, "Unsigned integer required");
        for (std::size_t i = 0; i < sizeof(Integer); ++i)
        {
            output.push_back(static_cast<char>((value >> (i * 8U)) & 0xffU));
        }
    }

    template <typename Integer>
    bool readBufferLittleEndian(const std::string &input,
                                std::size_t &offset,
                                Integer &value)
    {
        static_assert(std::is_unsigned<Integer>::value, "Unsigned integer required");

        if (offset > input.size() || input.size() - offset < sizeof(Integer))
        {
            return false;
        }

        value = 0;
        for (std::size_t i = 0; i < sizeof(Integer); ++i)
        {
            value |= static_cast<Integer>(
                         static_cast<unsigned char>(input[offset + i]))
                     << (i * 8U);
        }

        offset += sizeof(Integer);
        return true;
    }

    bool validateSnapshotLayout(
        const FileSystem &fileSystem,
        const std::vector<Block> &snapshot,
        const std::vector<FileManifestEntry> &entries,
        std::vector<std::string> *restoredContents,
        std::string &errorMessage)
    {
        if (snapshot.size() != static_cast<std::size_t>(fileSystem.diskCapacity()))
        {
            errorMessage = "The block snapshot has the wrong disk capacity.";
            return false;
        }

        std::vector<unsigned char> owned(snapshot.size(), 0U);
        std::vector<std::string> contents;
        contents.reserve(entries.size());

        for (const FileManifestEntry &entry : entries)
        {
            if (entry.file == nullptr || entry.file->size < 0 || entry.file->blockCount < 0)
            {
                errorMessage = "Filesystem metadata contains an invalid file size or block count.";
                return false;
            }

            const std::int64_t fileSize = entry.file->size;
            const int expectedBlocks = static_cast<int>(
                (fileSize + BlockManager::BLOCK_SIZE - 1) / BlockManager::BLOCK_SIZE);

            if (entry.file->blockCount != expectedBlocks)
            {
                errorMessage = "A file's saved size does not match its block count.";
                return false;
            }

            std::string content;
            content.reserve(static_cast<std::size_t>(entry.file->size));

            if (expectedBlocks == 0)
            {
                if (entry.file->firstBlock != nullptr)
                {
                    errorMessage = "An empty file unexpectedly references a disk block.";
                    return false;
                }
            }
            else
            {
                const int firstBlockId = entry.firstBlockId;
                if (firstBlockId < 0 ||
                    firstBlockId > fileSystem.diskCapacity() - expectedBlocks)
                {
                    errorMessage = "A file references a block outside the virtual disk.";
                    return false;
                }

                for (int offset = 0; offset < expectedBlocks; ++offset)
                {
                    const int blockId = firstBlockId + offset;
                    const Block &block = snapshot[static_cast<std::size_t>(blockId)];

                    if (block.blockId != blockId || !block.isUsed || owned[static_cast<std::size_t>(blockId)] != 0U)
                    {
                        errorMessage = "A file has a missing, free, or multiply-owned disk block.";
                        return false;
                    }

                    const std::size_t expectedLength =
                        offset + 1 < expectedBlocks
                            ? static_cast<std::size_t>(BlockManager::BLOCK_SIZE)
                            : static_cast<std::size_t>(
                                  fileSize -
                                  static_cast<std::int64_t>(BlockManager::BLOCK_SIZE) *
                                      (expectedBlocks - 1));

                    if (block.data.size() != expectedLength)
                    {
                        errorMessage = "A disk block has an invalid content length.";
                        return false;
                    }

                    owned[static_cast<std::size_t>(blockId)] = 1U;
                    content.append(block.data);
                }
            }

            if (content.size() != static_cast<std::size_t>(entry.file->size))
            {
                errorMessage = "Reconstructed content length does not match file metadata.";
                return false;
            }

            contents.push_back(std::move(content));
        }

        for (std::size_t i = 0; i < snapshot.size(); ++i)
        {
            if (snapshot[i].blockId != static_cast<int>(i) ||
                snapshot[i].data.size() > static_cast<std::size_t>(BlockManager::BLOCK_SIZE) ||
                (!snapshot[i].isUsed && !snapshot[i].data.empty()) ||
                (snapshot[i].isUsed != (owned[i] != 0U)))
            {
                errorMessage = "The snapshot contains an orphaned or inconsistent disk block.";
                return false;
            }
        }

        if (restoredContents != nullptr)
        {
            *restoredContents = std::move(contents);
        }

        return true;
    }

    bool readSnapshot(const std::filesystem::path &path,
                      int expectedCapacity,
                      std::uint64_t expectedManifest,
                      std::vector<Block> &snapshot,
                      std::string &errorMessage)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input.is_open())
        {
            errorMessage = "Could not open the disk-content snapshot.";
            return false;
        }

        char magic[sizeof(kMagic)];
        input.read(magic, static_cast<std::streamsize>(sizeof(magic)));
        if (!input || !std::equal(std::begin(kMagic), std::end(kMagic), std::begin(magic)))
        {
            errorMessage = "The disk-content snapshot has an invalid file signature.";
            return false;
        }

        std::uint32_t version = 0;
        std::uint32_t blockSize = 0;
        std::uint32_t blockCount = 0;
        std::uint64_t manifestHash = 0;
        std::uint64_t payloadSize = 0;
        std::uint32_t expectedCrc = 0;

        if (!readLittleEndian(input, version) ||
            !readLittleEndian(input, blockSize) ||
            !readLittleEndian(input, blockCount) ||
            !readLittleEndian(input, manifestHash) ||
            !readLittleEndian(input, payloadSize) ||
            !readLittleEndian(input, expectedCrc))
        {
            errorMessage = "The disk-content snapshot header is incomplete.";
            return false;
        }

        if (version != kFormatVersion)
        {
            errorMessage = "The disk-content snapshot version is not supported.";
            return false;
        }

        if (blockSize != static_cast<std::uint32_t>(BlockManager::BLOCK_SIZE) ||
            blockCount != static_cast<std::uint32_t>(expectedCapacity))
        {
            errorMessage = "The disk-content snapshot does not match this virtual disk.";
            return false;
        }

        if (expectedManifest != 0 && manifestHash != expectedManifest)
        {
            errorMessage = "The snapshot does not match the restored filesystem metadata.";
            return false;
        }

        const std::uint64_t minimumPayload =
            static_cast<std::uint64_t>(expectedCapacity) * 9ULL;
        const std::uint64_t maximumPayload =
            static_cast<std::uint64_t>(expectedCapacity) *
            (9ULL + static_cast<std::uint64_t>(BlockManager::BLOCK_SIZE));

        if (payloadSize < minimumPayload || payloadSize > maximumPayload ||
            payloadSize > static_cast<std::uint64_t>(
                              std::numeric_limits<std::size_t>::max()))
        {
            errorMessage = "The disk-content snapshot payload length is invalid.";
            return false;
        }

        std::string payload(static_cast<std::size_t>(payloadSize), '\0');
        input.read(payload.data(), static_cast<std::streamsize>(payload.size()));
        if (!input)
        {
            errorMessage = "The disk-content snapshot is truncated.";
            return false;
        }

        if (input.peek() != std::char_traits<char>::eof())
        {
            errorMessage = "The disk-content snapshot contains unexpected trailing data.";
            return false;
        }

        if (calculateCrc32(payload) != expectedCrc)
        {
            errorMessage = "The disk-content snapshot failed its CRC check.";
            return false;
        }

        std::vector<Block> loadedBlocks;
        loadedBlocks.reserve(static_cast<std::size_t>(expectedCapacity));
        std::size_t offset = 0;

        for (int i = 0; i < expectedCapacity; ++i)
        {
            std::uint32_t blockId = 0;
            std::uint32_t dataLength = 0;

            if (!readBufferLittleEndian(payload, offset, blockId) ||
                offset >= payload.size())
            {
                errorMessage = "The disk-content snapshot contains an incomplete block record.";
                return false;
            }

            const unsigned char usedByte =
                static_cast<unsigned char>(payload[offset++]);

            if (usedByte > 1U ||
                !readBufferLittleEndian(payload, offset, dataLength) ||
                dataLength > static_cast<std::uint32_t>(BlockManager::BLOCK_SIZE) ||
                offset > payload.size() ||
                payload.size() - offset < dataLength ||
                blockId != static_cast<std::uint32_t>(i) ||
                (usedByte == 0U && dataLength != 0U) ||
                (usedByte == 1U && dataLength == 0U))
            {
                errorMessage = "The disk-content snapshot contains an invalid block record.";
                return false;
            }

            Block block;
            block.blockId = static_cast<int>(blockId);
            block.isUsed = usedByte == 1U;
            block.data.assign(payload.data() + offset, dataLength);
            offset += dataLength;

            loadedBlocks.push_back(std::move(block));
        }

        if (offset != payload.size())
        {
            errorMessage = "The disk-content snapshot has extra block payload data.";
            return false;
        }

        snapshot = std::move(loadedBlocks);
        return true;
    }

    bool writeSnapshot(const std::filesystem::path &path,
                       int blockSize,
                       std::uint64_t manifestHash,
                       const std::vector<Block> &snapshot,
                       std::string &errorMessage)
    {
        std::string payload;

        for (const Block &block : snapshot)
        {
            appendLittleEndian(payload, static_cast<std::uint32_t>(block.blockId));
            payload.push_back(block.isUsed ? '\1' : '\0');
            appendLittleEndian(payload, static_cast<std::uint32_t>(block.data.size()));
            payload.append(block.data);
        }

        const std::filesystem::path temporaryPath(path.string() + ".tmp");
        {
            std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
            if (!output.is_open())
            {
                errorMessage = "Could not create a temporary disk-content snapshot.";
                return false;
            }

            output.write(kMagic, static_cast<std::streamsize>(sizeof(kMagic)));
            const bool headerWritten =
                writeLittleEndian(output, kFormatVersion) &&
                writeLittleEndian(output, static_cast<std::uint32_t>(blockSize)) &&
                writeLittleEndian(output, static_cast<std::uint32_t>(snapshot.size())) &&
                writeLittleEndian(output, manifestHash) &&
                writeLittleEndian(output, static_cast<std::uint64_t>(payload.size())) &&
                writeLittleEndian(output, calculateCrc32(payload));

            if (!headerWritten)
            {
                errorMessage = "Could not write the disk-content snapshot header.";
                output.close();
                std::error_code ignored;
                std::filesystem::remove(temporaryPath, ignored);
                return false;
            }

            if (!payload.empty())
            {
                output.write(payload.data(), static_cast<std::streamsize>(payload.size()));
            }

            output.flush();
            if (!output)
            {
                errorMessage = "Could not finish writing the disk-content snapshot.";
                output.close();
                std::error_code ignored;
                std::filesystem::remove(temporaryPath, ignored);
                return false;
            }
        }

        std::error_code renameError;
        std::filesystem::rename(temporaryPath, path, renameError);
        if (renameError)
        {
            errorMessage = "Could not atomically replace the disk-content snapshot: " +
                           renameError.message();
            std::error_code ignored;
            std::filesystem::remove(temporaryPath, ignored);
            return false;
        }

        return true;
    }

    void attemptRepairPrimary(const std::filesystem::path &primary,
                              const std::filesystem::path &backup)
    {
        const std::filesystem::path temporary(primary.string() + ".restore.tmp");
        std::error_code error;

        std::filesystem::copy_file(
            backup, temporary,
            std::filesystem::copy_options::overwrite_existing,
            error);

        if (error)
        {
            return;
        }

        std::filesystem::rename(temporary, primary, error);
        if (error)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
        }
    }
}

bool FileSystem::saveDiskContents(const std::string &filePath,
                                  std::string *errorMessage) const
{
    if (errorMessage != nullptr)
    {
        errorMessage->clear();
    }

    if (filePath.empty())
    {
        setError(errorMessage, "A disk-content snapshot path is required.");
        return false;
    }

    std::vector<FileManifestEntry> entries = collectManifestFiles(*this);

    const std::uint64_t manifestHash =
        calculateManifestHash(diskCapacity(), entries);

    std::vector<Block> snapshot;
    snapshot.reserve(static_cast<std::size_t>(diskCapacity()));

    for (int i = 0; i < diskCapacity(); ++i)
    {
        snapshot.push_back(blockAt(i));
    }

    std::string validationError;
    if (!validateSnapshotLayout(*this, snapshot, entries, nullptr, validationError))
    {
        setError(errorMessage, validationError);
        return false;
    }

    const std::filesystem::path path(filePath);
    const std::filesystem::path backupPath(filePath + ".bak");

    // Preserve the previous snapshot only when it is complete and matches
    // the current metadata layout. Never overwrite a known-good backup with
    // a truncated or stale primary file.
    std::error_code existsError;
    const bool primaryExists = std::filesystem::exists(path, existsError);
    if (existsError)
    {
        setError(errorMessage,
                 "Could not inspect the existing disk-content snapshot: " +
                     existsError.message());
        return false;
    }

    if (primaryExists)
    {
        std::vector<Block> previousSnapshot;
        std::string previousError;

        // Preserve a structurally valid previous generation even when its metadata
        // layout differs from the state currently being saved. loadState() validates
        // the metadata/block pair by fingerprint during recovery.
        if (readSnapshot(path, diskCapacity(), 0, previousSnapshot, previousError))
        {
            std::error_code copyError;
            std::filesystem::copy_file(
                path, backupPath,
                std::filesystem::copy_options::overwrite_existing,
                copyError);
            if (copyError)
            {
                setError(errorMessage,
                         "Could not preserve the previous disk-content snapshot: " +
                             copyError.message());
                return false;
            }
        }
    }

    std::string writeError;
    if (!writeSnapshot(path, BlockManager::BLOCK_SIZE, manifestHash,
                       snapshot, writeError))
    {
        setError(errorMessage, writeError);
        return false;
    }

    return true;
}

bool FileSystem::loadDiskContents(const std::string &filePath,
                                  bool *recoveredFromBackup,
                                  std::string *errorMessage)
{
    if (recoveredFromBackup != nullptr)
    {
        *recoveredFromBackup = false;
    }
    if (errorMessage != nullptr)
    {
        errorMessage->clear();
    }

    if (filePath.empty())
    {
        setError(errorMessage, "A disk-content snapshot path is required.");
        return false;
    }

    std::vector<FileManifestEntry> entries = collectManifestFiles(*this);
    const std::uint64_t manifestHash =
        calculateManifestHash(diskCapacity(), entries);

    std::vector<Block> snapshot;
    std::vector<std::string> restoredContents;
    std::string primaryError;
    bool loadedFromPrimary =
        readSnapshot(filePath, diskCapacity(), manifestHash,
                     snapshot, primaryError) &&
        validateSnapshotLayout(*this, snapshot, entries,
                               &restoredContents, primaryError);

    bool recovered = false;
    if (!loadedFromPrimary)
    {
        std::vector<Block> backupSnapshot;
        std::vector<std::string> backupContents;
        std::string backupError;
        const std::filesystem::path backupPath(filePath + ".bak");

        const bool loadedFromBackup =
            readSnapshot(backupPath, diskCapacity(), manifestHash,
                         backupSnapshot, backupError) &&
            validateSnapshotLayout(*this, backupSnapshot, entries,
                                   &backupContents, backupError);

        if (!loadedFromBackup)
        {
            setError(errorMessage,
                     "Primary snapshot rejected: " + primaryError +
                         " Backup recovery failed: " + backupError);
            return false;
        }

        snapshot = std::move(backupSnapshot);
        restoredContents = std::move(backupContents);
        recovered = true;
    }

    if (!impl_->blockManager.restoreSnapshot(std::move(snapshot)))
    {
        setError(errorMessage,
                 "The validated block snapshot could not be applied to the virtual disk.");
        return false;
    }

    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        entries[i].file->content.swap(restoredContents[i]);
    }

    if (recovered)
    {
        if (recoveredFromBackup != nullptr)
        {
            *recoveredFromBackup = true;
        }

        attemptRepairPrimary(
            std::filesystem::path(filePath),
            std::filesystem::path(filePath + ".bak"));
    }

    return true;
}
