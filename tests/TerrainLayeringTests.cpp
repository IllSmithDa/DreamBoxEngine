#include "DreamBox/TerrainMap.h"
#include "DreamBox/EditorCombinedHistory.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#define CHECK(x) do { if (!(x)) throw std::runtime_error("Terrain layer assertion: " #x); } while (false)

int main()
{
    using DreamBox::EditorMapIO;
    using DreamBox::TerrainMap;
    auto markers = EditorMapIO::Blank();
    auto ground = EditorMapIO::Blank();
    DreamBox::WorldObjectLayer objects;
    DreamBox::EditorCombinedHistory history(objects, &ground);
    history.Reset(markers);

    // Grass must be paintable without replacing an existing gold sprite marker.
    markers[3][4] = 'G';
    history.Reset(markers);
    history.BeginStroke(markers);
    CHECK(TerrainMap::PaintGround(markers, ground, 4, 3, 'g'));
    CHECK(markers[3][4] == 'G');
    CHECK(ground[3][4] == 'g');
    CHECK(TerrainMap::VisibleGround(markers, ground, 3, 4) == 'g');
    CHECK(history.EndStroke(markers));
    CHECK(history.Undo(markers));
    CHECK(markers[3][4] == 'G' && ground[3][4] == '.');
    CHECK(history.Redo(markers));
    CHECK(markers[3][4] == 'G' && ground[3][4] == 'g');

    // Markers can be added or replaced without clearing the ground beneath.
    markers[3][4] = 'C';
    CHECK(ground[3][4] == 'g');
    markers[3][4] = 'D';
    CHECK(ground[3][4] == 'g');
    markers[3][4] = 'P';
    CHECK(ground[3][4] == 'g');
    markers[3][4] = 'E';
    CHECK(ground[3][4] == 'g');

    CHECK(TerrainMap::PaintGround(markers, ground, 4, 3, 'd'));
    CHECK(markers[3][4] == 'E' && ground[3][4] == 'd');
    CHECK(TerrainMap::PaintGround(markers, ground, 4, 3, 'r'));
    CHECK(markers[3][4] == 'E' && ground[3][4] == 'r');
    CHECK(TerrainMap::PaintGround(markers, ground, 4, 3, '.'));
    CHECK(markers[3][4] == 'E' && ground[3][4] == '.');

    // Painting a floor over a wall makes it passable, walls cannot retain grass.
    markers[5][6] = '#';
    CHECK(TerrainMap::PaintGround(markers, ground, 6, 5, 'd'));
    CHECK(markers[5][6] == '.' && ground[5][6] == 'd');
    markers[5][6] = '#';
    ground[5][6] = '.';
    CHECK(TerrainMap::VisibleGround(markers, ground, 5, 6) == '#');
    CHECK(!TerrainMap::PaintGround(markers, ground, -1, 5, 'g'));
    CHECK(!TerrainMap::PaintGround(markers, ground, 6, 5, 'P'));

    // A .terrain companion now legitimately overlays legacy G/C/D/P/E tiles.
    markers[8][9] = 'G';
    ground[8][9] = 'g';
    markers[8][10] = 'C';
    ground[8][10] = 'd';
    markers[8][11] = 'P';
    ground[8][11] = 'r';
    const auto dir = std::filesystem::temp_directory_path() /
                     "dreambox_phase14_layering_tests";
    std::filesystem::create_directories(dir);
    const auto map = dir / "terrain_overlay.txt";
    std::string error;
    CHECK(TerrainMap::Write(map, ground, error));
    auto reloadedGround = EditorMapIO::Blank();
    CHECK(TerrainMap::ReadOverlay(map, markers, reloadedGround, error));
    CHECK(reloadedGround == ground);
    CHECK(markers[8][9] == 'G' && markers[8][10] == 'C' &&
          markers[8][11] == 'P');

    // A corrupt/misaligned companion must fail without replacing current data.
    markers[8][9] = '#';
    const auto old = reloadedGround;
    CHECK(!TerrainMap::ReadOverlay(map, markers, reloadedGround, error));
    CHECK(reloadedGround == old);
    std::filesystem::remove_all(dir);
    std::cout << "TerrainLayeringTests passed\n";
}
