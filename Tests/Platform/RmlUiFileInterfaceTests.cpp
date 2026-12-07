#include "Platform/RmlUiFileInterface.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace Abomination::Platform
{
    // RmlUi gives the names of files in UTF-8: a file in a folder with a Cyrillic name opens, reads and seeks.
    TEST(RmlUiFileInterface, OpensFileInFolderWithCyrillicName)
    {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / u8"AbominationШрифтПривет";
        std::filesystem::create_directories(folder);
        const std::filesystem::path path = folder / u8"Шрифт.txt";
        std::ofstream(path, std::ios::binary) << "0123456789";

        RmlUiFileInterface files;
        const std::u8string name = path.u8string();
        const Rml::FileHandle file = files.Open(Rml::String(reinterpret_cast<const char*>(name.data()), name.size()));
        ASSERT_NE(file, 0u);

        EXPECT_EQ(files.Length(file), 10u);
        char buffer[4] = {};
        EXPECT_TRUE(files.Seek(file, 3, SEEK_SET));
        EXPECT_EQ(files.Read(buffer, 4, file), 4u);
        EXPECT_EQ(std::string(buffer, 4), "3456");
        EXPECT_EQ(files.Tell(file), 7u);

        // A read past the end gets what is left, and the file can still be moved in afterwards.
        EXPECT_EQ(files.Read(buffer, 4, file), 3u);
        EXPECT_TRUE(files.Seek(file, -2, SEEK_END));
        EXPECT_EQ(files.Read(buffer, 2, file), 2u);
        EXPECT_EQ(std::string(buffer, 2), "89");
        files.Close(file);

        EXPECT_EQ(files.Open("Z:/There/Is/No/Such/File.txt"), 0u);
        std::filesystem::remove_all(folder);
    }
}
