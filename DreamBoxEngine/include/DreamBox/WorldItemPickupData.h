#pragma once

#include "DreamBox/ItemCatalog.h"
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
        inline static constexpr std::array<WorldItemPickupDefinition, 4> Entries{{
            {"health_potion_pickup", CatalogItemId::HealthPotion, 1},
            {"mana_potion_pickup", CatalogItemId::ManaPotion, 1},
            {"torch_pickup", CatalogItemId::Torch, 1},
            {"iron_sword_pickup", CatalogItemId::IronSword, 1}
        }};

        static constexpr const WorldItemPickupDefinition* Find(std::string_view worldType)
        {
            for (const auto& entry : Entries)
                if (entry.worldType == worldType) return &entry;
            return nullptr;
        }
    };
}
