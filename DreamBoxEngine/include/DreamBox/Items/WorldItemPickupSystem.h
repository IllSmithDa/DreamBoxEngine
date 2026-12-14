#pragma once

#include "DreamBox/Items/WorldItemPickupData.h"
#include "DreamBox/Tilemap.h"
#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/Items/ItemBag.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_log.h>
#include <cstdint>
#include <optional>
#include <vector>

namespace DreamBox
{
    // Session-only collection. World objects remain saved in the map editor;
    // consumed objects disappear solely from the active GameScene layer.
    class WorldItemPickupSystem final
    {
    public:
        static SDL_FRect Bounds(const WorldObject& object)
        {
            const float size = static_cast<float>(Tilemap::TileSize);
            return {object.x * size + size * 0.15f,
                    object.y * size + size * 0.15f,
                    size * 0.70f, size * 0.70f};
        }

        static std::optional<SDL_FPoint> ClickDestination(const SDL_FPoint& point)
        {
            for (auto it = WorldObjectGameplayBridge::Objects().rbegin();
                 it != WorldObjectGameplayBridge::Objects().rend(); ++it)
            {
                if (!WorldItemPickupData::Find(it->type)) continue;
                const SDL_FRect rect = Bounds(*it);
                if (SDL_PointInRectFloat(&point, &rect))
                    return SDL_FPoint{rect.x + rect.w * 0.5f,
                                      rect.y + rect.h * 0.5f};
            }
            return std::nullopt;
        }

        static int CollectNearby(const SDL_FRect& playerHitbox, ItemBag& bag)
        {
            std::vector<std::uint64_t> collectedIds;
            for (const WorldObject& object : WorldObjectGameplayBridge::Objects())
            {
                const auto* entry = WorldItemPickupData::Find(object.type);
                if (!entry) continue;
                const SDL_FRect pickup = Bounds(object);
                // Strict overlap, like ordinary gold pickups: no automatic
                // pickup through walls or across an impassable distance.
                const bool overlaps =
                    playerHitbox.x < pickup.x + pickup.w &&
                    playerHitbox.x + playerHitbox.w > pickup.x &&
                    playerHitbox.y < pickup.y + pickup.h &&
                    playerHitbox.y + playerHitbox.h > pickup.y;
                if (!overlaps) continue;
                // All-or-nothing; an inventory-full item remains in world.
                if (!bag.Add(entry->item, entry->quantity)) continue;
                collectedIds.push_back(object.id);
                SDL_Log("World pickup collected: %s x%d", object.type.c_str(),
                        entry->quantity);
            }
            for (std::uint64_t id : collectedIds)
                WorldObjectGameplayBridge::RemoveActiveObject(id);
            return static_cast<int>(collectedIds.size());
        }
    };
}
