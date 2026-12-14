#pragma once

#include "DreamBox/Items/ItemCatalog.h"
#include <array>
#include <string_view>

namespace DreamBox
{
    struct WorldItemPickupDefinition
    {
        std::string_view worldType;
        CatalogItemId item;
        int quantity;
    };

    class WorldItemPickupData final
    {
    public:
        inline static constexpr std::array<WorldItemPickupDefinition, 10> Entries{{
            {"health_potion_pickup", CatalogItemId::HealthPotion, 1},
            {"mana_potion_pickup", CatalogItemId::ManaPotion, 1},
            {"torch_pickup", CatalogItemId::Torch, 1},
            {"iron_sword_pickup", CatalogItemId::IronSword, 1},
            {"wooden_shield_pickup", CatalogItemId::WoodenShield, 1},
            {"leather_cap_pickup", CatalogItemId::LeatherCap, 1},
            {"leather_vest_pickup", CatalogItemId::LeatherVest, 1},
            {"traveler_boots_pickup", CatalogItemId::TravelerBoots, 1},
            {"copper_ring_pickup", CatalogItemId::CopperRing, 1},
            {"iron_ore_pickup", CatalogItemId::IronOre, 3}
        }};

        static constexpr const WorldItemPickupDefinition* Find(std::string_view worldType)
        {
            for (const auto& entry : Entries)
                if (entry.worldType == worldType) return &entry;
            return nullptr;
        }
    };
}
