#include "DreamBox/TerrainMap.h"

#include <stdexcept>

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error("Failed: " #expr); } while (false)
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main()
{
    using DreamBox::TerrainMap;
    auto blank = DreamBox::EditorMapIO::Blank();
    blank[2][3] = 'P';
    blank[5][6] = 'g';
    blank[7][8] = 'd';
    blank[9][10] = 'r';
    REQUIRE(TerrainMap::IsWalkableFloor('.'));
    REQUIRE(TerrainMap::IsWalkableFloor('g'));
    REQUIRE(TerrainMap::IsWalkableFloor('d'));
    REQUIRE(TerrainMap::IsWalkableFloor('r'));
    REQUIRE(!TerrainMap::IsWalkableFloor('#'));
    REQUIRE(!TerrainMap::IsWalkableFloor('P'));

    const auto oldStyle = TerrainMap::LegacyTiles(blank);
    REQUIRE(oldStyle[2][3] == 'P');
    REQUIRE(oldStyle[5][6] == '.');
    REQUIRE(oldStyle[7][8] == '.');
    REQUIRE(oldStyle[9][10] == '.');

    const auto dir = std::filesystem::temp_directory_path() /
                     "dreambox_terrain_phase14_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const auto mapPath = dir / "sample.txt";
    const auto renamed = dir / "renamed.txt";
    std::string error;
    REQUIRE(TerrainMap::Write(mapPath, blank, error));
    auto loaded = oldStyle;
    REQUIRE(TerrainMap::Read(mapPath, loaded, error));
    REQUIRE(loaded == blank);

    REQUIRE(TerrainMap::MoveSidecar(mapPath, renamed, error));
    REQUIRE(!std::filesystem::exists(TerrainMap::SidecarPath(mapPath)));
    REQUIRE(std::filesystem::exists(TerrainMap::SidecarPath(renamed)));
    auto restored = oldStyle;
    REQUIRE(TerrainMap::Read(renamed, restored, error) && restored == blank);

    // Legacy map without sidecar remains unaffected.
    std::filesystem::remove(TerrainMap::SidecarPath(renamed));
    auto untouched = oldStyle;
    REQUIRE(TerrainMap::Read(renamed, untouched, error));
    REQUIRE(untouched == oldStyle);

    // Invalid sidecar must fail atomically, retaining the original map.
    {
        std::ofstream broken(TerrainMap::SidecarPath(renamed));
        broken << "DREAMBOX_TERRAIN_V1\nTOO SHORT\n";
    }
    untouched = oldStyle;
    REQUIRE(!TerrainMap::Read(renamed, untouched, error));
    REQUIRE(untouched == oldStyle);

    // Old spawn/exit/wall symbols cannot be overwritten by the companion.
    auto overlap = DreamBox::EditorMapIO::Blank();
    overlap[2][3] = 'P';
    auto decoratedSpawn = overlap;
    decoratedSpawn[2][3] = 'g';
    REQUIRE(TerrainMap::Write(renamed, decoratedSpawn, error));
    REQUIRE(!TerrainMap::Read(renamed, overlap, error));
    REQUIRE(overlap[2][3] == 'P');

    // Re-saving after erasing paint must clear the previous terrain.
    REQUIRE(TerrainMap::Write(renamed, oldStyle, error));
    auto cleared = oldStyle;
    REQUIRE(TerrainMap::Read(renamed, cleared, error));
    REQUIRE(cleared == oldStyle);

    std::filesystem::remove_all(dir);
    std::cout << "TerrainMapTests passed\n";
}
