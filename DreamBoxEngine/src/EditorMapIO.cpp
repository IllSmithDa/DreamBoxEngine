#include "DreamBox/EditorMapIO.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace DreamBox
{
    namespace fs = std::filesystem;

    namespace
    {
        bool IsMarker(char c)
        {
            switch (c)
            {
            case '.': case '#': case 'P': case 'C':
            case 'D': case 'G': case 'E':
                return true;
            default:
                return false;
            }
        }

        bool Validate(const EditorMapIO::Grid& grid,
                      bool requireSpawn, std::string& error)
        {
            int spawnCount = 0;
            for (int row = 0; row < EditorMapIO::Rows; ++row)
            {
                for (int col = 0; col < EditorMapIO::Columns; ++col)
                {
                    const char marker = grid[row][col];
                    if (!IsMarker(marker))
                    {
                        error = "Unknown map marker at column " +
                            std::to_string(col) + ", row " +
                            std::to_string(row);
                        return false;
                    }
                    if (marker == 'P')
                    {
                        ++spawnCount;
                    }
                }
            }
            if (spawnCount > 1 || (requireSpawn && spawnCount != 1))
            {
                error = requireSpawn
                    ? "Map must contain exactly one player spawn (P)"
                    : "Map contains multiple player spawns (P)";
                return false;
            }
            return true;
        }

        void AppendMaps(std::vector<EditorMapIO::FileEntry>& result,
                        const fs::path& directory, bool bundled)
        {
            std::error_code ec;
            if (!fs::is_directory(directory, ec))
            {
                return;
            }
            fs::directory_iterator it(directory, fs::directory_options::skip_permission_denied, ec);
            const fs::directory_iterator end;
            while (!ec && it != end)
            {
                const auto& entry = *it;
                std::error_code fileError;
                if (!entry.is_symlink(fileError) &&
                    entry.is_regular_file(fileError) &&
                    entry.path().extension() == ".txt")
                {
                    result.push_back({entry.path(), entry.path().filename().string(), bundled});
                }
                it.increment(ec);
            }
        }
    }

    EditorMapIO::Grid EditorMapIO::Blank()
    {
        Grid grid{};
        for (Row& row : grid)
        {
            row.fill('.');
        }
        return grid;
    }

    bool EditorMapIO::Read(const fs::path& file, Grid& grid, std::string& error)
    {
        std::ifstream stream(file, std::ios::binary);
        if (!stream)
        {
            error = "Cannot open map: " + file.filename().string();
            return false;
        }

        Grid pending = Blank();
        std::string line;
        for (int row = 0; row < Rows; ++row)
        {
            if (!std::getline(stream, line))
            {
                error = "Map requires exactly 18 rows";
                return false;
            }
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            if (line.size() != Columns)
            {
                error = "Row " + std::to_string(row + 1) +
                    " must be exactly 32 characters";
                return false;
            }
            std::copy(line.begin(), line.end(), pending[row].begin());
        }

        // Reject additional nonempty rows; a final line terminator is fine.
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            if (!line.empty())
            {
                error = "Map has more than 18 rows";
                return false;
            }
        }
        if (stream.bad())
        {
            error = "Read error while loading map";
            return false;
        }
        if (!Validate(pending, false, error))
        {
            return false;
        }

        grid = pending; // Commit only when the entire map is valid.
        return true;
    }

    bool EditorMapIO::Write(const fs::path& file, const Grid& grid,
                            bool overwrite, std::string& error)
    {
        if (!Validate(grid, true, error))
        {
            return false;
        }
        if (file.extension() != ".txt" || file.filename().empty())
        {
            error = "Only .txt map filenames are supported";
            return false;
        }

        std::error_code ec;
        fs::create_directories(file.parent_path(), ec);
        if (ec)
        {
            error = "Cannot create user_maps directory: " + ec.message();
            return false;
        }
        if (fs::is_symlink(file, ec))
        {
            error = "Refusing to overwrite a symbolic link";
            return false;
        }
        ec.clear();
        const bool exists = fs::exists(file, ec);
        if (ec || (exists && !overwrite))
        {
            error = ec ? ec.message() : "File already exists; use Save or another filename";
            return false;
        }

        const fs::path temp = file.string() + ".tmp";
        {
            std::ofstream output(temp, std::ios::binary | std::ios::trunc);
            if (!output)
            {
                error = "Unable to create temporary map file";
                return false;
            }
            for (const Row& row : grid)
            {
                output.write(row.data(), Columns);
                output.put('\n');
            }
            output.close();
            if (!output)
            {
                error = "Write failed; the original file was not changed";
                fs::remove(temp, ec);
                return false;
            }
        }

        // Keep a one-version backup of existing user maps before replacing.
        if (exists)
        {
            const fs::path backup = file.string() + ".bak";
            fs::copy_file(file, backup, fs::copy_options::overwrite_existing, ec);
            if (ec)
            {
                error = "Backup failed: " + ec.message();
                fs::remove(temp, ec);
                return false;
            }
            ec.clear();
            fs::remove(file, ec); // Windows rename() cannot replace an existing file.
            if (ec)
            {
                error = "Cannot replace old map: " + ec.message();
                fs::remove(temp, ec);
                return false;
            }
        }

        ec.clear();
        fs::rename(temp, file, ec);
        if (ec)
        {
            // Restore the backup if swapping the file failed.
            if (exists)
            {
                std::error_code restoreError;
                fs::copy_file(file.string() + ".bak", file,
                              fs::copy_options::overwrite_existing, restoreError);
            }
            error = "Failed to finalize map save: " + ec.message();
            fs::remove(temp, ec);
            return false;
        }
        return true;
    }

    std::vector<EditorMapIO::FileEntry> EditorMapIO::List(
        const fs::path& bundledDirectory, const fs::path& userDirectory)
    {
        std::vector<FileEntry> files;
        AppendMaps(files, bundledDirectory, true);
        AppendMaps(files, userDirectory, false);
        std::sort(files.begin(), files.end(),
                  [](const FileEntry& a, const FileEntry& b)
                  {
                      if (a.bundled != b.bundled)
                      {
                          return a.bundled > b.bundled;
                      }
                      return a.name < b.name;
                  });
        return files;
    }

    fs::path EditorMapIO::NextAvailableName(
        const fs::path& bundledDirectory, const fs::path& userDirectory)
    {
        for (int number = 1; number < 100000; ++number)
        {
            std::ostringstream name;
            name << "level_" << std::setw(2) << std::setfill('0')
                 << number << ".txt";
            const fs::path candidate = userDirectory / name.str();
            std::error_code ec;
            const bool inBundle = fs::exists(bundledDirectory / name.str(), ec);
            if (ec) continue;
            const bool inUser = fs::exists(candidate, ec);
            if (!ec && !inBundle && !inUser)
            {
                return candidate;
            }
        }
        return {};
    }
}
