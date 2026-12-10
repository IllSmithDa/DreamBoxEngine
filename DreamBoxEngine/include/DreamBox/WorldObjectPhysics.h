#pragma once

#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/Tilemap.h"

#include <SDL3/SDL_rect.h>
#include <string_view>

namespace DreamBox
{
    // Shared occupancy queries for player movement AND click-to-move.
    // Decorative bushes and campfires are intentionally passable.
    class WorldObjectPhysics final
    {
    public:
        static bool IsSolid(std::string_view type)
        {
            return type == "tree" || type == "boulder" ||
                   type == "barrel" || type == "crate" ||
                   type == "villager" || type == "shopkeeper" ||
                   type == "standing_torch";
        }

        static SDL_FRect Bounds(const WorldObject& object)
        {
            const float size = static_cast<float>(Tilemap::TileSize);
            const float inset = size * 0.10f;
            return {object.x * size + inset, object.y * size + inset,
                    size - 2.0f * inset, size - 2.0f * inset};
        }

        static bool CollidesWithSolid(const SDL_FRect& bounds)
        {
            for (const WorldObject& object : WorldObjectGameplayBridge::Objects())
            {
                if (!IsSolid(object.type)) continue;
                const SDL_FRect hitbox = Bounds(object);
                if (bounds.x < hitbox.x + hitbox.w &&
                    bounds.x + bounds.w > hitbox.x &&
                    bounds.y < hitbox.y + hitbox.h &&
                    bounds.y + bounds.h > hitbox.y)
                    return true;
            }
            return false;
        }
    };
}
