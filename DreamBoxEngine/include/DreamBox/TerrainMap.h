#pragma once

// Phase 14: walkable decorative ground, independent of legacy map symbols.
// No new assets required: terrain is drawn as deterministic pixel-art geometry.
// A .terrain companion keeps legacy .txt maps compatible with old Tilemap code.

#include "DreamBox/EditorMapIO.h"

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_log.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace DreamBox
{
    class TerrainMap final
    {
    public:
        using Grid = EditorMapIO::Grid;
        static constexpr int Columns = 32;
        static constexpr int Rows = 18;

        static bool IsDecorative(char c) noexcept
        {
            return c == 'g' || c == 'd' || c == 'r';
        }

        static bool IsWalkableFloor(char c) noexcept
        {
            return c == '.' || IsDecorative(c);
        }

        static Grid LegacyTiles(const Grid& grid)
        {
            Grid legacy = grid;
            for (auto& row : legacy)
                for (char& cell : row)
                    if (IsDecorative(cell)) cell = '.';
            return legacy;
        }

        static std::filesystem::path SidecarPath(const std::filesystem::path& mapPath)
        {
            auto path = mapPath;
            path.replace_extension(".terrain");
            return path;
        }

        // An absent .terrain file is normal for existing legacy maps.
        // Validate into a temporary grid so a malformed companion cannot
        // partially overwrite a loaded map.
        static bool Read(const std::filesystem::path& mapPath, Grid& base,
                         std::string& error)
        {
            error.clear();
            const auto path = SidecarPath(mapPath);
            std::error_code ec;
            if (!std::filesystem::exists(path, ec))
            {
                if (ec) { error = ec.message(); return false; }
                return true;
            }
            std::ifstream input(path, std::ios::binary);
            if (!input) { error = "cannot open terrain companion"; return false; }
            std::string line;
            if (!std::getline(input, line))
            {
                error = "terrain companion is empty";
                return false;
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line != "DREAMBOX_TERRAIN_V1")
            {
                error = "unsupported .terrain format";
                return false;
            }
            Grid restored = base;
            for (int y = 0; y < Rows; ++y)
            {
                if (!std::getline(input, line))
                {
                    error = "terrain companion has too few rows";
                    return false;
                }
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.size() != Columns)
                {
                    error = "terrain companion has incorrect width";
                    return false;
                }
                for (int x = 0; x < Columns; ++x)
                {
                    const char c = line[static_cast<std::size_t>(x)];
                    if (c != '.' && !IsDecorative(c))
                    {
                        error = "invalid terrain marker in companion";
                        return false;
                    }
                    if (IsDecorative(c))
                    {
                        if (base[y][x] != '.')
                        {
                            error = "terrain overlaps an existing map marker";
                            return false;
                        }
                        restored[y][x] = c;
                    }
                }
            }
            if (std::getline(input, line))
            {
                error = "terrain companion has too many rows";
                return false;
            }
            if (!input.eof() && input.bad())
            {
                error = "error reading terrain companion";
                return false;
            }
            base = std::move(restored);
            return true;
        }

        // Read the independent floor layer while preserving any legacy sprite
        // markers. The old Read() overload remains for existing callers/tests.
        static bool ReadOverlay(const std::filesystem::path& mapPath,
                                const Grid& markers, Grid& ground,
                                std::string& error)
        {
            Grid restored = EditorMapIO::Blank();
            if (!Read(mapPath, restored, error)) return false;
            for (int y = 0; y < Rows; ++y)
                for (int x = 0; x < Columns; ++x)
                    if (markers[y][x] == '#' && IsDecorative(restored[y][x]))
                    {
                        error = "terrain cannot overlap a wall";
                        return false;
                    }
            ground = std::move(restored);
            return true;
        }

        // Paint only the ground, leaving a chest, door, exit, spawn or gold
        // marker untouched. Painting over a wall turns it into walkable floor.
        static bool PaintGround(Grid& markers, Grid& ground,
                                int x, int y, char floor)
        {
            if (x < 0 || y < 0 || x >= Columns || y >= Rows ||
                (floor != '.' && !IsDecorative(floor))) return false;
            bool changed = false;
            if (markers[y][x] == '#')
            {
                markers[y][x] = '.';
                changed = true;
            }
            if (ground[y][x] != floor)
            {
                ground[y][x] = floor;
                changed = true;
            }
            return changed;
        }

        static char VisibleGround(const Grid& markers, const Grid& ground,
                                  int row, int col)
        {
            return markers[row][col] != '#' && IsDecorative(ground[row][col])
                 ? ground[row][col] : markers[row][col];
        }

        // Write using a temporary file. Keep the original until the new file
        // has been flushed and the backup moved into place.
        static bool Write(const std::filesystem::path& mapPath, const Grid& grid,
                          std::string& error)
        {
            error.clear();
            const auto destination = SidecarPath(mapPath);
            auto temporary = destination;
            temporary += ".tmp";
            auto backup = destination;
            backup += ".bak";
            {
                std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
                if (!out) { error = "cannot create terrain companion"; return false; }
                out << "DREAMBOX_TERRAIN_V1\n";
                for (const auto& row : grid)
                {
                    for (char c : row)
                        out.put(IsDecorative(c) ? c : '.');
                    out.put('\n');
                }
                out.flush();
                if (!out)
                {
                    error = "failed writing terrain companion";
                    return false;
                }
            }
            std::error_code ec;
            const bool hadOriginal = std::filesystem::exists(destination, ec);
            if (ec) { error = ec.message(); return false; }
            if (hadOriginal)
            {
                // Do not destroy the previous companion if it cannot be backed up.
                std::filesystem::remove(backup, ec);
                if (ec) { error = ec.message(); return false; }
                std::filesystem::rename(destination, backup, ec);
                if (ec) { error = ec.message(); return false; }
            }
            std::filesystem::rename(temporary, destination, ec);
            if (ec)
            {
                error = ec.message();
                if (hadOriginal)
                {
                    std::error_code restoreError;
                    std::filesystem::rename(backup, destination, restoreError);
                    if (restoreError) error += "; restore failed: " + restoreError.message();
                }
                return false;
            }
            return true;
        }

        static bool MoveSidecar(const std::filesystem::path& fromMap,
                                const std::filesystem::path& toMap,
                                std::string& error)
        {
            error.clear();
            const auto source = SidecarPath(fromMap);
            const auto target = SidecarPath(toMap);
            std::error_code ec;
            if (!std::filesystem::exists(source, ec))
            {
                if (ec) { error = ec.message(); return false; }
                return true;
            }
            if (std::filesystem::exists(target, ec))
            {
                error = "destination terrain companion already exists";
                return false;
            }
            if (ec) { error = ec.message(); return false; }
            std::filesystem::rename(source, target, ec);
            if (ec) { error = ec.message(); return false; }
            return true;
        }

        static void RenderTile(SDL_Renderer* renderer, char terrain,
                               const SDL_FRect& destination, int row, int col)
        {
            if (!renderer || !IsDecorative(terrain)) return;
            struct RGB { Uint8 r, g, b; };
            const RGB ground = terrain == 'g' ? RGB{62, 119, 67} :
                               terrain == 'd' ? RGB{130, 97, 66} :
                                                RGB{103, 113, 120};
            const RGB light = terrain == 'g' ? RGB{86, 151, 72} :
                              terrain == 'd' ? RGB{166, 125, 77} :
                                               RGB{142, 151, 155};
            const RGB dark = terrain == 'g' ? RGB{44, 94, 52} :
                             terrain == 'd' ? RGB{95, 73, 54} :
                                              RGB{75, 86, 94};
            const auto fill = [&](const SDL_FRect& box, RGB color)
            {
                SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
                SDL_RenderFillRect(renderer, &box);
            };
            fill(destination, ground);
            // Repeated 16px-style details with deterministic per-cell variation.
            // All shapes use fractions of destination so palette and game agree.
            std::uint32_t seed = static_cast<std::uint32_t>(
                (row + 17) * 92821u ^ (col + 19) * 68917u ^
                static_cast<unsigned int>(terrain) * 131u);
            for (int i = 0; i < 6; ++i)
            {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                const int px = static_cast<int>(seed % 13u) + 1;
                const int py = static_cast<int>((seed >> 8) % 13u) + 1;
                const bool brighter = (seed & 1u) != 0;
                const float u = destination.w / 16.0f;
                const float v = destination.h / 16.0f;
                if (terrain == 'g')
                {
                    // Two-tone tufts, not random rectangular blobs.
                    fill(SDL_FRect{destination.x + px*u,
                                   destination.y + py*v, u, 3*v},
                         brighter ? light : dark);
                    fill(SDL_FRect{destination.x + (px-1)*u,
                                   destination.y + (py+1)*v, 3*u, v},
                         brighter ? light : dark);
                }
                else if (terrain == 'd')
                {
                    // Fine dirt flecks and occasional compacted patches.
                    fill(SDL_FRect{destination.x + px*u,
                                   destination.y + py*v, (brighter ? 2.f : 3.f)*u,
                                   (brighter ? 1.f : 2.f)*v},
                         brighter ? light : dark);
                }
                else
                {
                    // Angular rock seams and light mineral facets.
                    fill(SDL_FRect{destination.x + px*u,
                                   destination.y + py*v,
                                   3*u, v}, brighter ? light : dark);
                    fill(SDL_FRect{destination.x + (px+1)*u,
                                   destination.y + (py+1)*v,
                                   u, 2*v}, brighter ? light : dark);
                }
            }
        }

        static void Render(SDL_Renderer* renderer, const Grid& grid,
                           float originX, float originY, float tileSize)
        {
            if (!renderer) return;
            for (int y = 0; y < Rows; ++y)
                for (int x = 0; x < Columns; ++x)
                    if (IsDecorative(grid[y][x]))
                        RenderTile(renderer, grid[y][x],
                            SDL_FRect{originX + x*tileSize,
                                      originY + y*tileSize,
                                      tileSize, tileSize}, y, x);
        }
    };
}
