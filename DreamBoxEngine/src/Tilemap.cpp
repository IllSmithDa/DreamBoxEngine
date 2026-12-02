#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <string>
#include "DreamBox/Tilemap.h"
#include "DreamBox/Collision.h"
#include <fstream>
#include <sstream>
#include <utility>

namespace DreamBox
{
    Tilemap::Tilemap()
    {
      
        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                const bool outerWall =
                    row == 0 ||
                    row == Rows - 1 ||
                    col == 0 ||
                    col == Columns - 1;

                const bool centerWall =
                    col >= 15 &&
                    col <= 16 &&
                    row >= 6 &&
                    row <= 12;

                m_tiles[row * Columns + col] =
                    (outerWall || centerWall)
                        ? Tile::Wall
                        : Tile::Floor;
            }
        }
    }

    SDL_FRect Tilemap::GetTileBounds(
        int column,
        int row
    ) const
    {
        return SDL_FRect{
            column * TileSize,
            row * TileSize,
            TileSize,
            TileSize
        };
    }


    void Tilemap::Render(SDL_Renderer* renderer) const
    {
        if (!renderer)
        {
            return;
        }
      
        constexpr float sourceTileSize = 16.0f;
      
        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                const Tile tile =
                    m_tiles[row * Columns + col];
            
                const SDL_FRect destination =
                    GetTileBounds(col, row);
            
                // Draw textured tiles when available.
                if (m_tileset && m_tileset->IsLoaded())
                {
                    const SDL_FRect source{
                        tile == Tile::Floor
                            ? 0.0f
                            : sourceTileSize,
                        0.0f,
                        sourceTileSize,
                        sourceTileSize
                    };
                  
                    m_tileset->Render(
                        renderer,
                        source,
                        destination
                    );
                  
                    continue;
                }
              
                // Fallback: colored rectangles.
                if (tile == Tile::Wall)
                {
                    SDL_SetRenderDrawColor(
                        renderer, 90, 110, 135, 255
                    );
                }
                else if ((row + col) % 2 == 0)
                {
                    SDL_SetRenderDrawColor(
                        renderer, 36, 44, 56, 255
                    );
                }
                else
                {
                    SDL_SetRenderDrawColor(
                        renderer, 42, 50, 62, 255
                    );
                }
              
                SDL_RenderFillRect(
                    renderer,
                    &destination
                );
            }
        }


        // Draw all level exits, not only the first one.
        for (const SDL_FRect& exitBounds : m_exitBoundsList)
        {
            SDL_SetRenderDrawColor(
                renderer,
                40, 230, 140, 255
            );

            SDL_RenderRect(renderer, &exitBounds);

            SDL_FRect inner = exitBounds;
            inner.x += 6.0f;
            inner.y += 6.0f;
            inner.w -= 12.0f;
            inner.h -= 12.0f;

            SDL_RenderRect(renderer, &inner);
        }

    }


    bool Tilemap::CollidesWithWall(
        const SDL_FRect& hitbox
    ) const
    {
        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                if (m_tiles[row * Columns + col]
                    != Tile::Wall)
                {
                    continue;
                }

                const SDL_FRect bounds =
                    GetTileBounds(col, row);

                if (Collision::Intersects(
                    hitbox,
                    bounds
                ))
                {
                    return true;
                }
            }
        }

        return false;
    }


    void Tilemap::LoadTileset(SDL_Renderer* renderer)
    {
        if (!renderer)
        {
            SDL_Log("Cannot load tileset: renderer is null");
            return;
        }
      
        const char* basePath = SDL_GetBasePath();
      
        if (!basePath)
        {
            SDL_Log("Cannot determine application path");
            return;
        }
      
        const std::string texturePath =
            std::string(basePath) +
            "assets/tiles/dreambox_terrain_tiles.png";
      
        m_tileset = std::make_unique<Texture>(
            renderer,
            texturePath
        );
      
        if (!m_tileset->IsLoaded())
        {
            SDL_Log("Failed to load tilemap texture");
            m_tileset.reset();
        }
        else
        {
            SDL_Log("Tilemap texture loaded successfully");
        }
    }


    bool Tilemap::LoadFromFile(
        const std::string& filePath
    )
    {
        std::ifstream file(filePath);
    
        if (!file.is_open())
        {
            SDL_Log(
                "Failed to open map file: %s",
                filePath.c_str()
            );
        
            return false;
        }
        return LoadFromStream(file, filePath);
    }

    bool Tilemap::LoadFromGrid(const Grid& grid)
    {
        std::stringstream text;
        for (const auto& row : grid)
        {
            text.write(row.data(), static_cast<std::streamsize>(row.size()));
            text.put('\n');
        }
        return LoadFromStream(text, "<editor playtest>");
    }

    bool Tilemap::LoadFromStream(
        std::istream& file,
        const std::string& filePath
    )
    {
        // spawn in player
        std::optional<SDL_FPoint> newSpawn;
        // Temporary storage prevents a bad map
        // from partially replacing the current map.
        std::array<Tile, Columns * Rows> newTiles{};
        // Multiple exits may be defined within a level.
        std::vector<SDL_FRect> newExitBounds;
    
        //check for chests
        std::vector<SDL_FRect> newChestBounds;
        
        // door check
        std::vector<SDL_FRect> newDoorBounds;

        // Collect gold pickup locations while validating the map.
        std::vector<SDL_FRect> newGoldPickupBounds;

        std::string line;
    
        for (int row = 0; row < Rows; ++row)
        {
            if (!std::getline(file, line))
            {
                SDL_Log(
                    "Map has too few rows: %s",
                    filePath.c_str()
                );
            
                return false;
            }
        
            // Handle Windows-style CRLF line endings.
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
        
            if (line.size() !=
                static_cast<std::size_t>(Columns))
            {
                SDL_Log(
                    "Invalid map width at row %d. "
                    "Expected %d, found %zu.",
                    row + 1,
                    Columns,
                    line.size()
                );
            
                return false;
            }
        
            for (int col = 0; col < Columns; ++col)
            {
                Tile tile;

                switch (line[col])
                {
                    case '.':
                        tile = Tile::Floor;
                        break;
                
                    case '#':
                        tile = Tile::Wall;
                        break;
                    case 'C':
                        {
                            // Chest locations behave like floor tiles.
                            tile = Tile::Floor;
                        
                            // Record the chest's position.
                            newChestBounds.push_back(
                                SDL_FRect{
                                    static_cast<float>(col) * TileSize,
                                    static_cast<float>(row) * TileSize,
                                    TileSize,
                                    TileSize
                                }
                            );
                        
                            break;
                        }
                    case 'D':
                        {
                            tile = Tile::Floor;
                        
                            newDoorBounds.push_back(
                                SDL_FRect{
                                    static_cast<float>(col) * TileSize,
                                    static_cast<float>(row) * TileSize,
                                    TileSize,
                                    TileSize
                                }
                            );
                        
                            break;
                        }
                    case 'G':
                        {
                            // Gold pickups sit on walkable floor tiles.
                            tile = Tile::Floor;

                            newGoldPickupBounds.push_back(
                                SDL_FRect{
                                    static_cast<float>(col) * TileSize,
                                    static_cast<float>(row) * TileSize,
                                    TileSize,
                                    TileSize
                                }
                            );

                            break;
                        }
                    case 'E':
                        // Every E is a separate walkable exit tile.
                        tile = Tile::Floor;
                        newExitBounds.push_back(SDL_FRect{
                            static_cast<float>(col) * TileSize,
                            static_cast<float>(row) * TileSize,
                            TileSize,
                            TileSize
                        });
                        break;

                    case 'P':
                        // Prevent multiple spawn markers.
                        if (newSpawn.has_value())
                        {
                            SDL_Log(
                                "Map contains multiple player spawns."
                            );
                            return false;
                        }
                    
                        // The spawn tile behaves like floor.
                        tile = Tile::Floor;
                    
                        // Center of the marked tile.
                        newSpawn = SDL_FPoint{
                            (static_cast<float>(col) + 0.5f) * TileSize,
                            (static_cast<float>(row) + 0.5f) * TileSize
                        };
                        break;
                    
                    default:
                        SDL_Log(
                            "Invalid tile '%c' at row %d, column %d",
                            line[col],
                            row + 1,
                            col + 1
                        );
                        return false;
                }

            
                newTiles[row * Columns + col] = tile;
            }
        }
    
        // Reject files with more rows than expected.
        if (std::getline(file, line))
        {
            SDL_Log(
                "Map has too many rows: %s",
                filePath.c_str()
            );
        
            return false;
        }
    
        // Only replace the current map after validation.
        m_tiles = newTiles;
        m_playerSpawn = newSpawn;
        m_exitBoundsList = std::move(newExitBounds);
        m_chestBounds = std::move(newChestBounds);
        m_doorBounds = std::move(newDoorBounds);
        m_goldPickupBounds = std::move(newGoldPickupBounds);
        SDL_Log(
            "Map loaded successfully: %s",
            filePath.c_str()
        );
        SDL_Log(
            "Map objects: %zu exits, %zu chests, %zu doors, %zu gold pickups",
            m_exitBoundsList.size(),
            m_chestBounds.size(),
            m_doorBounds.size(),
            m_goldPickupBounds.size()
        );
    
        return true;
    }

}
