#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Text.h"
#include "DreamBox/Tilemap.h"
#include "DreamBox/WorldObjectGameplayBridge.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>

namespace DreamBox
{
    // Phase 13: a small, header-only friendly NPC dialogue system. It does
    // not mutate world objects, write new map formats or require CMake edits.
    // The controller is scoped to the current GameScene by BeginSession().
    class NpcDialogueController final
    {
    public:
        static bool IsNpc(std::string_view type)
        {
            return type == "villager" || type == "shopkeeper";
        }

        static void BeginSession(SDL_Renderer* renderer,
                                 const std::string& fontPath)
        {
            State& state = Get();
            state.open = false;
            state.renderer = renderer;
            state.fontPath = fontPath;
            state.name.reset();
            state.lineOne.reset();
            state.lineTwo.reset();
            state.hint.reset();
            state.talkHint.reset();
            state.closeHovered = false;
            if (renderer && !fontPath.empty())
            {
                state.hint = std::make_unique<Text>(renderer, fontPath, 16.0f,
                    "E / ENTER / ESC or click X to close");
                state.talkHint = std::make_unique<Text>(renderer, fontPath,
                    13.0f, "E - TALK");
            }
        }

        static bool IsOpen() { return Get().open; }

        static constexpr float TalkingDistance = 58.0f;

        // Edge-to-edge range, matching the original E-interaction behavior.
        // No conversation can open from across a wall or from far away.
        static bool IsWithinTalkingDistance(const WorldObject& npc,
                                            const SDL_FRect& player)
        {
            if (!IsNpc(npc.type)) return false;
            const float size = static_cast<float>(Tilemap::TileSize);
            const SDL_FRect rect{npc.x * size, npc.y * size, size, size};
            const float dx = std::max({rect.x - (player.x + player.w),
                                       player.x - (rect.x + rect.w), 0.0f});
            const float dy = std::max({rect.y - (player.y + player.h),
                                       player.y - (rect.y + rect.h), 0.0f});
            return dx * dx + dy * dy <= TalkingDistance * TalkingDistance;
        }

        // Exact-object dialogue entry point for an auto-approach target. E
        // still uses NearestNpc() below for convenient keyboard interaction.
        static bool TryOpenForNpc(const WorldObject& npc,
                                  const SDL_FRect& player)
        {
            State& state = Get();
            if (state.open || !IsWithinTalkingDistance(npc, player))
                return false;
            state.open = true;
            state.closeHovered = false;
            if (npc.type == "shopkeeper")
            {
                SetLine(state, "SHOPKEEPER", "Welcome to my shop, traveler!",
                    "Trading will be available in a future update.");
            }
            else
            {
                SetLine(state, "VILLAGER", "Hello there! Welcome to our village.",
                    "It's good to see another adventurer around.");
            }
            return true;
        }

        // Called after pause and inventory handlers but BEFORE the normal
        // Escape / E interactions. true means input was consumed and gameplay
        // should not move the player or trigger chest/door interactions.
        static bool HandleInput(const Input& input, const SDL_FRect& player)
        {
            State& state = Get();
            if (state.open)
            {
                // Modal input is always consumed, even for clicks outside the
                // close button. A click must never become a move-to command
                // or accidentally start another conversation in this frame.
                const SDL_FPoint cursor{input.GetMouseX(), input.GetMouseY()};
                state.closeHovered = SDL_PointInRectFloat(
                    &cursor, &CloseButtonBounds);

                bool clickedClose = false;
                if (input.WasPointPressed())
                {
                    const SDL_FPoint click = input.GetPointPosition();
                    clickedClose = SDL_PointInRectFloat(
                        &click, &CloseButtonBounds);
                }

                if (clickedClose ||
                    input.IsKeyPressed(SDL_SCANCODE_ESCAPE) ||
                    input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
                    input.IsKeyPressed(SDL_SCANCODE_E))
                {
                    state.open = false;
                    state.closeHovered = false;
                }
                return true;
            }
            if (!input.IsKeyPressed(SDL_SCANCODE_E)) return false;

            const WorldObject* nearest = NearestNpc(player);
            if (!nearest) return false;

            return TryOpenForNpc(*nearest, player);
        }

        static void Render(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            State& state = Get();
            if (!renderer) return;
            if (!state.open)
            {
                const WorldObject* npc = NearestNpc(player);
                if (npc && state.talkHint)
                {
                    const float size = static_cast<float>(Tilemap::TileSize);
                    const float centerX = (static_cast<float>(npc->x) + 0.5f) * size;
                    const float top = std::max(6.0f,
                        static_cast<float>(npc->y) * size - 24.0f);
                    const SDL_FRect background{centerX - 43.0f, top - 3.0f,
                        86.0f, 20.0f};
                    SDL_BlendMode previous = SDL_BLENDMODE_NONE;
                    SDL_GetRenderDrawBlendMode(renderer, &previous);
                    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                    SDL_SetRenderDrawColor(renderer, 15, 23, 31, 217);
                    SDL_RenderFillRect(renderer, &background);
                    SDL_SetRenderDrawColor(renderer, 124, 158, 191, 255);
                    SDL_RenderRect(renderer, &background);
                    state.talkHint->RenderCentered(renderer, centerX, top);
                    SDL_SetRenderDrawBlendMode(renderer, previous);
                }
                return;
            }

            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &previous);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 100);
            const SDL_FRect backdrop{0.0f, 0.0f, 1280.0f, 720.0f};
            SDL_RenderFillRect(renderer, &backdrop);

            const SDL_FRect shadow{94.0f, 479.0f, 1092.0f, 198.0f};
            SDL_SetRenderDrawColor(renderer, 9, 14, 22, 240);
            SDL_RenderFillRect(renderer, &shadow);
            const SDL_FRect panel{100.0f, 472.0f, 1080.0f, 194.0f};
            SDL_SetRenderDrawColor(renderer, 31, 43, 59, 255);
            SDL_RenderFillRect(renderer, &panel);
            SDL_SetRenderDrawColor(renderer, 124, 158, 191, 255);
            SDL_RenderRect(renderer, &panel);

            // Mouse-accessible close button in the dialogue header.
            // Deliberately drawn with SDL primitives: no new sprite,
            // texture, font glyph or CMake dependency is needed.
            SDL_SetRenderDrawColor(renderer,
                state.closeHovered ? 79 : 51,
                state.closeHovered ? 105 : 72,
                state.closeHovered ? 135 : 95, 255);
            SDL_RenderFillRect(renderer, &CloseButtonBounds);
            SDL_SetRenderDrawColor(renderer,
                state.closeHovered ? 204 : 122,
                state.closeHovered ? 222 : 155,
                state.closeHovered ? 242 : 189, 255);
            SDL_RenderRect(renderer, &CloseButtonBounds);
            SDL_SetRenderDrawColor(renderer, 234, 241, 248, 255);
            const float cx = CloseButtonBounds.x + CloseButtonBounds.w * 0.5f;
            const float cy = CloseButtonBounds.y + CloseButtonBounds.h * 0.5f;
            SDL_RenderLine(renderer, cx - 5.5f, cy - 5.5f,
                            cx + 5.5f, cy + 5.5f);
            SDL_RenderLine(renderer, cx + 5.5f, cy - 5.5f,
                            cx - 5.5f, cy + 5.5f);

            SDL_SetRenderDrawColor(renderer, 84, 119, 155, 255);
            SDL_RenderLine(renderer, 126.0f, 524.0f, 1152.0f, 524.0f);
            if (state.name) state.name->RenderCentered(renderer, 640.0f, 489.0f);
            if (state.lineOne) state.lineOne->RenderCentered(renderer, 640.0f, 542.0f);
            if (state.lineTwo) state.lineTwo->RenderCentered(renderer, 640.0f, 574.0f);
            if (state.hint) state.hint->RenderCentered(renderer, 640.0f, 634.0f);
            SDL_SetRenderDrawBlendMode(renderer, previous);
        }

    private:
        // Inside the 1280x720 dialogue layout, above the header divider.
        inline static constexpr SDL_FRect CloseButtonBounds{
            1124.0f, 483.0f, 38.0f, 30.0f
        };

        struct State
        {
            bool open = false;
            bool closeHovered = false;
            SDL_Renderer* renderer = nullptr;
            std::string fontPath;
            std::unique_ptr<Text> name;
            std::unique_ptr<Text> lineOne;
            std::unique_ptr<Text> lineTwo;
            std::unique_ptr<Text> hint;
            std::unique_ptr<Text> talkHint;
        };

        static State& Get()
        {
            static State state;
            return state;
        }

        static const WorldObject* NearestNpc(const SDL_FRect& player)
        {
            const WorldObject* nearest = nullptr;
            float bestDistanceSquared = TalkingDistance * TalkingDistance;
            const float size = static_cast<float>(Tilemap::TileSize);
            for (const WorldObject& object : WorldObjectGameplayBridge::Objects())
            {
                if (!IsNpc(object.type)) continue;
                const SDL_FRect npc{object.x * size, object.y * size, size, size};
                const float dx = std::max({npc.x - (player.x + player.w),
                                           player.x - (npc.x + npc.w), 0.0f});
                const float dy = std::max({npc.y - (player.y + player.h),
                                           player.y - (npc.y + npc.h), 0.0f});
                const float distanceSquared = dx * dx + dy * dy;
                if (distanceSquared <= bestDistanceSquared)
                {
                    bestDistanceSquared = distanceSquared;
                    nearest = &object;
                }
            }
            return nearest;
        }

        static void SetLine(State& state, const std::string& name,
                            const std::string& first, const std::string& second)
        {
            if (!state.renderer || state.fontPath.empty()) return;
            state.name = std::make_unique<Text>(
                state.renderer, state.fontPath, 23.0f, name);
            state.lineOne = std::make_unique<Text>(
                state.renderer, state.fontPath, 18.0f, first);
            state.lineTwo = std::make_unique<Text>(
                state.renderer, state.fontPath, 18.0f, second);
        }
    };
}
