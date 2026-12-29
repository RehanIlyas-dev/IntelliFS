#include "file_system.h"
#include "internal/file_system_impl.h"

#include "../core/linked_list.h"
#include "directory.h"
#include "file_node.h"
#include "symbolic_link.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    constexpr char kMagic[8] = {'I', 'F', 'S', 'M', 'E', 'T', 'A', '1'};
    constexpr std::uint32_t kVersion = 2;
    constexpr std::uint32_t kLegacyVersion = 1;
    constexpr std::uint64_t kMaxPayload = 64ULL * 1024ULL * 1024ULL;
    constexpr std::uint64_t kMaxRecords = 1000000ULL;
    constexpr std::uint64_t kMaxString = 1024ULL * 1024ULL;

    struct DirectoryRecord
    {
        std::uint8_t tree = 0;
        std::string path;
        std::uint8_t readOnly = 0;
    };
    struct FileRecord
    {
        std::uint8_t tree = 0;
        std::string path, name, extension;
        std::int64_t size = 0, createdAt = 0, modifiedAt = 0;
        std::int32_t firstBlockId = -1, blockCount = 0;
        std::uint8_t readOnly = 0;
    };
    struct LinkRecord
    {
        std::string path, target;
    };
    struct MappingRecord
    {
        std::string key, value;
    };
    struct RefRecord
    {
        std::int32_t blockId = -1;
        std::uint32_t count = 0;
    };
    struct Metadata
    {
        std::uint32_t capacity = 0;
        std::vector<DirectoryRecord> directories;
        std::vector<FileRecord> files;
        std::vector<LinkRecord> links;
        std::vector<MappingRecord> binFiles, binDirectories;
        std::vector<RefRecord> references;
    };

    void setError(std::string *out, const std::string &message)
    {
        if (out != nullptr)
            *out = message;
    }

    std::uint32_t checksum(const std::string &data)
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

    template <typename T>
    void appendLE(std::string &out, T value)
    {
        static_assert(std::is_unsigned<T>::value, "Unsigned type required");
        for (std::size_t i = 0; i < sizeof(T); ++i)
            out.push_back(static_cast<char>((value >> (i * 8U)) & 0xffU));
    }

    template <typename T>
    bool readLE(const std::string &in, std::size_t &offset, T &value)
    {
        static_assert(std::is_unsigned<T>::value, "Unsigned type required");
        if (offset > in.size() || in.size() - offset < sizeof(T))
            return false;
        value = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i)
            value |= static_cast<T>(static_cast<unsigned char>(in[offset + i])) << (i * 8U);
        offset += sizeof(T);
        return true;
    }

    void appendString(std::string &out, const std::string &value)
    {
        appendLE(out, static_cast<std::uint64_t>(value.size()));
        out.append(value);
    }

    bool readString(const std::string &in, std::size_t &offset, std::string &value)
    {
        std::uint64_t length = 0;
        if (!readLE(in, offset, length) || length > kMaxString ||
            offset > in.size() || in.size() - offset < length)
            return false;
        value.assign(in.data() + offset, static_cast<std::size_t>(length));
        offset += static_cast<std::size_t>(length);
        return true;
    }

    bool readCount(const std::string &in, std::size_t &offset, std::uint64_t &count)
    {
        return readLE(in, offset, count) && count <= kMaxRecords;
    }

    std::string parentOf(const std::string &path)
    {
        const std::size_t slash = path.find_last_of('/');
        return slash == std::string::npos || slash == 0 ? "/" : path.substr(0, slash);
    }

    std::string leafOf(const std::string &path)
    {
        const std::size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    bool begins(const std::string &value, const std::string &prefix)
    {
        return value.size() >= prefix.size() &&
               value.compare(0, prefix.size(), prefix) == 0;
    }

    bool validName(const std::string &value)
    {
        return !value.empty() && value != "." && value != ".." &&
               value.find('/') == std::string::npos;
    }

    int blockIdForPointer(const FileSystem &fs, const Block *first)
    {
        if (first == nullptr)
            return -1;
        for (int i = 0; i < fs.diskCapacity(); ++i)
            if (&fs.blockAt(i) == first)
                return i;
        return -2;
    }

    void collectTree(const FileSystem &fs, const Directory *directory,
                     std::uint8_t tree, const std::string &path, Metadata &m)
    {
        if (directory == nullptr)
            return;
        m.directories.push_back({tree, path,
                                 static_cast<std::uint8_t>(directory->readOnly ? 1 : 0)});

        if (directory->files != nullptr)
        {
            for (int i = 0; i < directory->files->size(); ++i)
            {
                const FileNode &file = directory->files->get(i);
                m.files.push_back({tree, path + "/" + file.name + file.extension,
                                   file.name, file.extension,
                                   static_cast<std::int64_t>(file.size),
                                   static_cast<std::int64_t>(file.createdAt),
                                   static_cast<std::int64_t>(file.modifiedAt),
                                   static_cast<std::int32_t>(blockIdForPointer(fs, file.firstBlock)),
                                   static_cast<std::int32_t>(file.blockCount),
                                   static_cast<std::uint8_t>(file.readOnly ? 1 : 0)});
            }
        }

        if (tree == 0 && directory->symbolicLinks != nullptr)
        {
            for (int i = 0; i < directory->symbolicLinks->size(); ++i)
            {
                const SymbolicLink &link = directory->symbolicLinks->get(i);
                m.links.push_back({path + "/" + link.name, link.targetPath});
            }
        }

        for (Directory *child = directory->firstChild;
             child != nullptr; child = child->nextSibling)
            collectTree(fs, child, tree, path + "/" + child->name, m);
    }

    Metadata collectMetadata(const FileSystem &fs)
    {
        Metadata m;
        m.capacity = static_cast<std::uint32_t>(fs.diskCapacity());
        collectTree(fs, fs.rootDirectory(), 0, "/Root", m);
        collectTree(fs, fs.recycleBinRoot(), 1, "/RecycleBin", m);

        std::sort(m.directories.begin(), m.directories.end(),
                  [](const DirectoryRecord &a, const DirectoryRecord &b)
                  { return a.tree != b.tree ? a.tree < b.tree : a.path < b.path; });
        std::sort(m.files.begin(), m.files.end(),
                  [](const FileRecord &a, const FileRecord &b)
                  { return a.path < b.path; });
        std::sort(m.links.begin(), m.links.end(),
                  [](const LinkRecord &a, const LinkRecord &b)
                  { return a.path < b.path; });
        return m;
    }

    std::string encodePayload(const Metadata &m)
    {
        std::string out;
        appendLE(out, static_cast<std::uint64_t>(m.directories.size()));
        appendLE(out, static_cast<std::uint64_t>(m.files.size()));
        appendLE(out, static_cast<std::uint64_t>(m.links.size()));
        appendLE(out, static_cast<std::uint64_t>(m.binFiles.size()));
        appendLE(out, static_cast<std::uint64_t>(m.binDirectories.size()));
        appendLE(out, static_cast<std::uint64_t>(m.references.size()));

        for (const DirectoryRecord &r : m.directories)
        {
            out.push_back(static_cast<char>(r.tree));
            appendString(out, r.path);
            out.push_back(static_cast<char>(r.readOnly));
        }
        for (const FileRecord &r : m.files)
        {
            out.push_back(static_cast<char>(r.tree));
            appendString(out, r.path);
            appendString(out, r.name);
            appendString(out, r.extension);
            appendLE(out, static_cast<std::uint64_t>(r.size));
            appendLE(out, static_cast<std::uint64_t>(r.createdAt));
            appendLE(out, static_cast<std::uint64_t>(r.modifiedAt));
            appendLE(out, static_cast<std::uint32_t>(r.firstBlockId));
            appendLE(out, static_cast<std::uint32_t>(r.blockCount));
            out.push_back(static_cast<char>(r.readOnly));
        }
        for (const LinkRecord &r : m.links)
        {
            appendString(out, r.path);
            appendString(out, r.target);
        }
        for (const MappingRecord &r : m.binFiles)
        {
            appendString(out, r.key);
            appendString(out, r.value);
        }
        for (const MappingRecord &r : m.binDirectories)
        {
            appendString(out, r.key);
            appendString(out, r.value);
        }
        for (const RefRecord &r : m.references)
        {
            appendLE(out, static_cast<std::uint32_t>(r.blockId));
            appendLE(out, r.count);
        }
        return out;
    }

    bool decodePayload(const std::string &in, Metadata &m, std::uint32_t version)
    {
        std::size_t offset = 0;
        std::uint64_t dirs = 0, files = 0, links = 0, binFiles = 0, binDirs = 0, refs = 0;
        if (!readCount(in, offset, dirs) || !readCount(in, offset, files) ||
            !readCount(in, offset, links) || !readCount(in, offset, binFiles) ||
            !readCount(in, offset, binDirs) || !readCount(in, offset, refs))
            return false;

        m.directories.reserve(static_cast<std::size_t>(dirs));
        m.files.reserve(static_cast<std::size_t>(files));
        m.links.reserve(static_cast<std::size_t>(links));
        m.binFiles.reserve(static_cast<std::size_t>(binFiles));
        m.binDirectories.reserve(static_cast<std::size_t>(binDirs));
        m.references.reserve(static_cast<std::size_t>(refs));

        for (std::uint64_t i = 0; i < dirs; ++i)
        {
            if (offset >= in.size())
                return false;
            DirectoryRecord r;
            r.tree = static_cast<std::uint8_t>(in[offset++]);
            if (!readString(in, offset, r.path))
                return false;
            if (version >= kVersion)
            {
                if (offset >= in.size())
                    return false;
                r.readOnly = static_cast<std::uint8_t>(in[offset++]);
            }
            m.directories.push_back(std::move(r));
        }
        for (std::uint64_t i = 0; i < files; ++i)
        {
            if (offset >= in.size())
                return false;
            FileRecord r;
            r.tree = static_cast<std::uint8_t>(in[offset++]);
            std::uint64_t size = 0, created = 0, modified = 0;
            std::uint32_t first = 0, count = 0;
            if (!readString(in, offset, r.path) ||
                !readString(in, offset, r.name) ||
                !readString(in, offset, r.extension) ||
                !readLE(in, offset, size) || !readLE(in, offset, created) ||
                !readLE(in, offset, modified) || !readLE(in, offset, first) ||
                !readLE(in, offset, count))
                return false;
            r.size = static_cast<std::int64_t>(size);
            r.createdAt = static_cast<std::int64_t>(created);
            r.modifiedAt = static_cast<std::int64_t>(modified);
            r.firstBlockId = static_cast<std::int32_t>(first);
            r.blockCount = static_cast<std::int32_t>(count);
            if (version >= kVersion)
            {
                if (offset >= in.size())
                    return false;
                r.readOnly = static_cast<std::uint8_t>(in[offset++]);
            }
            m.files.push_back(std::move(r));
        }
        for (std::uint64_t i = 0; i < links; ++i)
        {
            LinkRecord r;
            if (!readString(in, offset, r.path) || !readString(in, offset, r.target))
                return false;
            m.links.push_back(std::move(r));
        }
        for (std::uint64_t i = 0; i < binFiles; ++i)
        {
            MappingRecord r;
            if (!readString(in, offset, r.key) || !readString(in, offset, r.value))
                return false;
            m.binFiles.push_back(std::move(r));
        }
        for (std::uint64_t i = 0; i < binDirs; ++i)
        {
            MappingRecord r;
            if (!readString(in, offset, r.key) || !readString(in, offset, r.value))
                return false;
            m.binDirectories.push_back(std::move(r));
        }
        for (std::uint64_t i = 0; i < refs; ++i)
        {
            std::uint32_t id = 0, count = 0;
            if (!readLE(in, offset, id) || !readLE(in, offset, count))
                return false;
            m.references.push_back({static_cast<std::int32_t>(id), count});
        }
        return offset == in.size();
    }

    bool readMetadata(const std::string &path, std::uint32_t expectedCapacity,
                      Metadata &m, std::string &error)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input.is_open())
        {
            error = "Could not open filesystem metadata.";
            return false;
        }

        char magic[8];
        input.read(magic, 8);
        if (!input || !std::equal(std::begin(kMagic), std::end(kMagic), std::begin(magic)))
        {
            error = "Filesystem metadata has an invalid signature.";
            return false;
        }

        char rawHeader[20];
        input.read(rawHeader, 20);
        if (!input)
        {
            error = "Filesystem metadata header is incomplete.";
            return false;
        }
        std::string header(rawHeader, 20);
        std::size_t offset = 0;
        std::uint32_t version = 0, capacity = 0, expectedCrc = 0;
        std::uint64_t payloadSize = 0;
        if (!readLE(header, offset, version) || !readLE(header, offset, capacity) ||
            !readLE(header, offset, payloadSize) || !readLE(header, offset, expectedCrc))
        {
            error = "Filesystem metadata header is malformed.";
            return false;
        }
        if (version != kVersion && version != kLegacyVersion)
        {
            error = "Filesystem metadata version is not supported.";
            return false;
        }
        if (capacity != expectedCapacity)
        {
            error = "Filesystem metadata belongs to a different disk capacity.";
            return false;
        }
        if (payloadSize > kMaxPayload ||
            payloadSize > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
        {
            error = "Filesystem metadata payload size is invalid.";
            return false;
        }

        std::string payload(static_cast<std::size_t>(payloadSize), '\0');
        input.read(payload.data(), static_cast<std::streamsize>(payload.size()));
        if (!input)
        {
            error = "Filesystem metadata is truncated.";
            return false;
        }
        if (input.peek() != std::char_traits<char>::eof())
        {
            error = "Filesystem metadata contains trailing data.";
            return false;
        }
        if (checksum(payload) != expectedCrc)
        {
            error = "Filesystem metadata failed its checksum.";
            return false;
        }

        m = Metadata{};
        m.capacity = capacity;
        if (!decodePayload(payload, m, version))
        {
            error = "Filesystem metadata records are malformed.";
            return false;
        }
        return true;
    }

    bool validateMetadata(const Metadata &m, int capacity, std::string &error)
    {
        if (m.capacity != static_cast<std::uint32_t>(capacity))
        {
            error = "Filesystem metadata disk capacity does not match.";
            return false;
        }

        std::set<std::string> activeDirs, binDirs, allPaths, binFilePaths;
        int activeRoot = 0, binRoot = 0;
        for (const DirectoryRecord &d : m.directories)
        {
            if (d.tree > 1)
            {
                error = "Unknown directory tree type.";
                return false;
            }
            std::set<std::string> &set = d.tree == 0 ? activeDirs : binDirs;
            if (!set.insert(d.path).second || !allPaths.insert(d.path).second)
            {
                error = "Duplicate directory path.";
                return false;
            }
            if (d.tree == 0 && d.path == "/Root")
                ++activeRoot;
            else if (d.tree == 1 && d.path == "/RecycleBin")
                ++binRoot;
            else
            {
                const std::string prefix = d.tree == 0 ? "/Root/" : "/RecycleBin/";
                if (!begins(d.path, prefix) || !validName(leafOf(d.path)))
                {
                    error = "Invalid directory path.";
                    return false;
                }
            }
        }
        if (activeRoot != 1 || binRoot != 1)
        {
            error = "Metadata must contain the active and recycle-bin roots.";
            return false;
        }
        for (const DirectoryRecord &d : m.directories)
        {
            if (d.path == "/Root" || d.path == "/RecycleBin")
                continue;
            const std::set<std::string> &set = d.tree == 0 ? activeDirs : binDirs;
            if (set.find(parentOf(d.path)) == set.end())
            {
                error = "A directory parent is missing.";
                return false;
            }
        }

        std::vector<unsigned char> occupied(static_cast<std::size_t>(capacity), 0U);
        std::map<std::int32_t, std::uint32_t> expectedRefs;
        for (const FileRecord &f : m.files)
        {
            if (f.tree > 1 || f.size < 0 ||
                f.size > std::numeric_limits<int>::max() ||
                f.blockCount < 0 || !validName(f.name) ||
                f.extension.find('/') != std::string::npos ||
                f.path != parentOf(f.path) + "/" + f.name + f.extension)
            {
                error = "Invalid file metadata.";
                return false;
            }
            const std::set<std::string> &dirs = f.tree == 0 ? activeDirs : binDirs;
            if (dirs.find(parentOf(f.path)) == dirs.end() ||
                !allPaths.insert(f.path).second)
            {
                error = "A file has a missing parent or collides with another entry.";
                return false;
            }
            const std::int64_t blocks =
                (f.size + BlockManager::BLOCK_SIZE - 1) / BlockManager::BLOCK_SIZE;
            if (f.blockCount != blocks)
            {
                error = "File size and block count disagree.";
                return false;
            }
            if (f.blockCount == 0)
            {
                if (f.firstBlockId != -1)
                {
                    error = "An empty file references a block.";
                    return false;
                }
            }
            else
            {
                if (f.firstBlockId < 0 || f.firstBlockId > capacity - f.blockCount)
                {
                    error = "A file references blocks outside the virtual disk.";
                    return false;
                }
                for (int i = 0; i < f.blockCount; ++i)
                {
                    const std::size_t id = static_cast<std::size_t>(f.firstBlockId + i);
                    if (occupied[id] != 0U)
                    {
                        error = "Two files claim the same virtual disk block.";
                        return false;
                    }
                    occupied[id] = 1U;
                }
                if (f.tree == 1)
                    expectedRefs[f.firstBlockId] += 1U;
            }
            if (f.tree == 1)
                binFilePaths.insert(f.path);
        }

        for (const LinkRecord &link : m.links)
        {
            const bool targetValid = link.target == "/Root" || begins(link.target, "/Root/");
            if (!begins(link.path, "/Root/") || !validName(leafOf(link.path)) ||
                !targetValid ||
                activeDirs.find(parentOf(link.path)) == activeDirs.end() ||
                !allPaths.insert(link.path).second)
            {
                error = "Invalid or conflicting symbolic link metadata.";
                return false;
            }
        }

        std::set<std::string> mappedFiles, originalFiles;
        for (const MappingRecord &map : m.binFiles)
        {
            if (binFilePaths.find(map.key) == binFilePaths.end() ||
                !begins(map.value, "/Root/") ||
                leafOf(map.key) != leafOf(map.value) ||
                !mappedFiles.insert(map.key).second ||
                !originalFiles.insert(map.value).second)
            {
                error = "Recycle-bin file origin mapping is invalid.";
                return false;
            }
        }
        if (mappedFiles.size() != binFilePaths.size())
        {
            error = "A recycle-bin file is missing its original path.";
            return false;
        }

        std::set<std::string> mappedDirs, originalDirs;
        for (const MappingRecord &map : m.binDirectories)
        {
            if (binDirs.find(map.key) == binDirs.end() ||
                map.key == "/RecycleBin" ||
                !begins(map.value, "/Root/") ||
                !mappedDirs.insert(map.key).second ||
                !originalDirs.insert(map.value).second)
            {
                error = "Recycle-bin directory origin mapping is invalid.";
                return false;
            }
        }

        std::map<std::int32_t, std::uint32_t> storedRefs;
        for (const RefRecord &ref : m.references)
        {
            if (ref.blockId < 0 || ref.blockId >= capacity || ref.count == 0 ||
                !storedRefs.emplace(ref.blockId, ref.count).second)
            {
                error = "Invalid recycle-bin block reference record.";
                return false;
            }
        }
        if (storedRefs != expectedRefs)
        {
            error = "Recycle-bin block reference counts do not match the saved files.";
            return false;
        }
        return true;
    }

    bool writeMetadata(const std::string &path, const Metadata &m, std::string &error)
    {
        const std::string payload = encodePayload(m);
        if (payload.size() > kMaxPayload)
        {
            error = "Filesystem metadata exceeds the size limit.";
            return false;
        }
        const std::filesystem::path target(path), temporary(path + ".tmp");
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            if (!output.is_open())
            {
                error = "Could not create temporary filesystem metadata.";
                return false;
            }
            output.write(kMagic, 8);
            std::string header;
            appendLE(header, kVersion);
            appendLE(header, m.capacity);
            appendLE(header, static_cast<std::uint64_t>(payload.size()));
            appendLE(header, checksum(payload));
            output.write(header.data(), static_cast<std::streamsize>(header.size()));
            if (!payload.empty())
                output.write(payload.data(), static_cast<std::streamsize>(payload.size()));
            output.flush();
            if (!output)
            {
                error = "Could not finish writing filesystem metadata.";
                output.close();
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                return false;
            }
        }
        std::error_code renameError;
        std::filesystem::rename(temporary, target, renameError);
        if (renameError)
        {
            error = "Could not replace filesystem metadata: " + renameError.message();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
        return true;
    }

    void assignFile(FileNode &file, const FileRecord &record, FileSystem &staged)
    {
        file.name = record.name;
        file.extension = record.extension;
        file.size = static_cast<int>(record.size);
        file.createdAt = static_cast<std::time_t>(record.createdAt);
        file.modifiedAt = static_cast<std::time_t>(record.modifiedAt);
        file.blockCount = record.blockCount;
        file.firstBlock = record.firstBlockId < 0
                              ? nullptr
                              : &staged.blockAt(record.firstBlockId);
        file.content.clear();
    }
}

bool FileSystem::saveMetadata(const std::string &filePath,
                              std::string *errorMessage) const
{
    if (errorMessage != nullptr)
        errorMessage->clear();
    if (filePath.empty())
    {
        setError(errorMessage, "A metadata file path is required.");
        return false;
    }

    Metadata metadata = collectMetadata(*this);
    impl_->binOriginalPaths.forEach([&](const std::string &key, const std::string &value)
                                    { metadata.binFiles.push_back({key, value}); });
    impl_->binDirectoryOriginalPaths.forEach([&](const std::string &key, const std::string &value)
                                             { metadata.binDirectories.push_back({key, value}); });
    impl_->blockReferenceCounts.forEach([&](int id, int count)
                                        { metadata.references.push_back({static_cast<std::int32_t>(id),
                                                                         static_cast<std::uint32_t>(count)}); });

    std::sort(metadata.binFiles.begin(), metadata.binFiles.end(),
              [](const MappingRecord &a, const MappingRecord &b)
              { return a.key < b.key; });
    std::sort(metadata.binDirectories.begin(), metadata.binDirectories.end(),
              [](const MappingRecord &a, const MappingRecord &b)
              { return a.key < b.key; });
    std::sort(metadata.references.begin(), metadata.references.end(),
              [](const RefRecord &a, const RefRecord &b)
              { return a.blockId < b.blockId; });

    std::string validationError;
    if (!validateMetadata(metadata, diskCapacity(), validationError))
    {
        setError(errorMessage, validationError);
        return false;
    }

    std::error_code existsError;
    const bool exists = std::filesystem::exists(filePath, existsError);
    if (existsError)
    {
        setError(errorMessage, "Could not inspect existing metadata: " + existsError.message());
        return false;
    }
    if (exists)
    {
        Metadata previous;
        std::string previousError;
        if (readMetadata(filePath, static_cast<std::uint32_t>(diskCapacity()),
                         previous, previousError) &&
            validateMetadata(previous, diskCapacity(), previousError))
        {
            std::error_code copyError;
            std::filesystem::copy_file(
                filePath, filePath + ".bak",
                std::filesystem::copy_options::overwrite_existing, copyError);
            if (copyError)
            {
                setError(errorMessage, "Could not preserve previous metadata: " +
                                           copyError.message());
                return false;
            }
        }
    }

    std::string writeError;
    if (!writeMetadata(filePath, metadata, writeError))
    {
        setError(errorMessage, writeError);
        return false;
    }
    return true;
}

bool FileSystem::loadMetadata(const std::string &filePath,
                              std::string *errorMessage)
{
    if (errorMessage != nullptr)
        errorMessage->clear();
    if (filePath.empty())
    {
        setError(errorMessage, "A metadata file path is required.");
        return false;
    }

    Metadata metadata;
    std::string readError;
    if (!readMetadata(filePath, static_cast<std::uint32_t>(diskCapacity()),
                      metadata, readError))
    {
        setError(errorMessage, readError);
        return false;
    }
    std::string validationError;
    if (!validateMetadata(metadata, diskCapacity(), validationError))
    {
        setError(errorMessage, validationError);
        return false;
    }

    try
    {
        FileSystem staged(diskCapacity());
        std::vector<DirectoryRecord> directories = metadata.directories;
        std::sort(directories.begin(), directories.end(),
                  [](const DirectoryRecord &a, const DirectoryRecord &b)
                  {
                      if (a.tree != b.tree)
                          return a.tree < b.tree;
                      if (a.path.size() != b.path.size())
                          return a.path.size() < b.path.size();
                      return a.path < b.path;
                  });

        for (const DirectoryRecord &record : directories)
        {
            if (record.path == "/Root" || record.path == "/RecycleBin")
                continue;
            const std::string parent = parentOf(record.path);
            const std::string name = leafOf(record.path);
            if (record.tree == 0)
            {
                Directory *created = staged.createDirectory(parent, name);
                if (created == nullptr)
                {
                    setError(errorMessage, "Could not reconstruct directory " + record.path);
                    return false;
                }
                created->readOnly = record.readOnly != 0;
            }
            else
            {
                Directory *binRoot = staged.impl_->recycleBinTree.getRoot();
                Directory *binParent = staged.impl_->pathResolver.resolveDirectory(
                    binRoot, binRoot, parent);
                Directory *created = binParent == nullptr
                                         ? nullptr
                                         : staged.impl_->recycleBinTree.createDirectory(binParent, name);
                if (created == nullptr)
                {
                    setError(errorMessage, "Could not reconstruct recycle-bin directory " +
                                               record.path);
                    return false;
                }
                created->readOnly = record.readOnly != 0;
            }
        }

        for (const FileRecord &record : metadata.files)
        {
            if (record.tree == 0)
            {
                FileNode *file = staged.createFile(
                    parentOf(record.path), record.name, record.extension, "");
                if (file == nullptr)
                {
                    setError(errorMessage, "Could not reconstruct file " + record.path);
                    return false;
                }
                assignFile(*file, record, staged);
                file->readOnly = record.readOnly != 0;
            }
            else
            {
                Directory *binRoot = staged.impl_->recycleBinTree.getRoot();
                Directory *binParent = staged.impl_->pathResolver.resolveDirectory(
                    binRoot, binRoot, parentOf(record.path));
                if (binParent == nullptr)
                {
                    setError(errorMessage, "Could not locate recycle-bin folder for " +
                                               record.path);
                    return false;
                }
                if (binParent->files == nullptr)
                    binParent->files = new LinkedList<FileNode>();
                FileNode file;
                assignFile(file, record, staged);
                file.readOnly = record.readOnly != 0;
                binParent->files->append(file);
            }
        }

        for (const LinkRecord &record : metadata.links)
        {
            if (!staged.createSymbolicLink(
                    parentOf(record.path), leafOf(record.path), record.target))
            {
                setError(errorMessage, "Could not reconstruct symbolic link " + record.path);
                return false;
            }
        }

        for (const MappingRecord &record : metadata.binFiles)
        {
            if (!staged.impl_->binOriginalPaths.insert(record.key, record.value))
            {
                setError(errorMessage, "Could not restore recycle-bin file metadata.");
                return false;
            }
        }
        for (const MappingRecord &record : metadata.binDirectories)
        {
            if (!staged.impl_->binDirectoryOriginalPaths.insert(record.key, record.value))
            {
                setError(errorMessage, "Could not restore recycle-bin directory metadata.");
                return false;
            }
        }
        for (const RefRecord &record : metadata.references)
        {
            if (!staged.impl_->blockReferenceCounts.insert(
                    record.blockId, static_cast<int>(record.count)))
            {
                setError(errorMessage, "Could not restore recycle-bin block references.");
                return false;
            }
        }

        impl_.swap(staged.impl_);
        return true;
    }
    catch (const std::exception &exception)
    {
        setError(errorMessage, std::string("Could not rebuild filesystem metadata: ") +
                                   exception.what());
        return false;
    }
}

bool FileSystem::saveState(const std::string &metadataPath,
                           const std::string &blockContentsPath,
                           std::string *errorMessage) const
{
    if (errorMessage != nullptr)
        errorMessage->clear();
    if (metadataPath.empty() || blockContentsPath.empty())
    {
        setError(errorMessage, "Both metadata and block-content paths are required.");
        return false;
    }

    const std::string metadataTemporary = metadataPath + ".state-tmp";
    const std::string blocksTemporary = blockContentsPath + ".state-tmp";
    const std::string metadataBackupTemporary = metadataPath + ".bak-tmp";
    const std::string blocksBackupTemporary = blockContentsPath + ".bak-tmp";

    // Remove leftovers from an interrupted earlier save attempt.
    std::error_code cleanupError;
    std::filesystem::remove(metadataTemporary, cleanupError);
    cleanupError.clear();
    std::filesystem::remove(metadataTemporary + ".tmp", cleanupError);
    cleanupError.clear();
    std::filesystem::remove(metadataTemporary + ".bak", cleanupError);
    cleanupError.clear();
    std::filesystem::remove(blocksTemporary, cleanupError);
    cleanupError.clear();
    std::filesystem::remove(blocksTemporary + ".tmp", cleanupError);
    cleanupError.clear();
    std::filesystem::remove(blocksTemporary + ".bak", cleanupError);
    cleanupError.clear();
    std::filesystem::remove(metadataBackupTemporary, cleanupError);
    cleanupError.clear();
    std::filesystem::remove(blocksBackupTemporary, cleanupError);

    // Build each new half under temporary names so the current state remains
    // usable until both new files are complete.
    std::string blockError;
    if (!saveDiskContents(blocksTemporary, &blockError))
    {
        setError(errorMessage, "Could not prepare disk contents: " + blockError);
        return false;
    }

    std::string metadataError;
    if (!saveMetadata(metadataTemporary, &metadataError))
    {
        setError(errorMessage, "Could not prepare filesystem metadata: " + metadataError);
        return false;
    }

    // Verify that the two temporary files belong together before promotion.
    try
    {
        FileSystem verifier(diskCapacity());
        std::string verifyMetadataError;
        std::string verifyBlockError;
        if (!verifier.loadMetadata(metadataTemporary, &verifyMetadataError) ||
            !verifier.loadDiskContents(blocksTemporary, nullptr, &verifyBlockError))
        {
            setError(errorMessage,
                     "The newly written save pair failed verification: " +
                         (verifyMetadataError.empty() ? verifyBlockError : verifyMetadataError));
            return false;
        }
    }
    catch (const std::exception &exception)
    {
        setError(errorMessage,
                 std::string("Could not verify the new save pair: ") + exception.what());
        return false;
    }

    // Back up the current primary pair only if both primary files load together
    // without recovery. This prevents overwriting a known-good backup with a
    // half-written or mismatched current pair.
    bool primaryPairIsValid = false;
    try
    {
        FileSystem previous(diskCapacity());
        bool previousUsedRecovery = false;
        if (previous.loadState(
                metadataPath, blockContentsPath, &previousUsedRecovery, nullptr) &&
            !previousUsedRecovery)
        {
            primaryPairIsValid = true;
        }
    }
    catch (...)
    {
        primaryPairIsValid = false;
    }

    if (primaryPairIsValid)
    {
        std::error_code copyError;
        std::filesystem::copy_file(
            metadataPath, metadataBackupTemporary,
            std::filesystem::copy_options::overwrite_existing, copyError);
        if (!copyError)
        {
            std::filesystem::copy_file(
                blockContentsPath, blocksBackupTemporary,
                std::filesystem::copy_options::overwrite_existing, copyError);
        }

        if (copyError)
        {
            std::filesystem::remove(metadataBackupTemporary, cleanupError);
            std::filesystem::remove(blocksBackupTemporary, cleanupError);
            setError(errorMessage,
                     "Could not prepare a matching backup pair: " + copyError.message());
            return false;
        }

        std::error_code renameError;
        std::filesystem::rename(
            metadataBackupTemporary, metadataPath + ".bak", renameError);
        if (renameError)
        {
            setError(errorMessage,
                     "Could not promote metadata backup: " + renameError.message());
            return false;
        }

        std::filesystem::rename(
            blocksBackupTemporary, blockContentsPath + ".bak", renameError);
        if (renameError)
        {
            setError(errorMessage,
                     "Could not promote block backup: " + renameError.message());
            return false;
        }
    }

    // Promote blocks first, then metadata. If the second rename fails, the
    // previous valid pair is still available as the .bak generation.
    std::error_code promoteError;
    std::filesystem::rename(blocksTemporary, blockContentsPath, promoteError);
    if (promoteError)
    {
        setError(errorMessage,
                 "Could not replace disk contents: " + promoteError.message());
        return false;
    }

    std::filesystem::rename(metadataTemporary, metadataPath, promoteError);
    if (promoteError)
    {
        setError(errorMessage,
                 "Could not replace filesystem metadata: " + promoteError.message());
        return false;
    }

    return true;
}

bool FileSystem::loadState(const std::string &metadataPath,
                           const std::string &blockContentsPath,
                           bool *recoveredFromBackup,
                           std::string *errorMessage)
{
    if (recoveredFromBackup != nullptr)
        *recoveredFromBackup = false;
    if (errorMessage != nullptr)
        errorMessage->clear();
    if (metadataPath.empty() || blockContentsPath.empty())
    {
        setError(errorMessage, "Both metadata and block-content paths are required.");
        return false;
    }

    std::string primaryError;
    {
        try
        {
            FileSystem staged(diskCapacity());
            std::string metadataError;
            std::string blockError;
            bool blockRecovered = false;

            if (!staged.loadMetadata(metadataPath, &metadataError))
            {
                primaryError = metadataError;
            }
            else if (!staged.loadDiskContents(
                         blockContentsPath, &blockRecovered, &blockError))
            {
                primaryError = blockError;
            }
            else if (blockRecovered)
            {
                // The block loader found an older .bak generation. Do not pair
                // it with the current metadata file, even if their layout happens
                // to be identical (for example, same-size edits).
                primaryError =
                    "The primary block snapshot was recovered independently; "
                    "the matching metadata and block backups must be loaded together.";
            }
            else
            {
                impl_.swap(staged.impl_);
                return true;
            }
        }
        catch (const std::exception &exception)
        {
            primaryError = exception.what();
        }
    }

    std::string backupError;
    {
        try
        {
            FileSystem staged(diskCapacity());
            std::string metadataError;
            std::string blockError;
            bool backupBlockRecovered = false;

            if (!staged.loadMetadata(metadataPath + ".bak", &metadataError))
            {
                backupError = metadataError;
            }
            else if (!staged.loadDiskContents(
                         blockContentsPath + ".bak",
                         &backupBlockRecovered,
                         &blockError))
            {
                backupError = blockError;
            }
            else if (backupBlockRecovered)
            {
                backupError =
                    "The backup block snapshot required another fallback and "
                    "could not be paired with the backup metadata.";
            }
            else
            {
                impl_.swap(staged.impl_);
                if (recoveredFromBackup != nullptr)
                {
                    *recoveredFromBackup = true;
                }
                return true;
            }
        }
        catch (const std::exception &exception)
        {
            backupError = exception.what();
        }
    }

    setError(errorMessage, "Current save rejected: " + primaryError +
                               " Backup recovery failed: " + backupError);
    return false;
}
