    #pragma once

#include "DreamBox/EditorMapIO.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace DreamBox
{
    // A self-contained selection/clipboard model for the 32x18 text map.
    // No SDL or filesystem dependency: both copy and paste work on drafts.
    struct EditorSelection
    {
        using Grid = EditorMapIO::Grid;

        struct Region
        {
            int x = 0;
            int y = 0;
            int width = 0;
            int height = 0;
        };

        struct Clipboard
        {
            std::vector<std::string> rows;
            int width = 0;
            int height = 0;

            bool Empty() const
            {
                return width <= 0 || height <= 0 ||
                       static_cast<int>(rows.size()) != height;
            }
        };

        static Region FromCorners(int x1, int y1, int x2, int y2)
        {
            const int left = std::clamp(std::min(x1, x2), 0, GridWidth - 1);
            const int right = std::clamp(std::max(x1, x2), 0, GridWidth - 1);
            const int top = std::clamp(std::min(y1, y2), 0, GridHeight - 1);
            const int bottom = std::clamp(std::max(y1, y2), 0, GridHeight - 1);
            return {left, top, right - left + 1, bottom - top + 1};
        }

        static Clipboard Copy(const Grid& grid, const Region& region)
        {
            Clipboard result;
            const int left = std::clamp(region.x, 0, GridWidth);
            const int top = std::clamp(region.y, 0, GridHeight);
            const int right = std::clamp(region.x + region.width, 0, GridWidth);
            const int bottom = std::clamp(region.y + region.height, 0, GridHeight);
            if (right <= left || bottom <= top) return result;

            result.width = right - left;
            result.height = bottom - top;
            result.rows.reserve(result.height);
            for (int y = top; y < bottom; ++y)
            {
                result.rows.emplace_back(grid[y].data() + left,
                                         static_cast<std::size_t>(result.width));
            }
            return result;
        }

        // The editor permits erasing a spawn temporarily; Save and Play Test
        // already require exactly one spawn. Cut and Delete use this helper.
        // Move one entire selection without clipping. Copy first so source
        // and destination may overlap. No changes occur for an invalid drop.
        // Uses Paste's existing single-spawn preservation rule.
        static bool Move(Grid& grid, const Region& source, int destX, int destY)
        {
            if (source.width <= 0 || source.height <= 0 ||
                source.x < 0 || source.y < 0 ||
                source.x + source.width > GridWidth ||
                source.y + source.height > GridHeight ||
                destX < 0 || destY < 0 ||
                destX + source.width > GridWidth ||
                destY + source.height > GridHeight ||
                (destX == source.x && destY == source.y))
            {
                return false;
            }

            const Grid before = grid;
            const Clipboard pickedUp = Copy(before, source);
            if (pickedUp.Empty()) return false;

            Grid next = before;
            Clear(next, source);
            Paste(next, pickedUp, destX, destY);
            if (next == before) return false;

            grid = std::move(next);
            return true;
        }

        static bool Clear(Grid& grid, const Region& region)
        {
            bool changed = false;
            const int left = std::clamp(region.x, 0, GridWidth);
            const int top = std::clamp(region.y, 0, GridHeight);
            const int right = std::clamp(region.x + region.width, 0, GridWidth);
            const int bottom = std::clamp(region.y + region.height, 0, GridHeight);
            for (int y = top; y < bottom; ++y)
            {
                for (int x = left; x < right; ++x)
                {
                    if (grid[y][x] != '.')
                    {
                        grid[y][x] = '.';
                        changed = true;
                    }
                }
            }
            return changed;
        }

        // Paste is clipped to the map edges. If the visible pasted area
        // contains a P, move the old spawn to its new location. Otherwise,
        // preserve any existing spawn under the destination rectangle.
        // This keeps a valid map from acquiring duplicate or lost spawns.
        static bool Paste(Grid& grid, const Clipboard& clipboard,
                          int destX, int destY)
        {
            if (clipboard.Empty()) return false;
            const Grid original = grid;
            bool pastedSpawn = false;
            for (int row = 0; row < clipboard.height; ++row)
            {
                const int targetY = destY + row;
                if (targetY < 0 || targetY >= GridHeight) continue;
                for (int col = 0; col < clipboard.width; ++col)
                {
                    const int targetX = destX + col;
                    if (targetX < 0 || targetX >= GridWidth ||
                        col >= static_cast<int>(clipboard.rows[row].size())) continue;
                    if (clipboard.rows[row][col] == 'P') pastedSpawn = true;
                }
            }

            if (pastedSpawn)
            {
                for (auto& row : grid)
                    for (char& cell : row)
                        if (cell == 'P') cell = '.';
            }

            for (int row = 0; row < clipboard.height; ++row)
            {
                const int targetY = destY + row;
                if (targetY < 0 || targetY >= GridHeight) continue;
                for (int col = 0; col < clipboard.width; ++col)
                {
                    const int targetX = destX + col;
                    if (targetX < 0 || targetX >= GridWidth ||
                        col >= static_cast<int>(clipboard.rows[row].size())) continue;
                    const char marker = clipboard.rows[row][col];
                    if (marker != '.' && marker != '#' && marker != 'P' &&
                        marker != 'C' && marker != 'D' && marker != 'G' && marker != 'E')
                        continue;
                    if (!pastedSpawn && grid[targetY][targetX] == 'P')
                        continue;
                    grid[targetY][targetX] = marker;
                }
            }
            return grid != original;
        }

    private:
        static constexpr int GridWidth = EditorMapIO::Columns;
        static constexpr int GridHeight = EditorMapIO::Rows;
    };
}
