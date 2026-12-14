#include "DreamBox/WorldObjectLayer.h"
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_surface.h>
#include "DreamBox/Items/WorldItemPickupData.h"
#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/Items/ItemBag.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <filesystem>
#include <string>
#include <vector>

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "CHECK failed: " #condition << " at line " << __LINE__ << '\n'; \
    std::exit(1); \
} } while(false)

using namespace DreamBox;
int main() {
    static_assert(static_cast<int>(CatalogItemId::IronSword)==3);
    static_assert(static_cast<int>(CatalogItemId::WoodenShield)==4);
    static_assert(static_cast<int>(CatalogItemId::IronOre)==5);
    static_assert(ItemCatalog::Entries.size() == static_cast<std::size_t>(CatalogItemId::Count));
    const std::array<std::pair<const char*,CatalogItemId>,5> gear{{
        {"wooden_shield_pickup",CatalogItemId::WoodenShield},
        {"leather_cap_pickup",CatalogItemId::LeatherCap},
        {"leather_vest_pickup",CatalogItemId::LeatherVest},
        {"traveler_boots_pickup",CatalogItemId::TravelerBoots},
        {"copper_ring_pickup",CatalogItemId::CopperRing}
    }};
    const std::array<EquipmentSlot,5> slots{{
        EquipmentSlot::OffHand,EquipmentSlot::Head,EquipmentSlot::Chest,
        EquipmentSlot::Feet,EquipmentSlot::Accessory
    }};
    WorldObjectLayer world;
    ItemBag bag;
    EquipmentLoadout loadout;
    for(std::size_t i=0;i<gear.size();++i){
        const auto [key,item]=gear[i];
        const auto *mapping=WorldItemPickupData::Find(key);
        CHECK(mapping && mapping->item==item && mapping->quantity==1);
        CHECK(WorldObjectLayer::Supports(key));
        CHECK(world.Place(key,static_cast<int>(i)+2,4));
        auto* def=ItemCatalog::Find(item);
        CHECK(def && def->action==ItemAction::Equip && def->equipmentSlot==slots[i]);
        CHECK(ItemCatalog::FindByKey(def->saveKey)==def);
        CHECK(bag.Add(mapping->item,mapping->quantity));
        CHECK(loadout.TryEquip(bag,item));
        CHECK(bag.Count(item)==0);
        CHECK(loadout.Equipped(slots[i]) && *loadout.Equipped(slots[i])==item);
    }
    CHECK(WorldObjectLayer::Supports("iron_ore_pickup"));
    const auto* ore = WorldItemPickupData::Find("iron_ore_pickup");
    CHECK(ore && ore->item == CatalogItemId::IronOre && ore->quantity == 3);
    CHECK(world.Place("iron_ore_pickup", 12, 5));
    CHECK(bag.Add(ore->item, ore->quantity));
    CHECK(bag.Count(CatalogItemId::IronOre) == 3);
    CHECK(ItemCatalog::Find(CatalogItemId::IronOre)->category == ItemCategory::Materials);
    CHECK(!loadout.TryEquip(bag, CatalogItemId::IronOre));
    CHECK(loadout.FilledSlots()==5);
    for(std::size_t i=0;i<gear.size();++i){
        CHECK(loadout.TryUnequip(bag,slots[i]));
        CHECK(!loadout.Equipped(slots[i]));
        CHECK(bag.Count(gear[i].second)==1);
    }
    const auto temp=std::filesystem::temp_directory_path() / "dreambox_phase15h_test";
    std::filesystem::create_directories(temp);
    const auto path=temp/"gear_map.txt";
    std::string error;
    CHECK(world.Write(path,error));
    WorldObjectLayer restored;
    CHECK(restored.Read(path,error));
    CHECK(restored.Objects()==world.Objects());
    for(std::size_t i=0;i<gear.size();++i){
        CHECK(restored.At(static_cast<int>(i)+2,4));
        CHECK(restored.At(static_cast<int>(i)+2,4)->type==gear[i].first);
    }
    // SDL_Renderer is opaque in real SDL3, so do not create it on the stack.
    // If an offscreen software renderer is available on this CI runner,
    // also exercise the pixel-art drawing path without opening a window.
    SDL_Surface* surface = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_RGBA8888);
    if (surface) {
        SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
        if (renderer) {
            for (const auto& o : restored.Objects())
                WorldObjectLayer::DrawIcon(renderer, o.type, {0, 0, 32, 32});
            SDL_DestroyRenderer(renderer);
        } else {
            std::cout << "Optional offscreen renderer unavailable; "
                         "object data checks still passed.\n";
        }
        SDL_DestroySurface(surface);
    } else {
        std::cout << "Optional offscreen surface unavailable; "
                     "object data checks still passed.\n";
    }
    std::filesystem::remove_all(temp);
}
