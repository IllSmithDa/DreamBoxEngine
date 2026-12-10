#pragma once

#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/Tilemap.h"
#include "DreamBox/TerrainMap.h"

#include <SDL3/SDL_log.h>
#include <algorithm>
#include <cstdint>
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
            state.pendingTerrain.reset();
        }

        // Phase 14: queue the terrain snapshot with the objects before
        // GameScene is constructed; the legacy tilemap receives sanitized tiles.
        static void QueueEditorPlaytest(WorldObjectLayer::Snapshot objects,
                                        TerrainMap::Grid terrain)
        {
            QueueEditorPlaytest(std::move(objects));
            Get().pendingTerrain = std::move(terrain);
        }

        // Crucial: only a GameScene launched with an in-memory playtest map
        // should consume the editor's snapshot. Normal Play loads sidecars.
        static void BeginGameSession(bool isPlaytest)
        {
            auto& state = Get();
            state.active.Clear();
            state.activeTerrain = EditorMapIO::Blank();
            state.skipFirstMapLoad = false;

            if (isPlaytest)
            {
                if (state.pending.has_value())
                {
                    state.active.Restore(*state.pending);
                    if (state.pendingTerrain)
                        state.activeTerrain = *state.pendingTerrain;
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
            state.pendingTerrain.reset();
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
            if (!ok) return false;
            // A level without a companion must NOT inherit the prior level.
            state.activeTerrain = EditorMapIO::Blank();
            if (!TerrainMap::Read(mapPath, state.activeTerrain, error))
                return false;
            if (ok)
            {
                SDL_Log("WorldProps: loaded %zu saved object(s)",
                        state.active.Objects().size());
            }
            return ok;
        }

        static void RenderTerrain(SDL_Renderer* renderer)
        {
            TerrainMap::Render(renderer, Get().activeTerrain, 0.0f, 0.0f,
                               static_cast<float>(Tilemap::TileSize));
        }

        static void Render(SDL_Renderer* renderer)
        {
            Get().active.Render(renderer, 0.0f, 0.0f,
                                static_cast<float>(Tilemap::TileSize));
        }

        // Consuming a pickup must remove only the running game's instance.
        // Never modify the editor snapshot or the on-disk .objects file.
        static bool RemoveActiveObject(std::uint64_t objectId)
        {
            auto& layer = Get().active;
            auto objects = layer.Objects();
            const auto original = objects.size();
            std::erase_if(objects, [objectId](const WorldObject& object)
                { return object.id == objectId; });
            if (original == objects.size()) return false;
            layer.Restore(objects);
            return true;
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
            TerrainMap::Grid activeTerrain = EditorMapIO::Blank();
            std::optional<TerrainMap::Grid> pendingTerrain;
            bool skipFirstMapLoad = false;
        };

        static State& Get()
        {
            static State state;
            return state;
        }
    };
}
