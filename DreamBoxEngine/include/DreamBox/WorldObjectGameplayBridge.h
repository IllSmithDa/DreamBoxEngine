#pragma once

#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/WorldObjectCollision.h"
#include "DreamBox/Tilemap.h"

#include <SDL3/SDL_log.h>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace DreamBox
{
    // A process-local, main-thread-only handoff from the editor to GameScene.
    // Both scenes include this header; function-local static state is shared
    // between translation units under C++20's inline function ODR rules.
    class WorldObjectGameplayBridge final
    {
    public:
        static void QueueEditorPlaytest(WorldObjectLayer::Snapshot objects)
        {
            auto& state = Get();
            SDL_Log("WorldProps: editor queued %zu object(s) for Play Test",
                    objects.size());
            state.pending = std::move(objects);
        }

        // Crucial: only a GameScene launched with an in-memory playtest map
        // should consume the editor's snapshot. Normal Play loads sidecars.
        static void BeginGameSession(bool isPlaytest)
        {
            auto& state = Get();
            state.active.Clear();
            state.skipFirstMapLoad = false;

            if (isPlaytest)
            {
                if (state.pending.has_value())
                {
                    state.active.Restore(*state.pending);
                    state.skipFirstMapLoad = true;
                    SDL_Log("WorldProps: Play Test received %zu object(s)",
                            state.active.Objects().size());
                }
                else
                {
                    SDL_Log("WorldProps: Play Test has NO queued snapshot; "
                            "check that EditorScene.cpp is up to date");
                }
            }
            else
            {
                SDL_Log("WorldProps: starting normal game; "
                        "level object sidecar will be loaded");
            }
            state.pending.reset();
        }

        // Backward compatible with earlier callers of the Phase 12B bridge.
        static void BeginGameSession()
        {
            BeginGameSession(true);
        }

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
            const bool ok = state.active.Read(mapPath, error);
            if (ok)
            {
                SDL_Log("WorldProps: loaded %zu saved object(s)",
                        state.active.Objects().size());
            }
            return ok;
        }

        static void Render(SDL_Renderer* renderer)
        {
            Get().active.Render(renderer, 0.0f, 0.0f,
                                static_cast<float>(Tilemap::TileSize));
        }

        // Runtime collision is always queried against the currently active
        // playtest snapshot or the loaded .objects sidecar.  No editor-space
        // coordinates or additional copies are involved.
        static bool CollidesWithSolid(const SDL_FRect& candidate)
        {
            return WorldObjectCollision::CollidesWithSolid(
                Get().active.Objects(), candidate,
                static_cast<float>(Tilemap::TileSize));
        }

        static std::size_t SolidCount()
        {
            return WorldObjectCollision::SolidCount(Get().active.Objects());
        }

        static void RenderCollisionBounds(SDL_Renderer* renderer)
        {
            WorldObjectCollision::DrawDebug(
                renderer, Get().active.Objects(),
                static_cast<float>(Tilemap::TileSize));
        }

        static std::size_t ObjectCount()
        {
            return Get().active.Objects().size();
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
