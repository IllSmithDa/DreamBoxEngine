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

        // Import a validated external .txt map, never replacing an existing map.
        static bool ImportMap(const std::filesystem::path& source,
                              const std::filesystem::path& bundledDirectory,
                              const std::filesystem::path& userDirectory,
                              std::filesystem::path& imported,
                              std::string& error);

        // Rename only direct, ordinary .txt files in user_maps. The new name
        // may omit .txt, but cannot contain folders, reserved names or spaces.
        static bool RenameUserMap(const std::filesystem::path& selected,
                                  const std::filesystem::path& bundledDirectory,
                                  const std::filesystem::path& userDirectory,
                                  const std::string& newName,
                                  std::filesystem::path& renamed,
                                  std::string& error);

        // Soft-delete user maps by moving them to user_maps/.trash/.
        static bool TrashUserMap(const std::filesystem::path& selected,
                                 const std::filesystem::path& userDirectory,
                                 std::filesystem::path& trashed,
                                 std::string& error);

        static std::vector<FileEntry> ListTrashed(
            const std::filesystem::path& userDirectory);
        static bool RestoreUserMap(const std::filesystem::path& trashedFile,
                                   const std::filesystem::path& bundledDirectory,
                                   const std::filesystem::path& userDirectory,
                                   std::filesystem::path& restored,
                                   std::string& error);
    };
}
