#include "DreamBox/EditorMapIO.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;
using DreamBox::EditorMapIO;

// Runtime checks remain active in Release / -DNDEBUG builds.
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << "FAIL: " #condition << " at line " << __LINE__ << '\n'; \
        return EXIT_FAILURE; \
    } \
} while (false)

int main()
{
    // No SDL initialization or renderer needed: storage can be tested in CI.
    const fs::path temp = fs::temp_directory_path() / "dreambox_editor_map_io_tests";
    std::error_code ec;
    fs::remove_all(temp, ec);
    const fs::path bundled = temp / "bundled";
    const fs::path user = temp / "user_maps";
    fs::create_directories(bundled);

    EditorMapIO::Grid draft = EditorMapIO::Blank();
    draft[2][4] = 'P';
    draft[3][8] = 'C';
    draft[5][11] = 'D';
    draft[6][12] = 'G';
    draft[7][18] = 'E';
    draft[0][0] = '#';
    std::string error;

    CHECK(EditorMapIO::Write(bundled / "level_01.txt", draft, false, error));
    CHECK(EditorMapIO::NextAvailableName(bundled, user).filename() == "level_02.txt");
    const fs::path saved = EditorMapIO::NextAvailableName(bundled, user);
    CHECK(EditorMapIO::Write(saved, draft, false, error));
    CHECK(!EditorMapIO::Write(saved, draft, false, error)); // no silent overwrite
    auto files = EditorMapIO::List(bundled, user);
    CHECK(files.size() == 2);
    CHECK(files[0].bundled && !files[1].bundled);

    EditorMapIO::Grid loaded = EditorMapIO::Blank();
    CHECK(EditorMapIO::Read(saved, loaded, error));
    CHECK(loaded == draft);
    draft[8][10] = 'G';
    CHECK(EditorMapIO::Write(saved, draft, true, error));
    CHECK(fs::exists(saved.string() + ".bak"));
    CHECK(EditorMapIO::Read(saved, loaded, error));
    CHECK(loaded == draft);

    // Invalid content must not corrupt the currently loaded map.
    const fs::path broken = user / "broken.txt";
    { std::ofstream out(broken); out << "##\n"; }
    auto previous = loaded;
    CHECK(!EditorMapIO::Read(broken, loaded, error));
    CHECK(loaded == previous);

    auto noSpawn = EditorMapIO::Blank();
    CHECK(!EditorMapIO::Write(user / "no_spawn.txt", noSpawn, false, error));
    CHECK(!fs::exists(user / "no_spawn.txt"));

    // Unknown marker and multiple-spawn files are rejected.
    {
        auto malformed = draft;
        malformed[4][2] = '?';
        CHECK(!EditorMapIO::Write(user / "invalid.txt", malformed, false, error));
        malformed = draft;
        malformed[4][2] = 'P';
        CHECK(!EditorMapIO::Write(user / "two_spawn.txt", malformed, false, error));
    }

    // CRLF files from Windows are accepted.
    {
        std::ofstream out(user / "winmap.txt", std::ios::binary);
        for (const auto& row : draft)
        {
            out.write(row.data(), EditorMapIO::Columns);
            out << "\r\n";
        }
    }
    CHECK(EditorMapIO::Read(user / "winmap.txt", loaded, error));
    CHECK(loaded == draft);
    // Phase 11G: Import validation, duplicate filenames, rename protection,
    // and recoverable deletion. All checks execute in Release builds too.
    {
        const fs::path outside = temp / "outside";
        fs::create_directories(outside);
        const fs::path source = outside / "custom-map.txt";
        CHECK(EditorMapIO::Write(source, draft, false, error));
        fs::path imported;
        CHECK(EditorMapIO::ImportMap(source, bundled, user, imported, error));
        CHECK(imported.filename() == "custom-map.txt");
        CHECK(fs::exists(imported));
        EditorMapIO::Grid check = EditorMapIO::Blank();
        CHECK(EditorMapIO::Read(imported, check, error));
        CHECK(check == draft);
        fs::path copy2;
        CHECK(EditorMapIO::ImportMap(source, bundled, user, copy2, error));
        CHECK(copy2.filename() == "custom-map_2.txt");
        CHECK(fs::exists(copy2));

        // Do not import malformed files, or files missing a player spawn.
        fs::path refused;
        CHECK(!EditorMapIO::ImportMap(broken, bundled, user, refused, error));
        EditorMapIO::Grid emptySpawn = EditorMapIO::Blank();
        const fs::path noSpawnExternal = outside / "no_spawn.txt";
        {
            std::ofstream out(noSpawnExternal, std::ios::binary);
            for (const auto& row : emptySpawn)
            {
                out.write(row.data(), EditorMapIO::Columns);
                out << '\n';
            }
        }
        CHECK(!EditorMapIO::ImportMap(
            noSpawnExternal, bundled, user, refused, error));

        fs::path renamed;
        CHECK(!EditorMapIO::RenameUserMap(
            bundled / "level_01.txt", bundled, user,
            "new_name.txt", renamed, error));
        CHECK(!EditorMapIO::RenameUserMap(
            imported, bundled, user, "../escape.txt", renamed, error));
        CHECK(!EditorMapIO::RenameUserMap(
            imported, bundled, user, "CON.txt", renamed, error));
        CHECK(!EditorMapIO::RenameUserMap(
            imported, bundled, user, "level_01.txt", renamed, error));
        CHECK(!EditorMapIO::RenameUserMap(
            imported, bundled, user, copy2.filename().string(), renamed, error));
        CHECK(EditorMapIO::RenameUserMap(
            imported, bundled, user, "renamed_map", renamed, error));
        CHECK(renamed.filename() == "renamed_map.txt");
        CHECK(!fs::exists(imported));
        CHECK(fs::exists(renamed));
        CHECK(EditorMapIO::Read(renamed, check, error));
        CHECK(check == draft);
        fs::path trashed;
        CHECK(!EditorMapIO::TrashUserMap(
            bundled / "level_01.txt", user, trashed, error));
        CHECK(EditorMapIO::TrashUserMap(renamed, user, trashed, error));
        CHECK(fs::exists(trashed));
        CHECK(trashed.parent_path().filename() == ".trash");
        CHECK(!fs::exists(renamed));
        CHECK(EditorMapIO::Read(trashed, check, error));
        CHECK(check == draft);
        auto afterDelete = EditorMapIO::List(bundled, user);
        for (const auto& entry : afterDelete)
        {
            CHECK(entry.path != trashed);
        }
    }

    // Phase 11H: list trashed maps and restore without overwriting
    // an existing user or bundled map.
    {
        auto trashedMaps = EditorMapIO::ListTrashed(user);
        CHECK(!trashedMaps.empty());
        const fs::path trashPath = trashedMaps.front().path;
        EditorMapIO::Grid original = EditorMapIO::Blank();
        CHECK(EditorMapIO::Read(trashPath, original, error));
        const fs::path conflicting = user / trashPath.filename();
        CHECK(EditorMapIO::Write(conflicting, original, false, error));
        fs::path restored;
        CHECK(EditorMapIO::RestoreUserMap(
            trashPath, bundled, user, restored, error));
        CHECK(fs::exists(restored));
        CHECK(restored != conflicting);
        CHECK(!fs::exists(trashPath));
        CHECK(EditorMapIO::Read(restored, loaded, error));
        CHECK(loaded == original);
        CHECK(!EditorMapIO::RestoreUserMap(
            bundled / "level_01.txt", bundled, user, restored, error));
    }

    fs::remove_all(temp, ec);
    std::cout << "EditorMapIOTests passed\n";
    return 0;
}
