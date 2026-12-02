#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace DreamBox
{
    // File I/O is intentionally separate from the SDL editor scene.
    // It can be used by a future importer, file browser, and unit tests.
    struct EditorMapIO
    {
        static constexpr int Columns = 32;
        static constexpr int Rows = 18;
        using Row = std::array<char, Columns>;
        using Grid = std::array<Row, Rows>;

        struct FileEntry
        {
            std::filesystem::path path;
            std::string name;
            bool bundled = false;
        };

        static Grid Blank();
        static bool Read(const std::filesystem::path& file,
                         Grid& grid, std::string& error);
        static bool Write(const std::filesystem::path& file,
                          const Grid& grid, bool overwrite,
                          std::string& error);
        static std::vector<FileEntry> List(
            const std::filesystem::path& bundledDirectory,
            const std::filesystem::path& userDirectory);
        static std::filesystem::path NextAvailableName(
            const std::filesystem::path& bundledDirectory,
            const std::filesystem::path& userDirectory);
    };
}
