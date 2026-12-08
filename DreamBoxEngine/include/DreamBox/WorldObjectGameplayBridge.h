#pragma once

#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/Tilemap.h"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace DreamBox
{
    // Phase 12B: non-owning bridge between the level editor's object snapshots
    // and the gameplay scene. Intentionally separate from EditorScene/Engine
    // to minimize changes to existing selection and movement logic.
    //
    // All calls are on the SDL main thread. The session is process-local.
    class WorldObjectGameplayBridge final
    {
    public:
        // Called by EditorScene just before returning StartPlaytest.
        // Un-saved editor objects remain available in the immediate playtest.
        static void QueueEditorPlaytest(WorldObjectLayer::Snapshot objects)
        {
            auto& state = Get();
            state.pending = std::move(objects);
        }

        // Call at the very beginning of GameScene's constructor body,
        // BEFORE its first LoadLevel() or LoadFromFile() call.
        static void BeginGameSession()
        {
            auto& state = Get();
            state.active.Clear();
            state.skipFirstMapLoad = state.pending.has_value();
            if (state.pending)
            {
                state.active.Restore(*state.pending);
                state.pending.reset();
            }
        }

        // After a successful map-file load, request the matching .objects file.
        // The initial built-in level opened behind an editor playtest is
        // deliberately skipped, because the editor's in-memory draft wins.
        // A later level transition loads its normal file-based sidecar.
        static bool LoadForMap(const std::filesystem::path& mapPath,
                               std::string& error)
        {
            auto& state = Get();
            error.clear();
            if (state.skipFirstMapLoad)
            {
                state.skipFirstMapLoad = false;
                return true;
            }
            return state.active.Read(mapPath, error);
        }

        // Draw after Tilemap::Render(renderer), before the player so that
        // props occupy the game world's grid coordinates, not editor UI coords.
        static void Render(SDL_Renderer* renderer)
        {
            Get().active.Render(renderer, 0.0f, 0.0f, Tilemap::TileSize);
        }

        static const WorldObjectLayer::Snapshot& Objects()
        {
            return Get().active.Objects();
        }

    private:
        struct State
        {
            WorldObjectLayer active;
            std::optional<WorldObjectLayer::Snapshot> pending;
            bool skipFirstMapLoad = false;
        };

        static State& Get()
        {
            static State state;
            return state;
        }
    };
}
