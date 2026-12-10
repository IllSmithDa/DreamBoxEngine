#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Inventory.h"
#include "DreamBox/Text.h"
#include "DreamBox/ShopInventoryModel.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <memory>
#include <string>
#include <utility>

namespace DreamBox
{
    // Screen-space shop + visual inventory for Phase 15A. Uses the existing
    // Inventory for coins; the purchasable supply counts are a small temporary
    // extension until ItemId/Inventory are expanded with these new types.
    class ShopInteractionUI final
    {
    public:
        static void BeginSession(SDL_Renderer* renderer,
                                 const std::string& fontPath)
        {
            State& s = Get();
            s.renderer = renderer;
            s.font = fontPath;
            s.model.Reset();
            s.open = false;
            s.selected = 0;
            s.hovered = -1;
            s.feedback = "SELECT AN ITEM TO BUY";
            s.gold = 0;
            for (auto& label : s.labels) label = {};
        }

        static bool IsOpen() { return Get().open; }
        static void SetGoldCount(int count) { Get().gold = std::max(0, count); }
        static void Open()
        {
            State& s = Get();
            s.open = true;
            s.selected = 0;
            s.hovered = -1;
            s.feedback = "SELECT AN ITEM TO BUY";
        }
        static void Close() { Get().open = false; }

        // Returns true to dismiss the visual inventory. The caller keeps the
        // inventory overlay modal and consumes all other clicks/key presses.
        static bool InventoryCloseRequested(const Input& input)
        {
            if (input.IsKeyPressed(SDL_SCANCODE_I) ||
                input.IsKeyPressed(SDL_SCANCODE_ESCAPE)) return true;
            if (!input.WasPointPressed()) return false;
            const SDL_FPoint mouse = input.GetPointPosition();
            return SDL_PointInRectFloat(&mouse, &InventoryClose);
        }

        static void HandleInput(const Input& input, Inventory& wallet)
        {
            State& s = Get();
            if (!s.open) return;
            if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE) ||
                input.IsKeyPressed(SDL_SCANCODE_E))
            {
                s.open = false;
                return;
            }

            if (input.WasMouseMoved())
            {
                s.hovered = -1;
                const SDL_FPoint cursor{input.GetMouseX(), input.GetMouseY()};
                for (int i = 0; i < 3; ++i)
                {
                    const SDL_FRect button = BuyButton(i);
                    if (SDL_PointInRectFloat(&cursor, &button))
                    {
                        s.hovered = i;
                        s.selected = i;
                        break;
                    }
                }
            }
            if (input.IsKeyPressed(SDL_SCANCODE_UP))
            {
                s.selected = (s.selected + 2) % 3;
                s.hovered = -1;
            }
            if (input.IsKeyPressed(SDL_SCANCODE_DOWN))
            {
                s.selected = (s.selected + 1) % 3;
                s.hovered = -1;
            }
            if (input.WasPointPressed())
            {
                const SDL_FPoint click = input.GetPointPosition();
                if (SDL_PointInRectFloat(&click, &ShopClose))
                {
                    s.open = false;
                    return;
                }
                for (int i = 0; i < 3; ++i)
                {
                    const SDL_FRect button = BuyButton(i);
                    if (SDL_PointInRectFloat(&click, &button))
                    {
                        s.selected = i;
                        BuySelected(wallet);
                        return;
                    }
                }
            }
            if (input.IsKeyPressed(SDL_SCANCODE_RETURN)) BuySelected(wallet);
        }

        static void RenderShop(SDL_Renderer* renderer)
        {
            State& s = Get();
            if (!s.open || !renderer) return;
            BeginModal(renderer, ShopPanel);
            DrawClose(renderer, ShopClose);
            DrawLabel(0, "SHOPKEEPER - SUPPLIES", 21.0f, 640, 164);
            DrawLabel(1, "GOLD: " + std::to_string(s.gold),
                      16.0f, 640, 205);
            DrawLine(renderer, 336, 235, 944, 235);

            for (int i = 0; i < 3; ++i)
            {
                const auto& entry = ShopInventoryModel::Catalog[static_cast<std::size_t>(i)];
                const SDL_FRect row = ShopRow(i);
                Fill(renderer, row, 43, 60, 80);
                Outline(renderer, row, 84, 113, 145);
                DrawIcon(renderer, entry.item, row.x + 14, row.y + 13, 49);
                DrawLabel(2+i*3, std::string(entry.name), 16.0f,
                          row.x + 217, row.y + 15);
                DrawLabel(3+i*3,
                          "PRICE: " + std::to_string(entry.price) +
                          " G  |  STOCK: " + std::to_string(s.model.Stock(entry.item)),
                          13.0f, row.x + 217, row.y + 45);
                const SDL_FRect button = BuyButton(i);
                const bool selected = s.selected == i;
                Fill(renderer, button, selected ? 64 : 53,
                     selected ? 99 : 78, selected ? 131 : 104);
                Outline(renderer, button,
                        selected ? 237 : 111,
                        selected ? 191 : 145,
                        selected ? 100 : 178);
                DrawLabel(4+i*3, "BUY", 15.0f,
                          button.x + button.w * 0.5f, button.y + 10);
            }
            DrawLabel(11, s.feedback, 14.0f, 640, 568);
            DrawLabel(12, "UP/DOWN: select | ENTER: buy | ESC/E or X: close",
                      12.0f, 640, 606);
            EndModal(renderer);
        }

        static void RenderInventory(SDL_Renderer* renderer)
        {
            if (!renderer) return;
            State& s = Get();
            BeginModal(renderer, InventoryPanel);
            DrawClose(renderer, InventoryClose);
            DrawLabel(13, "INVENTORY", 22.0f, 640, 157);
            DrawLabel(14, "ITEMS OWNED - THIS GAME SESSION", 13.0f, 640, 199);
            DrawLine(renderer, 335, 233, 945, 233);

            // Gold is still owned by the existing Inventory. Bought supplies
            // are displayed alongside it in this temporary unified view.
            for (int i = 0; i < 4; ++i)
            {
                const float x = i % 2 == 0 ? 341.0f : 656.0f;
                const float y = i / 2 == 0 ? 252.0f : 375.0f;
                const SDL_FRect cell{x, y, 282.0f, 104.0f};
                Fill(renderer, cell, 44, 61, 82);
                Outline(renderer, cell, 91, 119, 146);
                if (i == 0)
                {
                    DrawGoldIcon(renderer, x + 11, y + 25, 49);
                    DrawLabel(15, "GOLD COINS", 15.0f, x + 180, y + 26);
                    DrawLabel(16, "x" + std::to_string(s.gold),
                              18.0f, x + 180, y + 56);
                }
                else
                {
                    const auto& item = ShopInventoryModel::Catalog[static_cast<std::size_t>(i - 1)];
                    DrawIcon(renderer, item.item, x + 11, y + 25, 49);
                    DrawLabel(17 + (i - 1) * 2, std::string(item.name),
                              14.0f, x + 180, y + 26);
                    DrawLabel(18 + (i - 1) * 2,
                              "x" + std::to_string(s.model.Owned(item.item)),
                              18.0f, x + 180, y + 56);
                }
            }
            DrawLabel(23, "I / ESC or X to close. Supplies are session-only in Phase 15A.",
                      12.0f, 640, 560);
            EndModal(renderer);
        }

        static const ShopInventoryModel& Supplies() { return Get().model; }

    private:
        inline static constexpr SDL_FRect ShopPanel{314, 131, 652, 501};
        inline static constexpr SDL_FRect ShopClose{921, 142, 34, 30};
        inline static constexpr SDL_FRect InventoryPanel{314, 131, 652, 501};
        inline static constexpr SDL_FRect InventoryClose{921, 142, 34, 30};

        struct Label
        {
            std::string content;
            float size = 0;
            std::unique_ptr<Text> text;
        };
        struct State
        {
            SDL_Renderer* renderer = nullptr;
            std::string font;
            ShopInventoryModel model;
            bool open = false;
            int selected = 0;
            int hovered = -1;
            std::string feedback;
            int gold = 0;
            std::array<Label, 24> labels{};
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
        };
        static State& Get() { static State state; return state; }
        static SDL_FRect ShopRow(int i)
        {
            return {335.0f, 251.0f + 99.0f * i, 610.0f, 89.0f};
        }
        static SDL_FRect BuyButton(int i)
        {
            return {836.0f, 270.0f + 99.0f * i, 96.0f, 42.0f};
        }
        static void Fill(SDL_Renderer* r, SDL_FRect b,
                         Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha=255)
        {
            SDL_SetRenderDrawColor(r, red, green, blue, alpha);
            SDL_RenderFillRect(r, &b);
        }
        static void Outline(SDL_Renderer* r, SDL_FRect b,
                            Uint8 red, Uint8 green, Uint8 blue)
        {
            SDL_SetRenderDrawColor(r, red, green, blue, 255);
            SDL_RenderRect(r, &b);
        }
        static void DrawLine(SDL_Renderer* r, float x1, float y1, float x2, float y2)
        {
            SDL_SetRenderDrawColor(r, 104, 137, 169, 255);
            SDL_RenderLine(r, x1, y1, x2, y2);
        }
        static void BeginModal(SDL_Renderer* r, SDL_FRect panel)
        {
            State& s = Get();
            SDL_GetRenderDrawBlendMode(r, &s.prior);
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            Fill(r, {0, 0, 1280, 720}, 0, 0, 0, 175);
            Fill(r, panel, 31, 44, 61, 255);
            Outline(r, panel, 126, 161, 192);
        }
        static void EndModal(SDL_Renderer* r)
        {
            SDL_SetRenderDrawBlendMode(r, Get().prior);
        }
        static void DrawClose(SDL_Renderer* r, SDL_FRect b)
        {
            Fill(r, b, 55, 79, 106);
            Outline(r, b, 138, 171, 202);
            DrawLine(r, b.x+11, b.y+10, b.x+23, b.y+20);
            DrawLine(r, b.x+23, b.y+10, b.x+11, b.y+20);
        }
        static void DrawLabel(std::size_t index, const std::string& content,
                              float size, float centerX, float topY)
        {
            State& s = Get();
            if (!s.renderer || s.font.empty() || index >= s.labels.size()) return;
            Label& label = s.labels[index];
            if (!label.text || label.content != content || label.size != size)
            {
                label.content = content;
                label.size = size;
                label.text = std::make_unique<Text>(s.renderer, s.font, size, content);
            }
            label.text->RenderCentered(s.renderer, centerX, topY);
        }
        static void DrawGoldIcon(SDL_Renderer* r, float x, float y, float sz)
        {
            Fill(r, {x+3, y+18, sz-7, sz-24}, 174, 110, 22);
            Fill(r, {x+5, y+12, sz-10, sz-24}, 231, 171, 43);
            Fill(r, {x+12, y+4, sz-25, sz-18}, 255, 213, 86);
            Fill(r, {x+15, y+7, 7, 5}, 255, 241, 167);
        }
        static void DrawIcon(SDL_Renderer* r, ShopItem type,
                             float x, float y, float sz)
        {
            // Deliberately code-drawn: no new PNG dependencies required.
            Fill(r, {x, y, sz, sz}, 24, 35, 48);
            if (type == ShopItem::Torch)
            {
                Fill(r, {x+19,y+21,10,24}, 126, 84, 43);
                Fill(r, {x+14,y+10,20,20}, 222, 104, 39);
                Fill(r, {x+20,y+3,10,20}, 255, 192, 59);
                Fill(r, {x+23,y+10,4,8}, 255, 233, 142);
            }
            else
            {
                const bool hp = type == ShopItem::HealthPotion;
                Fill(r, {x+17,y+8,15,7}, 167, 140, 98);  // cork
                Fill(r, {x+18,y+15,13,7}, 184, 214, 223); // neck
                Fill(r, {x+8,y+22,33,23}, 156, 190, 210); // glass
                Fill(r, {x+12,y+27,25,15}, hp ? 197 : 65,
                                           hp ? 52 : 101,
                                           hp ? 69 : 224); // liquid
                Fill(r, {x+14,y+27,6,7}, hp ? 255 : 133,
                                         hp ? 147 : 188,
                                         hp ? 151 : 254);
            }
            Outline(r, {x, y, sz, sz}, 102, 133, 166);
        }

        // Compile-time adapter for existing Inventory versions. A purchase is
        // NOT permitted if the inventory cannot genuinely deduct the coins.
        template <typename Inv>
        static bool ChargeGold(Inv& wallet, int price)
        {
            const int before = wallet.Count(ItemId::GoldCoin);
            if (price <= 0 || before < price) return false;
            if constexpr (requires (Inv& x, int n)
                { {x.Remove(ItemId::GoldCoin, n)} -> std::convertible_to<bool>; })
                return wallet.Remove(ItemId::GoldCoin, price);
            else if constexpr (requires (Inv& x, int n)
                { x.Remove(ItemId::GoldCoin, n); })
            {
                wallet.Remove(ItemId::GoldCoin, price);
                return wallet.Count(ItemId::GoldCoin) == before - price;
            }
            else if constexpr (requires (Inv& x, int n)
                { {x.TryRemove(ItemId::GoldCoin, n)} -> std::convertible_to<bool>; })
                return wallet.TryRemove(ItemId::GoldCoin, price);
            else
                return false;
        }

        static void BuySelected(Inventory& wallet)
        {
            State& s = Get();
            const std::size_t i = static_cast<std::size_t>(s.selected);
            if (i >= ShopInventoryModel::Catalog.size()) return;
            const auto& entry = ShopInventoryModel::Catalog[i];
            const auto result = s.model.Buy(entry.item,
                    wallet.Count(ItemId::GoldCoin),
                    [&wallet](int price) { return ChargeGold(wallet, price); });
            s.gold = wallet.Count(ItemId::GoldCoin);
            switch (result)
            {
            case ShopInventoryModel::Result::Purchased:
                s.feedback = "PURCHASED 1 " + std::string(entry.name);
                break;
            case ShopInventoryModel::Result::InsufficientGold:
                s.feedback = "NOT ENOUGH GOLD";
                break;
            case ShopInventoryModel::Result::OutOfStock:
                s.feedback = "ITEM OUT OF STOCK";
                break;
            case ShopInventoryModel::Result::PaymentUnavailable:
                s.feedback = "PURCHASE FAILED - GOLD CANNOT BE DEDUCTED";
                break;
            }
        }
    };
}
