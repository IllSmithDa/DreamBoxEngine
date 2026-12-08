#pragma once

#include "DreamBox/WorldObjectLayer.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Centralized, easily extended physical behavior for editor world props.
    // Uses world-space coordinates, not the editor's screen-space preview.
    // Visual-only props are intentionally omitted from IsSolid().
    class WorldObjectCollision final
    {
    public:
        static constexpr bool IsSolid(std::string_view type)
        {
            return type == "tree" || type == "boulder" ||
                   type == "barrel" || type == "crate";
        }

        // The props occupy one map cell, with a small margin so their
        // collision bounds fit just inside the artwork. Rotation does not
        // alter this symmetrical hitbox (all four props use one-cell art).
        static SDL_FRect Bounds(const WorldObject& object, float tileSize)
        {
            constexpr float inset = 0.075f;
            const float margin = tileSize * inset;
            const float extent = tileSize - 2.0f * margin;
            return SDL_FRect{
                static_cast<float>(object.x) * tileSize + margin,
                static_cast<float>(object.y) * tileSize + margin,
                extent,
                extent
            };
        }

        static bool Overlaps(const SDL_FRect& lhs, const SDL_FRect& rhs)
        {
            // Strict overlap: merely touching edges is not a collision.
            return lhs.w > 0.0f && lhs.h > 0.0f &&
                   rhs.w > 0.0f && rhs.h > 0.0f &&
                   lhs.x < rhs.x + rhs.w &&
                   lhs.x + lhs.w > rhs.x &&
                   lhs.y < rhs.y + rhs.h &&
                   lhs.y + lhs.h > rhs.y;
        }

        static bool CollidesWithSolid(const WorldObjectLayer::Snapshot& objects,
                                      const SDL_FRect& candidate,
                                      float tileSize)
        {
            if (tileSize <= 0.0f)
                return false;

            for (const WorldObject& object : objects)
            {
                if (IsSolid(object.type) &&
                    Overlaps(candidate, Bounds(object, tileSize)))
                    return true;
            }
            return false;
        }

        static std::size_t SolidCount(const WorldObjectLayer::Snapshot& objects)
        {
            std::size_t count = 0;
            for (const WorldObject& object : objects)
                if (IsSolid(object.type)) ++count;
            return count;
        }

        // Optional debug overlay: same bounds used for collision AND routing.
        // Only drawn while GameScene's collision-display setting is enabled.
        static void DrawDebug(SDL_Renderer* renderer,
                              const WorldObjectLayer::Snapshot& objects,
                              float tileSize)
        {
            if (!renderer || tileSize <= 0.0f)
                return;

            SDL_SetRenderDrawColor(renderer, 255, 105, 70, 255);
            for (const WorldObject& object : objects)
            {
                if (!IsSolid(object.type))
                    continue;
                const SDL_FRect hitbox = Bounds(object, tileSize);
                SDL_RenderRect(renderer, &hitbox);
            }
        }
    };
}
