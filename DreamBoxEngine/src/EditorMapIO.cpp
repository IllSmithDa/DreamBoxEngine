#include "DreamBox/EditorMapIO.h"

#include <algorithm>
#include <cctype>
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
    namespace
    {
        // Keep map names portable across Windows, Linux, and Git.
        bool NormalizeName(std::string name, std::string& result,
                           std::string& error)
        {
            if (name.size() >= 4 && name.substr(name.size() - 4) == ".txt")
            {
                name.resize(name.size() - 4);
            }
            if (name.empty() || name.size() > 48)
            {
                error = "Map name must contain 1-48 characters";
                return false;
            }
            for (unsigned char ch : name)
            {
                if (!(std::isalnum(ch) && ch < 128) && ch != '_' && ch != '-')
                {
                    error = "Use only letters, digits, underscores, or hyphens";
                    return false;
                }
            }
            std::string upper = name;
            std::transform(upper.begin(), upper.end(), upper.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            if (upper == "CON" || upper == "PRN" || upper == "AUX" ||
                upper == "NUL" || (upper.size() == 4 &&
                (upper.substr(0, 3) == "COM" || upper.substr(0, 3) == "LPT") &&
                upper[3] >= '1' && upper[3] <= '9'))
            {
                error = "That filename is reserved on Windows";
                return false;
            }
            result = name + ".txt";
            return true;
        }

        bool EnsureUserDirectory(const fs::path& userDirectory, std::string& error)
        {
            std::error_code ec;
            if (fs::is_symlink(userDirectory, ec))
            {
                error = "user_maps may not be a symbolic link";
                return false;
            }
            ec.clear();
            fs::create_directories(userDirectory, ec);
            if (ec)
            {
                error = "Cannot create user_maps: " + ec.message();
                return false;
            }
            return true;
        }

        bool IsUserMap(const fs::path& selected, const fs::path& userDirectory,
                       std::string& error)
        {
            std::error_code ec;
            const auto absoluteFile = fs::absolute(selected, ec).lexically_normal();
            if (ec)
            {
                error = "Invalid map path";
                return false;
            }
            const auto absoluteDir = fs::absolute(userDirectory, ec).lexically_normal();
            if (ec || absoluteFile.parent_path() != absoluteDir ||
                absoluteFile.extension() != ".txt")
            {
                error = "Only maps directly inside user_maps can be changed";
                return false;
            }
            ec.clear();
            if (fs::is_symlink(selected, ec) ||
                !fs::is_regular_file(selected, ec))
            {
                error = "Selected map is missing, unsafe, or not a regular file";
                return false;
            }
            return true;
        }

        bool AvailableTarget(const fs::path& target,
                             const fs::path& bundledDirectory)
        {
            std::error_code ec;
            if (fs::exists(target, ec) || ec) return false;
            ec.clear();
            if (fs::exists(bundledDirectory / target.filename(), ec) || ec)
                return false;
            return true;
        }
    }

    bool EditorMapIO::ImportMap(const fs::path& source,
                                const fs::path& bundledDirectory,
                                const fs::path& userDirectory,
                                fs::path& imported, std::string& error)
    {
        imported.clear();
        std::error_code ec;
        if (source.extension() != ".txt" || fs::is_symlink(source, ec) ||
            !fs::is_regular_file(source, ec))
        {
            error = "Choose an ordinary .txt map file";
            return false;
        }
        ec.clear();
        const auto byteCount = fs::file_size(source, ec);
        if (ec || byteCount > 8192)
        {
            error = "External map is too large or cannot be inspected";
            return false;
        }
        Grid pending = Blank();
        if (!Read(source, pending, error)) return false;
        if (!Validate(pending, true, error)) return false;
        if (!EnsureUserDirectory(userDirectory, error)) return false;

        std::string base = source.stem().string();
        // Sanitizing an imported filename does not change the map contents.
        for (char& c : base)
        {
            if (!(static_cast<unsigned char>(c) < 128 &&
                  std::isalnum(static_cast<unsigned char>(c))) &&
                c != '_' && c != '-') c = '_';
        }
        if (base.size() > 38) base.resize(38);
        if (base.empty()) base = "imported_map";
        std::string filename;
        if (!NormalizeName(base, filename, error))
        {
            base = "imported_map";
            if (!NormalizeName(base, filename, error)) return false;
        }
        fs::path target = userDirectory / filename;
        for (int n = 2; !AvailableTarget(target, bundledDirectory); ++n)
        {
            if (n > 9999)
            {
                error = "No available filename for imported map";
                return false;
            }
            target = userDirectory / (base + "_" + std::to_string(n) + ".txt");
        }
        // Write the parsed grid; never copy potentially malformed source bytes.
        if (!Write(target, pending, false, error)) return false;
        imported = target;
        return true;
    }

    bool EditorMapIO::RenameUserMap(const fs::path& selected,
                                   const fs::path& bundledDirectory,
                                   const fs::path& userDirectory,
                                   const std::string& newName,
                                   fs::path& renamed, std::string& error)
    {
        renamed.clear();
        if (!EnsureUserDirectory(userDirectory, error) ||
            !IsUserMap(selected, userDirectory, error)) return false;
        std::string filename;
        if (!NormalizeName(newName, filename, error)) return false;
        const fs::path target = userDirectory / filename;
        if (target == selected)
        {
            renamed = selected;
            return true;
        }
        if (!AvailableTarget(target, bundledDirectory))
        {
            error = "That filename already exists (or is reserved by a bundled map)";
            return false;
        }
        std::error_code ec;
        fs::rename(selected, target, ec);
        if (ec)
        {
            error = "Unable to rename map: " + ec.message();
            return false;
        }
        // The original backup intentionally remains at the old name.
        renamed = target;
        return true;
    }

    bool EditorMapIO::TrashUserMap(const fs::path& selected,
                                  const fs::path& userDirectory,
                                  fs::path& trashed, std::string& error)
    {
        trashed.clear();
        if (!EnsureUserDirectory(userDirectory, error) ||
            !IsUserMap(selected, userDirectory, error)) return false;
        const fs::path trashDir = userDirectory / ".trash";
        std::error_code ec;
        if (fs::is_symlink(trashDir, ec))
        {
            error = "Trash directory may not be a symbolic link";
            return false;
        }
        ec.clear();
        fs::create_directories(trashDir, ec);
        if (ec)
        {
            error = "Cannot create trash folder: " + ec.message();
            return false;
        }
        fs::path target = trashDir / selected.filename();
        for (int n = 2; fs::exists(target, ec) && !ec; ++n)
        {
            if (n > 9999)
            {
                error = "Trash contains too many duplicate filenames";
                return false;
            }
            target = trashDir / (selected.stem().string() + "_" +
                                std::to_string(n) + ".txt");
        }
        if (ec)
        {
            error = "Cannot inspect trash destination: " + ec.message();
            return false;
        }
        fs::rename(selected, target, ec);
        if (ec)
        {
            error = "Could not move map to trash: " + ec.message();
            return false;
        }
        trashed = target;
        return true;
    }


    std::vector<EditorMapIO::FileEntry> EditorMapIO::ListTrashed(
        const fs::path& userDirectory)
    {
        std::vector<FileEntry> entries;
        const fs::path trashDir = userDirectory / ".trash";
        std::error_code ec;
        if (fs::is_symlink(trashDir, ec) || ec) return entries;
        AppendMaps(entries, trashDir, false);
        std::sort(entries.begin(), entries.end(),
            [](const auto& a, const auto& b) { return a.name < b.name; });
        return entries;
    }

    bool EditorMapIO::RestoreUserMap(const fs::path& trashedFile,
                                    const fs::path& bundledDirectory,
                                    const fs::path& userDirectory,
                                    fs::path& restored, std::string& error)
    {
        restored.clear();
        if (!EnsureUserDirectory(userDirectory, error)) return false;
        const fs::path trashDir = userDirectory / ".trash";
        std::error_code ec;
        if (fs::is_symlink(trashDir, ec) || ec)
        {
            error = "Unsafe trash directory";
            return false;
        }
        const fs::path absoluteFile = fs::absolute(trashedFile, ec).lexically_normal();
        if (ec) { error = "Invalid trash file"; return false; }
        const fs::path absoluteTrash = fs::absolute(trashDir, ec).lexically_normal();
        if (ec || absoluteFile.parent_path() != absoluteTrash ||
            absoluteFile.extension() != ".txt" ||
            fs::is_symlink(trashedFile, ec) ||
            !fs::is_regular_file(trashedFile, ec))
        {
            error = "Only ordinary .txt files inside user_maps/.trash are restorable";
            return false;
        }
        fs::path target = userDirectory / trashedFile.filename();
        if (!AvailableTarget(target, bundledDirectory))
        {
            const std::string stem = trashedFile.stem().string().substr(0, 34);
            for (int number = 2; number < 10000; ++number)
            {
                const fs::path candidate = userDirectory /
                    (stem + "_restored_" + std::to_string(number) + ".txt");
                if (AvailableTarget(candidate, bundledDirectory))
                {
                    target = candidate;
                    break;
                }
            }
            if (!AvailableTarget(target, bundledDirectory))
            {
                error = "No available filename for restored map";
                return false;
            }
        }
        fs::rename(trashedFile, target, ec);
        if (ec)
        {
            error = "Could not restore map: " + ec.message();
            return false;
        }
        restored = target;
        return true;
    }

}
