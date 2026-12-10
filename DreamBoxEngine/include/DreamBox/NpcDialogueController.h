#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Text.h"
#include "DreamBox/Tilemap.h"
#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/NpcConversationModel.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace DreamBox
{
    // Phase 13C: mouse/keyboard choice menus and a testable village task.
    // Still header-only: no extra SDL source or runtime asset is required.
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
            State& s = Get();
            s.model.Reset();
            s.goldCount = 0;
            s.renderer = renderer;
            s.fontPath = fontPath;
            s.title.reset();
            s.first.reset();
            s.second.reset();
            s.hint.reset();
            s.talkHint.reset();
            for (auto& label : s.choices) label.reset();
            s.selected = 0;
            s.hovered = -1;
            s.selectedByNpc.clear();
            s.shopRequested = false;
            s.closeHovered = false;
            if (renderer && !fontPath.empty())
            {
                s.hint = std::make_unique<Text>(renderer, fontPath, 14.0f,
                    "UP/DOWN: choose | ENTER: select | E/ESC: close | Mouse: click");
                s.talkHint = std::make_unique<Text>(renderer, fontPath,
                    13.0f, "E - TALK");
            }
        }

        static void SetGoldCount(int count)
        {
            State& s = Get();
            const int normalized = std::max(0, count);
            if (s.goldCount != normalized)
            {
                s.goldCount = normalized;
                s.model.SetGold(normalized);
                if (s.model.IsOpen()) RefreshView(s);
            }
        }

        static bool IsOpen() { return Get().model.IsOpen(); }
        // Browse Supplies transfers control to the separate shop overlay.
        static bool ConsumeShopRequest()
        {
            State& s = Get();
            const bool requested = s.shopRequested;
            s.shopRequested = false;
            return requested;
        }
        static constexpr float TalkingDistance = 58.0f;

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

        static bool TryOpenForNpc(const WorldObject& npc,
                                  const SDL_FRect& player)
        {
            State& s = Get();
            if (s.model.IsOpen() || !IsWithinTalkingDistance(npc, player))
                return false;
            if (!s.model.Open(npc.type, npc.id, s.goldCount)) return false;
            s.closeHovered = false;
            s.hovered = -1;
            s.selected = 0;
            RefreshView(s);
            return true;
        }

        // When dialogue is open EVERY input frame is consumed. In particular,
        // a click on a choice or X must never escape to floor navigation.
        static bool HandleInput(const Input& input, const SDL_FRect& player)
        {
            State& s = Get();
            if (s.model.IsOpen())
            {
                const SDL_FPoint cursor{input.GetMouseX(), input.GetMouseY()};
                s.closeHovered = SDL_PointInRectFloat(&cursor, &CloseButtonBounds);
                const int count = static_cast<int>(s.model.CurrentView().choices.size());

                if (input.WasMouseMoved())
                {
                    s.hovered = -1;
                    for (int i = 0; i < count; ++i)
                    {
                        const SDL_FRect bounds = OptionBounds(i, count);
                        if (SDL_PointInRectFloat(&cursor, &bounds))
                        {
                            s.hovered = i;
                            // Mouse and keyboard share a single selection.
                            // Moving away does not reset the last selection.
                            s.selected = i;
                            RememberSelection(s);
                            break;
                        }
                    }
                }

                if (input.IsKeyPressed(SDL_SCANCODE_UP) && count > 0)
                {
                    s.selected = (s.selected + count - 1) % count;
                    s.hovered = -1;
                    RememberSelection(s);
                }
                if (input.IsKeyPressed(SDL_SCANCODE_DOWN) && count > 0)
                {
                    s.selected = (s.selected + 1) % count;
                    s.hovered = -1;
                    RememberSelection(s);
                }

                if (input.WasPointPressed())
                {
                    const SDL_FPoint click = input.GetPointPosition();
                    if (SDL_PointInRectFloat(&click, &CloseButtonBounds))
                    {
                        s.model.Close();
                        return true;
                    }
                    for (int i = 0; i < count; ++i)
                    {
                        const SDL_FRect bounds = OptionBounds(i, count);
                        if (SDL_PointInRectFloat(&click, &bounds))
                        {
                            Activate(s, i);
                            return true;
                        }
                    }
                    // Clicking outside the choices is still modal input.
                    return true;
                }

                if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE) ||
                    input.IsKeyPressed(SDL_SCANCODE_E))
                {
                    s.model.Close();
                    return true;
                }
                if (input.IsKeyPressed(SDL_SCANCODE_RETURN))
                {
                    Activate(s, s.selected);
                    return true;
                }
                return true;
            }

            if (!input.IsKeyPressed(SDL_SCANCODE_E)) return false;
            const WorldObject* nearest = NearestNpc(player);
            return nearest && TryOpenForNpc(*nearest, player);
        }

        static void Render(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            State& s = Get();
            if (!renderer) return;
            if (!s.model.IsOpen())
            {
                const WorldObject* npc = NearestNpc(player);
                if (npc && s.talkHint)
                {
                    const float size = static_cast<float>(Tilemap::TileSize);
                    const float centerX = (static_cast<float>(npc->x) + 0.5f) * size;
                    const float top = std::max(6.0f,
                        static_cast<float>(npc->y) * size - 24.0f);
                    const SDL_FRect background{centerX - 43.0f, top - 3.0f,
                        86.0f, 20.0f};
                    SDL_BlendMode old = SDL_BLENDMODE_NONE;
                    SDL_GetRenderDrawBlendMode(renderer, &old);
                    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                    Fill(renderer, background, 15, 23, 31, 217);
                    Outline(renderer, background, 124, 158, 191);
                    s.talkHint->RenderCentered(renderer, centerX, top);
                    SDL_SetRenderDrawBlendMode(renderer, old);
                }
                return;
            }

            SDL_BlendMode old = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &old);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            Fill(renderer, {0.0f, 0.0f, 1280.0f, 720.0f}, 0, 0, 0, 120);
            Fill(renderer, {94.0f, 327.0f, 1092.0f, 379.0f}, 9, 14, 22, 240);
            Fill(renderer, PanelBounds, 31, 43, 59);
            Outline(renderer, PanelBounds, 124, 158, 191);

            Fill(renderer, CloseButtonBounds,
                 s.closeHovered ? 79 : 51,
                 s.closeHovered ? 105 : 72,
                 s.closeHovered ? 135 : 95);
            Outline(renderer, CloseButtonBounds,
                    s.closeHovered ? 204 : 122,
                    s.closeHovered ? 222 : 155,
                    s.closeHovered ? 242 : 189);
            SDL_SetRenderDrawColor(renderer, 234, 241, 248, 255);
            const float cx = CloseButtonBounds.x + CloseButtonBounds.w * 0.5f;
            const float cy = CloseButtonBounds.y + CloseButtonBounds.h * 0.5f;
            SDL_RenderLine(renderer, cx - 5.5f, cy - 5.5f,
                           cx + 5.5f, cy + 5.5f);
            SDL_RenderLine(renderer, cx + 5.5f, cy - 5.5f,
                           cx - 5.5f, cy + 5.5f);

            SDL_SetRenderDrawColor(renderer, 84, 119, 155, 255);
            SDL_RenderLine(renderer, 126.0f, 388.0f, 1152.0f, 388.0f);
            if (s.title) s.title->RenderCentered(renderer, 640.0f, 352.0f);
            if (s.first) s.first->RenderCentered(renderer, 640.0f, 408.0f);
            if (s.second) s.second->RenderCentered(renderer, 640.0f, 438.0f);

            const int count = static_cast<int>(s.model.CurrentView().choices.size());
            for (int i = 0; i < count; ++i)
            {
                const SDL_FRect bounds = OptionBounds(i, count);
                const bool active = i == s.selected;
                Fill(renderer, bounds,
                     active ? 58 : 41,
                     active ? 85 : 61,
                     active ? 111 : 82);
                Outline(renderer, bounds,
                        active ? 229 : 92,
                        active ? 184 : 119,
                        active ? 98 : 148);
                if (s.choices[static_cast<std::size_t>(i)])
                    s.choices[static_cast<std::size_t>(i)]->RenderCentered(
                        renderer, bounds.x + bounds.w / 2.0f, bounds.y + 11.0f);
            }
            if (s.hint) s.hint->RenderCentered(renderer, 640.0f, 665.0f);
            SDL_SetRenderDrawBlendMode(renderer, old);
        }

    private:
        inline static constexpr SDL_FRect PanelBounds{100.0f, 321.0f,
                                                      1080.0f, 379.0f};
        inline static constexpr SDL_FRect CloseButtonBounds{1124.0f, 332.0f,
                                                            38.0f, 30.0f};

        struct State
        {
            NpcConversationModel model;
            int goldCount = 0;
            int selected = 0;
            int hovered = -1;
            // Store the last focused option per NPC and conversation page.
            // A return to the greeting restores the choice used to enter it.
            static constexpr std::size_t PageCount =
                static_cast<std::size_t>(NpcConversationModel::Page::MerchantAdvice) + 1;
            std::unordered_map<std::uint64_t, std::array<int, PageCount>>
                selectedByNpc;
            bool closeHovered = false;
            bool shopRequested = false;
            SDL_Renderer* renderer = nullptr;
            std::string fontPath;
            std::unique_ptr<Text> title;
            std::unique_ptr<Text> first;
            std::unique_ptr<Text> second;
            std::unique_ptr<Text> hint;
            std::unique_ptr<Text> talkHint;
            std::array<std::unique_ptr<Text>, 3> choices{};
        };

        static SDL_FRect OptionBounds(int i, int count)
        {
            // Center shorter lists vertically in a fixed three-button area.
            const float firstY = 496.0f + static_cast<float>(3 - count) * 23.0f;
            return {340.0f, firstY + static_cast<float>(i) * 47.0f,
                    600.0f, 38.0f};
        }

        static void Fill(SDL_Renderer* r, const SDL_FRect& rect,
                         Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha = 255)
        {
            SDL_SetRenderDrawColor(r, red, green, blue, alpha);
            SDL_RenderFillRect(r, &rect);
        }

        static void Outline(SDL_Renderer* r, const SDL_FRect& rect,
                            Uint8 red, Uint8 green, Uint8 blue)
        {
            SDL_SetRenderDrawColor(r, red, green, blue, 255);
            SDL_RenderRect(r, &rect);
        }

        static State& Get()
        {
            static State state;
            return state;
        }

        static std::size_t PageIndex(const State& s)
        {
            return static_cast<std::size_t>(s.model.CurrentPage());
        }

        static void RememberSelection(State& s)
        {
            if (!s.model.IsOpen()) return;
            s.selectedByNpc[s.model.NpcId()][PageIndex(s)] = s.selected;
        }

        static void RefreshView(State& s)
        {
            // Do not reset to the first choice on every page transition.
            // Keep each page's last selection, independently for each NPC.
            const auto view = s.model.CurrentView();
            const auto& remembered = s.selectedByNpc[s.model.NpcId()];
            const int choiceCount = static_cast<int>(view.choices.size());
            s.selected = choiceCount > 0
                ? std::clamp(remembered[PageIndex(s)], 0, choiceCount - 1)
                : -1;
            s.hovered = -1;
            s.title.reset();
            s.first.reset();
            s.second.reset();
            for (auto& label : s.choices) label.reset();
            if (!s.renderer || s.fontPath.empty()) return;
            s.title = std::make_unique<Text>(s.renderer, s.fontPath,
                                           22.0f, view.title);
            s.first = std::make_unique<Text>(s.renderer, s.fontPath,
                                           17.0f, view.first);
            s.second = std::make_unique<Text>(s.renderer, s.fontPath,
                                            17.0f, view.second);
            const auto count = std::min(view.choices.size(), s.choices.size());
            for (std::size_t i = 0; i < count; ++i)
                s.choices[i] = std::make_unique<Text>(
                    s.renderer, s.fontPath, 16.0f, view.choices[i].label);
        }

        static void Activate(State& s, int index)
        {
            if (index < 0 ||
                index >= static_cast<int>(s.model.CurrentView().choices.size()))
                return;
            s.selected = index;
            RememberSelection(s); // Save the page we're leaving.
            const auto view = s.model.CurrentView();
            if (view.choices[static_cast<std::size_t>(index)].action ==
                NpcConversationModel::Action::Browse)
            {
                s.shopRequested = true;
                s.model.Close();
                return;
            }
            if (s.model.Choose(static_cast<std::size_t>(index)) &&
                s.model.IsOpen())
                RefreshView(s);  // Restore the destination page's selection.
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
    };
}
