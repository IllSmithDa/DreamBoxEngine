#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Inventory.h"
#include "DreamBox/Text.h"
#include "DreamBox/Items/ShopInventoryModel.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/Items/ItemCatalog.h"
#include "DreamBox/PlayerVitals.h"
#include "DreamBox/Combat/FireballSpellController.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <atomic>
#include <array>
#include <concepts>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace DreamBox
{
    // Phase 15G: unified equipment/backpack view with corrected slot, icon, and empty-state layout.
    // The existing Inventory remains the sole authority for gold currency.
    class ShopInteractionUI final
    {
        struct State;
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
            s.inventoryTab = 0;
            s.inventoryPage = 0;
            s.gearScroll = 0;
            s.gearWheel.store(0);
            s.inventoryVisible.store(false);
            // SDL has no polling getter for wheel motion. Observe wheel events
            // without changing the engine's Input class or consuming events.
            if (!s.wheelWatchInstalled)
                s.wheelWatchInstalled = SDL_AddEventWatch(&ShopInteractionUI::ObserveWheel, nullptr);
            s.inventoryFeedback = "POTIONS: HEAL  |  SWORD: EQUIP";
            s.book.Clear();
            s.loadout.Clear();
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

        // GameScene calls this before InventoryCloseRequested; tab/header
        // clicks never overlap item cards, so one mouse click has one action.
        static void HandleInventoryItemUse(const Input& input)
        {
            State& s = Get();
            if (input.IsKeyPressed(SDL_SCANCODE_H))
            {
                TryUseHealthPotion();
                return;
            }
            if (input.IsKeyPressed(SDL_SCANCODE_M))
            {
                TryUseManaPotion();
                return;
            }
            if (!input.WasPointPressed()) return;
            const SDL_FPoint click = input.GetPointPosition();
            if (s.inventoryTab == EquipmentTab)
            {
                // Fixed loadout on the left, scrollable bag gear on the right.
                for (std::size_t i = 0; i < EquipmentLoadout::Slots.size(); ++i)
                {
                    const SDL_FRect cell = LoadoutCell(i);
                    if (!SDL_PointInRectFloat(&click, &cell)) continue;
                    const EquipmentSlot slot = EquipmentLoadout::Slots[i];
                    if (s.loadout.Equipped(slot))
                        s.inventoryFeedback = s.loadout.TryUnequip(s.model.Bag(), slot)
                            ? std::string(EquipmentLoadout::SlotName(slot)) + " UNEQUIPPED"
                            : "BAG FULL - CANNOT UNEQUIP";
                    return;
                }
                const auto gear = BackpackEquipment(s);
                ClampGearScroll(s, gear.size());
                for (int local = 0; local < GearRows; ++local)
                {
                    const int index = s.gearScroll + local;
                    if (index >= static_cast<int>(gear.size())) break;
                    const SDL_FRect cell = GearCell(local);
                    if (!SDL_PointInRectFloat(&click, &cell)) continue;
                    const InventoryEntry& item = gear[static_cast<std::size_t>(index)];
                    const ItemDefinition* def = ItemCatalog::Find(item.item);
                    if (def && def->action == ItemAction::Equip)
                    {
                        s.inventoryFeedback = s.loadout.TryEquip(s.model.Bag(), item.item)
                            ? std::string(def->name) + " EQUIPPED"
                            : "CANNOT EQUIP - CHECK BAG SPACE";
                        ClampGearScroll(s, BackpackEquipment(s).size());
                    }
                    return;
                }
                return;
            }
            const auto items = InventoryEntries(s);
            const std::size_t page = static_cast<std::size_t>(
                std::clamp(s.inventoryPage, 0, InventoryPages(s) - 1));
            for (std::size_t local = 0; local < 6; ++local)
            {
                const std::size_t index = page * 6 + local;
                if (index >= items.size()) break;
                const SDL_FRect cell{
                    local % 2 == 0 ? 341.0f : 656.0f,
                    283.0f + static_cast<float>(local / 2) * 99.0f,
                    282.0f, 89.0f};
                if (!SDL_PointInRectFloat(&click, &cell)) continue;
                const InventoryEntry& entry = items[index];
                if (!entry.currency && !entry.spell)
                {
                    if (entry.item == CatalogItemId::HealthPotion)
                        TryUseHealthPotion();
                    else if (entry.item == CatalogItemId::ManaPotion)
                        TryUseManaPotion();
                    else if (const ItemDefinition* def = ItemCatalog::Find(entry.item);
                             def && def->action == ItemAction::Equip)
                    {
                        s.inventoryFeedback = s.loadout.TryEquip(s.model.Bag(), entry.item)
                            ? std::string(def->name) + " EQUIPPED"
                            : "CANNOT EQUIP - CHECK BAG SPACE";
                    }
                }
                return;
            }
        }

        // Modal handling keeps inventory clicks out of GameScene navigation.
        static bool InventoryCloseRequested(const Input& input)
        {
            State& s = Get();
            if (input.IsKeyPressed(SDL_SCANCODE_I) ||
                input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
            {
                s.inventoryVisible.store(false);
                s.gearWheel.store(0);
                return true;
            }

            int newTab = s.inventoryTab;
            if (input.IsKeyPressed(SDL_SCANCODE_TAB) ||
                input.IsKeyPressed(SDL_SCANCODE_RIGHT))
                newTab = (newTab + 1) % InventoryTabCount;
            else if (input.IsKeyPressed(SDL_SCANCODE_LEFT))
                newTab = (newTab + InventoryTabCount - 1) % InventoryTabCount;
            if (newTab != s.inventoryTab)
            {
                s.inventoryTab = newTab;
                s.inventoryPage = 0;
            }

            if (input.WasPointPressed())
            {
                const SDL_FPoint click = input.GetPointPosition();
                if (SDL_PointInRectFloat(&click, &InventoryClose))
                {
                    s.inventoryVisible.store(false);
                    s.gearWheel.store(0);
                    return true;
                }
                for (int i = 0; i < InventoryTabCount; ++i)
                {
                    const SDL_FRect rect = InventoryTabRect(i);
                    if (SDL_PointInRectFloat(&click, &rect))
                    {
                        s.inventoryTab = i;
                        s.inventoryPage = 0;
                        return false;
                    }
                }
                if (s.inventoryTab == EquipmentTab)
                {
                    const int maxScroll = GearMaxScroll(BackpackEquipment(s).size());
                    if (SDL_PointInRectFloat(&click, &GearUp))
                        --s.gearScroll;
                    else if (SDL_PointInRectFloat(&click, &GearDown))
                        ++s.gearScroll;
                    else if (SDL_PointInRectFloat(&click, &GearTrack) && maxScroll > 0)
                    {
                        const float ratio = std::clamp((click.y - GearTrack.y) /
                            GearTrack.h, 0.0f, 1.0f);
                        s.gearScroll = static_cast<int>(ratio * maxScroll + 0.5f);
                    }
                    s.gearScroll = std::clamp(s.gearScroll, 0, maxScroll);
                }
                else
                {
                    if (SDL_PointInRectFloat(&click, &InventoryPrev))
                        s.inventoryPage = std::max(0, s.inventoryPage - 1);
                    else if (SDL_PointInRectFloat(&click, &InventoryNext))
                        ++s.inventoryPage;
                }
            }

            if (s.inventoryTab == EquipmentTab)
            {
                const int wheel = s.gearWheel.exchange(0);
                s.gearScroll -= wheel; // wheel up is positive in SDL
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEUP)) s.gearScroll -= GearRows;
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEDOWN)) s.gearScroll += GearRows;
                if (input.IsKeyPressed(SDL_SCANCODE_UP)) --s.gearScroll;
                if (input.IsKeyPressed(SDL_SCANCODE_DOWN)) ++s.gearScroll;
                ClampGearScroll(s, BackpackEquipment(s).size());
            }
            else
            {
                s.gearWheel.store(0);
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEUP))
                    s.inventoryPage = std::max(0, s.inventoryPage - 1);
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEDOWN)) ++s.inventoryPage;
                s.inventoryPage = std::clamp(s.inventoryPage, 0, InventoryPages(s) - 1);
            }
            return false;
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
            s.inventoryVisible.store(true);
            BeginModal(renderer, InventoryPanel);
            DrawClose(renderer, InventoryClose);
            DrawLabel(13, "INVENTORY", 22.0f, 640, 145);
            DrawLabel(14, "HP " + std::to_string(PlayerVitals::Session().Health()) +
                      "/" + std::to_string(PlayerVitals::MaxHealth) +
                      "  |  MP " +
                      std::to_string(FireballSpellController::Session().Mana()) +
                      "/" + std::to_string(FireballSpellController::MaxMana) +
                      "  |  " + s.inventoryFeedback, 10.0f, 640, 183);
            DrawLine(renderer, 335, 218, 945, 218);

            constexpr std::array<const char*, InventoryTabCount> names{{
                "ALL", "ITEMS", "EQUIPMENT", "MATERIALS", "SPELLS"
            }};
            for (int i = 0; i < InventoryTabCount; ++i)
            {
                const SDL_FRect tab = InventoryTabRect(i);
                const bool active = i == s.inventoryTab;
                Fill(renderer, tab, active ? 65 : 45,
                     active ? 96 : 65, active ? 126 : 85);
                Outline(renderer, tab, active ? 231 : 103,
                        active ? 187 : 131, active ? 102 : 157);
                DrawLabel(15 + i, names[static_cast<std::size_t>(i)],
                          10.0f, tab.x + tab.w * 0.5f, tab.y + 7);
            }

            if (s.inventoryTab == EquipmentTab)
            {
                RenderUnifiedEquipment(renderer, s);
                EndModal(renderer);
                return;
            }

            const std::vector<InventoryEntry> visible = InventoryEntries(s);
            const std::size_t entries = visible.size();
            const std::size_t pages = std::max<std::size_t>(1, (entries + 5) / 6);
            const std::size_t page = std::min<std::size_t>(
                static_cast<std::size_t>(std::max(0, s.inventoryPage)), pages - 1);
            for (std::size_t slot = 0; slot < 6; ++slot)
            {
                const std::size_t index = page * 6 + slot;
                if (index >= entries) break;
                const float x = slot % 2 == 0 ? 341.0f : 656.0f;
                const float y = 283.0f + static_cast<float>(slot / 2) * 99.0f;
                const SDL_FRect cell{x, y, 282.0f, 89.0f};
                Fill(renderer, cell, 44, 61, 82);
                Outline(renderer, cell, 91, 119, 146);
                const InventoryEntry& item = visible[index];
                if (item.currency)
                    DrawGoldIcon(renderer, x + 11, y + 19, 49);
                else if (item.spell)
                    DrawSpellIcon(renderer, item.spellId, x + 11, y + 19, 49);
                else
                    DrawItemIcon(renderer, item.item, x + 11, y + 19, 49);
                DrawLabel(40 + slot * 2, item.name, 13.0f, x + 179, y + 19);
                DrawLabel(41 + slot * 2,
                          item.spell ? "LEARNED" : "x" + std::to_string(item.count),
                          16.0f, x + 179, y + 47);
            }
            if (entries == 0)
                DrawLabel(35, s.inventoryTab == SpellsTab ? "NO SPELLS LEARNED YET"
                              : "NO ITEMS IN THIS CATEGORY",
                          16.0f, 640, 398);

            const bool canPrev = page > 0;
            const bool canNext = page + 1 < pages;
            Fill(renderer, InventoryPrev, canPrev ? 55 : 35,
                 canPrev ? 82 : 49, canPrev ? 108 : 65);
            Fill(renderer, InventoryNext, canNext ? 55 : 35,
                 canNext ? 82 : 49, canNext ? 108 : 65);
            Outline(renderer, InventoryPrev, 91, 117, 143);
            Outline(renderer, InventoryNext, 91, 117, 143);
            DrawLabel(33, "PREV", 12.0f, 384, 593);
            DrawLabel(34, "NEXT", 12.0f, 896, 593);
            DrawLabel(36, "PAGE " + std::to_string(page + 1) + "/" +
                      std::to_string(pages) + "  |  " +
                      std::to_string(s.model.Bag().SlotsUsed()) + "/" +
                      std::to_string(s.model.Bag().Capacity()) + " BAG SLOTS",
                      12.0f, 640, 594);
            DrawLabel(37, "CLICK POTION: USE  |  M/H: POTIONS  |  K: SKILLS MENU  |  I/ESC/X: CLOSE",
                      10.0f, 640, 628);
            EndModal(renderer);
        }

        static void RenderUnifiedEquipment(SDL_Renderer* renderer, State& s)
        {
            // Phase 15G: compact single-line loadout rows. The previous two
            // lines of text per 33px row overlapped each other and the borders.
            DrawLabel(24, "EQUIPPED LOADOUT", 12.0f, 482, 273);
            DrawLabel(25, "BACKPACK GEAR", 12.0f, 797, 273);

            // Eight fixed equipment slots; both columns share one text baseline.
            for (std::size_t i = 0; i < EquipmentLoadout::Slots.size(); ++i)
            {
                const SDL_FRect cell = LoadoutCell(i);
                const EquipmentSlot slot = EquipmentLoadout::Slots[i];
                const auto worn = s.loadout.Equipped(slot);
                Fill(renderer, cell, worn ? 49 : 44, worn ? 70 : 61,
                     worn ? 92 : 82);
                Outline(renderer, cell, worn ? 183 : 86,
                        worn ? 154 : 113, worn ? 98 : 139);

                constexpr float IconSize = 26.0f;
                const float iconX = cell.x + 6.0f;
                const float iconY = cell.y + (cell.h - IconSize) * 0.5f;
                if (worn)
                    DrawItemIcon(renderer, *worn, iconX, iconY, IconSize);
                else
                {
                    const SDL_FRect icon{iconX, iconY, IconSize, IconSize};
                    Fill(renderer, icon, 34, 47, 62);
                    Outline(renderer, icon, 73, 99, 126);
                }

                // Slot name and equipped item on the SAME line; neither can
                // overlap an adjacent row. These X coordinates are chosen so
                // MAIN HAND/OFF HAND and future gear names have room to fit.
                DrawLabel(64 + i * 2, EquipmentLoadout::SlotName(slot),
                          10.0f, cell.x + 103.0f, cell.y + 9.0f);
                const ItemDefinition* def = worn ? ItemCatalog::Find(*worn) : nullptr;
                DrawLabel(65 + i * 2, def ? std::string(def->name) : "EMPTY",
                          10.0f, cell.x + 225.0f, cell.y + 9.0f);
            }

            const auto gear = BackpackEquipment(s);
            ClampGearScroll(s, gear.size());

            // One cohesive backpack surface. Do not draw a stack of four large
            // empty item cards when no gear is in the backpack.
            const SDL_FRect gearSurface{652.0f, 307.0f, 278.0f, 243.0f};
            Fill(renderer, gearSurface, 36, 50, 69);
            Outline(renderer, gearSurface, 68, 91, 117);
            if (gear.empty())
            {
                DrawLabel(35, "NO GEAR IN BACKPACK", 12.0f,
                          gearSurface.x + gearSurface.w * 0.5f, 393.0f);
                DrawLabel(38, "UNEQUIP OR COLLECT GEAR", 10.0f,
                          gearSurface.x + gearSurface.w * 0.5f, 423.0f);
            }
            else
            {
                for (int local = 0; local < GearRows; ++local)
                {
                    const int index = s.gearScroll + local;
                    if (index >= static_cast<int>(gear.size())) break;
                    const SDL_FRect cell = GearCell(local);
                    Fill(renderer, cell, 44, 61, 82);
                    Outline(renderer, cell, 86, 113, 141);
                    const InventoryEntry& item = gear[static_cast<std::size_t>(index)];
                    DrawItemIcon(renderer, item.item,
                                 cell.x + 7.0f, cell.y + 6.0f, 43.0f);
                    DrawLabel(48 + static_cast<std::size_t>(local) * 2,
                              item.name, 12.0f,
                              cell.x + 169.0f, cell.y + 9.0f);
                    DrawLabel(49 + static_cast<std::size_t>(local) * 2,
                              "x" + std::to_string(item.count) + "  |  EQUIP",
                              10.0f, cell.x + 169.0f, cell.y + 32.0f);
                }
            }

            const int maxScroll = GearMaxScroll(gear.size());
            Fill(renderer, GearUp, s.gearScroll > 0 ? 54 : 35,
                 s.gearScroll > 0 ? 81 : 49, s.gearScroll > 0 ? 106 : 65);
            Fill(renderer, GearDown, s.gearScroll < maxScroll ? 54 : 35,
                 s.gearScroll < maxScroll ? 81 : 49,
                 s.gearScroll < maxScroll ? 106 : 65);
            Outline(renderer, GearUp, 93, 119, 148);
            Outline(renderer, GearDown, 93, 119, 148);
            DrawLabel(26, "UP", 10.5f,
                      GearUp.x + GearUp.w / 2.0f, GearUp.y + 6.0f);
            DrawLabel(27, "DOWN", 10.5f,
                      GearDown.x + GearDown.w / 2.0f, GearDown.y + 6.0f);
            DrawLabel(28,
                gear.empty() ? "0 GEAR ITEMS" :
                std::to_string(s.gearScroll + 1) + "-" +
                std::to_string(std::min(static_cast<int>(gear.size()),
                                        s.gearScroll + GearRows)) +
                " OF " + std::to_string(gear.size()),
                10.0f, 795, 563);

            // Only show the scrollbar when the bag contains enough distinct
            // gear types to actually scroll.
            if (maxScroll > 0)
            {
                Fill(renderer, GearTrack, 35, 48, 65);
                const float fraction = static_cast<float>(GearRows) /
                                       static_cast<float>(gear.size());
                const float thumbH = std::max(22.0f, GearTrack.h * fraction);
                const float start = static_cast<float>(s.gearScroll) / maxScroll;
                Fill(renderer,
                     {GearTrack.x, GearTrack.y + start * (GearTrack.h - thumbH),
                      GearTrack.w, thumbH}, 120, 156, 187);
            }

            DrawLabel(36, std::to_string(s.loadout.FilledSlots()) + "/" +
                      std::to_string(EquipmentLoadout::Slots.size()) + " EQUIPPED  |  " +
                      std::to_string(s.model.Bag().SlotsUsed()) + "/" +
                      std::to_string(s.model.Bag().Capacity()) + " BAG SLOTS",
                      12.0f, 640, 605);
            DrawLabel(37,
                      "CLICK SLOT: UNEQUIP  |  CLICK BACKPACK: EQUIP  |  WHEEL / PGUP / PGDN: SCROLL",
                      10.0f, 640, 628);
        }

        // For pickups/loot systems in a later phase: everyone writes to the
        // same bag; the screen automatically renders new catalog entries.
        static ItemBag& Backpack() { return Get().model.Bag(); }
        static const Spellbook& Spells() { return Get().book; }
        static Spellbook& MutableSpells() { return Get().book; }
        static EquipmentLoadout& Loadout() { return Get().loadout; }
        static const ShopInventoryModel& Supplies() { return Get().model; }

    private:
        inline static constexpr SDL_FRect ShopPanel{314, 131, 652, 501};
        inline static constexpr SDL_FRect ShopClose{921, 142, 34, 30};
        inline static constexpr SDL_FRect InventoryPanel{314, 112, 652, 550};
        inline static constexpr SDL_FRect InventoryClose{921, 130, 34, 35};
        inline static constexpr SDL_FRect InventoryPrev{342, 588, 84, 30};
        inline static constexpr SDL_FRect InventoryNext{854, 588, 84, 30};
        inline static constexpr SDL_FRect GearUp{655, 557, 71, 25};
        inline static constexpr SDL_FRect GearDown{856, 557, 74, 25};
        inline static constexpr SDL_FRect GearTrack{934, 313, 9, 235};
        static constexpr int EquipmentTab = 2;
        static constexpr int SpellsTab = 4;
        static constexpr int InventoryTabCount = 5;
        static constexpr int GearRows = 4;
        static SDL_FRect InventoryTabRect(int i)
        {
            return {335.0f + i * 123.0f, 233.0f, 118.0f, 32.0f};
        }
        static SDL_FRect LoadoutCell(std::size_t index)
        {
            return {337.0f, 298.0f + 36.0f * static_cast<float>(index),
                    292.0f, 33.0f};
        }
        static SDL_FRect GearCell(int local)
        {
            return {653.0f, 312.0f + 60.0f * local, 275.0f, 56.0f};
        }
        static int GearMaxScroll(std::size_t size)
        {
            return std::max(0, static_cast<int>(size) - GearRows);
        }
        struct InventoryEntry
        {
            std::string name;
            int count = 0;
            CatalogItemId item = CatalogItemId::HealthPotion;
            SpellId spellId = SpellId::Firebolt;
            bool currency = false;
            bool spell = false;
            bool equipped = false;
        };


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
            int inventoryTab = 0;
            int inventoryPage = 0;
            int gearScroll = 0;
            std::atomic<int> gearWheel{0};
            std::atomic<bool> inventoryVisible{false};
            bool wheelWatchInstalled = false;
            std::string inventoryFeedback = "POTIONS: HEAL  |  SWORD: EQUIP";
            Spellbook book;
            EquipmentLoadout loadout;
            std::array<Label, 96> labels{};
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
        };
        static State& Get() { static State state; return state; }
        static std::vector<InventoryEntry> InventoryEntries(const State& s)
        {
            std::vector<InventoryEntry> out;
            // ALL and ITEMS show the legacy currency in one place, without
            // duplicating its actual balance in ItemBag.
            if (s.inventoryTab == 0 || s.inventoryTab == 1)
                out.push_back({"GOLD COINS", s.gold, {}, {}, true, false});
            for (const auto& def : ItemCatalog::Entries)
            {
                if (s.inventoryTab == SpellsTab)
                    continue;
                const int count = s.model.Bag().Count(def.id);
                if (count <= 0) continue;
                if (s.inventoryTab == 1 && def.category != ItemCategory::Consumables &&
                    def.category != ItemCategory::Utilities) continue;
                if (s.inventoryTab == 2 && def.category != ItemCategory::Equipment) continue;
                if (s.inventoryTab == 3 && def.category != ItemCategory::Materials) continue;
                out.push_back({std::string(def.name), count, def.id, {}, false, false});
            }
            // Equipped items are shown only in EQUIPPED, not duplicated in
            // backpack views. Learned spells remain separate from the bag.
            if (s.inventoryTab == 0 || s.inventoryTab == SpellsTab)
            {
                for (const auto& def : Spellbook::Catalog)
                    if (s.book.Knows(def.id))
                        out.push_back({std::string(def.name), 1, {}, def.id, false, true});
            }
            return out;
        }
        static int InventoryPages(const State& s)
        {
            if (s.inventoryTab == EquipmentTab) return 1; // separate scroller
            const std::size_t count = InventoryEntries(s).size();
            return std::max(1, static_cast<int>((count + 5) / 6));
        }

        static std::vector<InventoryEntry> BackpackEquipment(const State& s)
        {
            // Reuse the same catalog ordering as normal inventory views.
            // Equipped items have been transferred out of ItemBag, exactly once.
            std::vector<InventoryEntry> items;
            for (const auto& def : ItemCatalog::Entries)
            {
                if (def.category != ItemCategory::Equipment) continue;
                const int count = s.model.Bag().Count(def.id);
                if (count > 0)
                    items.push_back({std::string(def.name), count,
                                     def.id, {}, false, false});
            }
            return items;
        }
        static void ClampGearScroll(State& s, std::size_t count)
        {
            s.gearScroll = std::clamp(s.gearScroll, 0, GearMaxScroll(count));
        }

        // SDL_AddEventWatch is observational: the regular Input event stream
        // receives these same events. Callback may run on a different thread;
        // only atomic fields are accessed here.
        static bool SDLCALL ObserveWheel(void*, SDL_Event* event)
        {
            if (!event || event->type != SDL_EVENT_MOUSE_WHEEL) return true;
            State& s = Get();
            if (!s.inventoryVisible.load()) return true;
            const float x = event->wheel.mouse_x;
            const float y = event->wheel.mouse_y;
            if (x < 649.0f || x > 948.0f || y < 280.0f || y > 582.0f)
                return true;
            int direction = (event->wheel.y > 0.0f) ? 1 :
                            (event->wheel.y < 0.0f) ? -1 : 0;
            if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                direction = -direction;
            if (direction != 0) s.gearWheel.fetch_add(direction);
            return true;
        }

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

        static void DrawItemIcon(SDL_Renderer* r, CatalogItemId id,
                                 float x, float y, float size)
        {
            switch (id)
            {
            case CatalogItemId::HealthPotion:
                DrawIcon(r, ShopItem::HealthPotion, x, y, size); return;
            case CatalogItemId::ManaPotion:
                DrawIcon(r, ShopItem::ManaPotion, x, y, size); return;
            case CatalogItemId::Torch:
                DrawIcon(r, ShopItem::Torch, x, y, size); return;
            default: break;
            }
            Fill(r, {x, y, size, size}, 25, 38, 53);
            // All equipment icons must fit the requested dimensions. The
            // original coordinates were fixed at 49px, which made the sword
            // extend outside the compact equipped-slot row when drawn at 26px.
            const float scale = size / 49.0f;
            const auto part = [=](float left, float top, float width, float height)
            {
                return SDL_FRect{x + left * scale, y + top * scale,
                                 width * scale, height * scale};
            };
            if (id == CatalogItemId::IronSword)
            {
                Fill(r, part(22, 6, 6, 30), 179, 201, 219);
                Fill(r, part(17, 28, 16, 6), 207, 170, 82);
                Fill(r, part(23, 34, 4, 10), 99, 65, 44);
            }
            else if (id == CatalogItemId::WoodenShield)
            {
                Fill(r, part(12, 8, 26, 28), 144, 103, 61);
                Fill(r, part(16, 12, 18, 22), 98, 131, 154);
                Fill(r, part(23, 12, 4, 22), 209, 180, 105);
            }
            else if (id == CatalogItemId::IronOre)
            {
                Fill(r, part(12, 24, 32, 15), 90, 105, 116);
                Fill(r, part(17, 12, 19, 22), 157, 172, 182);
                Fill(r, part(21, 15, 10, 8), 199, 210, 217);
            }
            else if (id == CatalogItemId::LeatherCap)
            {
                Fill(r, part(10, 20, 30, 14), 147, 96, 59);
                Fill(r, part(16, 12, 18, 12), 183, 126, 75);
                Fill(r, part(8, 30, 34, 5), 94, 58, 38);
            }
            else if (id == CatalogItemId::LeatherVest)
            {
                Fill(r, part(12, 12, 10, 9), 142, 86, 49);
                Fill(r, part(28, 12, 10, 9), 142, 86, 49);
                Fill(r, part(15, 20, 20, 24), 156, 101, 62);
                Fill(r, part(23, 20, 4, 24), 101, 59, 35);
                Fill(r, part(15, 38, 20, 4), 190, 140, 80);
            }
            else if (id == CatalogItemId::TravelerBoots)
            {
                Fill(r, part(10, 10, 11, 27), 152, 104, 65);
                Fill(r, part(29, 10, 11, 27), 152, 104, 65);
                Fill(r, part(6, 32, 18, 11), 87, 56, 39);
                Fill(r, part(26, 32, 18, 11), 87, 56, 39);
            }
            else if (id == CatalogItemId::CopperRing)
            {
                Fill(r, part(16, 16, 18, 5), 217, 129, 63);
                Fill(r, part(12, 20, 6, 17), 217, 129, 63);
                Fill(r, part(32, 20, 6, 17), 217, 129, 63);
                Fill(r, part(17, 35, 16, 5), 217, 129, 63);
                Fill(r, part(21, 10, 8, 10), 94, 195, 193);
            }
            else
            {
                Fill(r, part(15, 15, 20, 20), 117, 144, 164);
            }
            Outline(r, {x,y,size,size}, 102, 133, 166);
        }
        static void DrawSpellIcon(SDL_Renderer* r, SpellId spell,
                                  float x, float y, float size)
        {
            Fill(r, {x,y,size,size}, 28, 40, 62);
            if (spell == SpellId::Firebolt)
            {
                Fill(r, {x+17,y+17,18,26}, 240, 111, 51);
                Fill(r, {x+22,y+9,9,25}, 254, 189, 76);
            }
            else if (spell == SpellId::IceShard)
            {
                // Cyan shard and crossing frost facets.
                Fill(r, {x+22,y+8,8,36}, 92, 196, 234);
                Fill(r, {x+18,y+16,16,19}, 147, 223, 252);
                Fill(r, {x+12,y+23,28,6}, 208, 245, 255);
                Fill(r, {x+23,y+11,4,29}, 239, 252, 255);
            }
            else if (spell == SpellId::LightningBolt)
            {
                // Yellow angled lightning symbol; no texture dependency.
                Fill(r, {x+25,y+8,11,9}, 250, 221, 94);
                Fill(r, {x+21,y+17,11,9}, 250, 221, 94);
                Fill(r, {x+16,y+26,15,7}, 255, 243, 150);
                Fill(r, {x+19,y+33,7,11}, 249, 189, 59);
            }
            else
            {
                Fill(r, {x+21,y+10,8,31}, 174, 225, 180);
                Fill(r, {x+10,y+21,30,8}, 174, 225, 180);
            }
            Outline(r, {x,y,size,size}, 102, 133, 166);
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

        static void TryUseHealthPotion()
        {
            State& s = Get();
            if (PlayerVitals::Session().Health() >= PlayerVitals::MaxHealth)
                s.inventoryFeedback = "HEALTH IS ALREADY FULL";
            else if (s.model.Bag().Count(CatalogItemId::HealthPotion) == 0)
                s.inventoryFeedback = "NO HEALTH POTIONS OWNED";
            else if (PlayerVitals::Session().UseHealthPotion(s.model.Bag()))
                s.inventoryFeedback = "RESTORED UP TO 35 HP";
            else
                s.inventoryFeedback = "POTION COULD NOT BE USED";
        }

        static void TryUseManaPotion()
        {
            State& s = Get();
            auto& mana = FireballSpellController::Session();
            if (mana.Mana() >= FireballSpellController::MaxMana)
                s.inventoryFeedback = "MANA IS ALREADY FULL";
            else if (s.model.Bag().Count(CatalogItemId::ManaPotion) == 0)
                s.inventoryFeedback = "NO MANA POTIONS OWNED";
            else if (mana.UseManaPotion(s.model.Bag()))
                s.inventoryFeedback = "RESTORED UP TO 45 MP";
            else
                s.inventoryFeedback = "MANA POTION COULD NOT BE USED";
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
            case ShopInventoryModel::Result::InventoryFull:
                s.feedback = "INVENTORY FULL";
                break;
            }
        }
    };
}
