#include <cassert>
#include <iostream>
#include <string>

#include "../src/filesystem/file_node.h"
#include "../src/filesystem/file_system.h"

int main()
{
    // UTF-8 bytes must survive a split between virtual disk blocks.
    FileSystem filesystem(8);

    const std::string originalContent =
        std::string(63, 'A') + u8"ش" + u8" اردو متن";

    FileNode *file = filesystem.createFile(
        "/Root",
        "urdu",
        ".txt",
        originalContent);

    assert(file != nullptr);
    assert(file->size == static_cast<int>(originalContent.size()));
    assert(file->blockCount == 2);

    std::string loadedContent;

    assert(filesystem.readFileContent(
        "/Root/urdu.txt",
        loadedContent));

    assert(loadedContent == originalContent);

    // Saving a longer edit must allocate the required extra blocks.
    const std::string longerContent =
        u8"IntelliFS UTF-8 editing test: اردو کامیاب. " +
        std::string(140, 'X');

    assert(filesystem.writeFileContent(
        "/Root/urdu.txt",
        longerContent));

    assert(file->size == static_cast<int>(longerContent.size()));
    assert(file->blockCount == static_cast<int>(\n        (longerContent.size() + 63) / 64));

    assert(filesystem.readFileContent(
        "/Root/urdu.txt",
        loadedContent));

    assert(loadedContent == longerContent);

    // Saving shorter content must release the unused blocks.
    const std::string shorterContent = u8"مختصر متن";

    assert(filesystem.writeFileContent(
        "/Root/urdu.txt",
        shorterContent));

    assert(file->size == static_cast<int>(shorterContent.size()));
    assert(file->blockCount == 1);
    assert(filesystem.readFileContent(
        "/Root/urdu.txt",
        loadedContent));
    assert(loadedContent == shorterContent);

    // Saving an empty document must release all of its blocks.
    assert(filesystem.writeFileContent("/Root/urdu.txt", ""));

    assert(file->size == 0);
    assert(file->blockCount == 0);
    assert(file->firstBlock == nullptr);
    assert(filesystem.usedBlockCount() == 0);

    assert(filesystem.readFileContent(
        "/Root/urdu.txt",
        loadedContent));
    assert(loadedContent.empty());

    // A failed expansion must leave the original content untouched.
    FileSystem fullDisk(2);

    const std::string startingText(64, 'A');
    assert(fullDisk.createFile(
        "/Root", "first", ".txt", startingText) != nullptr);
    assert(fullDisk.createFile(
        "/Root", "second", ".txt", std::string(64, 'B')) != nullptr);

    assert(!fullDisk.writeFileContent(
        "/Root/first.txt",
        std::string(130, 'C')));

    assert(fullDisk.readFileContent(
        "/Root/first.txt",
        loadedContent));
    assert(loadedContent == startingText);
    assert(fullDisk.usedBlockCount() == 2);

    std::cout << "All text editor backend tests passed.\n";
    return 0;
}
