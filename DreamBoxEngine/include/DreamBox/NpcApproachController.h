#pragma once

#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/NpcDialogueController.h"
#include "DreamBox/Tilemap.h"

#include <SDL3/SDL_rect.h>

#include <cstdint>
#include <optional>

namespace DreamBox
{
    // Holds only the target NPC ID, not a pointer that could be invalidated
    // when the gameplay object snapshot changes between levels or sessions.
    // GameScene owns when to start/cancel the navigation path.
    class NpcApproachController final
    {
    public:
        static void Cancel() { TargetId().reset(); }
        static bool HasTarget() { return TargetId().has_value(); }
        static void Select(std::uint64_t id) { TargetId() = id; }

        static const WorldObject* Selected()
        {
            if (!TargetId()) return nullptr;
            for (const WorldObject& object : WorldObjectGameplayBridge::Objects())
                if (object.id == *TargetId() &&
                    NpcDialogueController::IsNpc(object.type))
                    return &object;
            return nullptr;
        }

        // Test NPCs in reverse draw order, so the hit target matches the
        // topmost visible character if future object layering permits overlap.
        static const WorldObject* Clicked(const SDL_FPoint& click)
        {
            const auto& objects = WorldObjectGameplayBridge::Objects();
            const float tileSize = static_cast<float>(Tilemap::TileSize);
            for (auto it = objects.rbegin(); it != objects.rend(); ++it)
            {
                if (!NpcDialogueController::IsNpc(it->type)) continue;
                const SDL_FRect bounds{
                    static_cast<float>(it->x) * tileSize,
                    static_cast<float>(it->y) * tileSize,
                    tileSize, tileSize
                };
                if (SDL_PointInRectFloat(&click, &bounds)) return &*it;
            }
            return nullptr;
        }

    private:
        static std::optional<std::uint64_t>& TargetId()
        {
            static std::optional<std::uint64_t> id;
            return id;
        }
    };
}
