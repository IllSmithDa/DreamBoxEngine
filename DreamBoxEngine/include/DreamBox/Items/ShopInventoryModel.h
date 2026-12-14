#pragma once

#include "DreamBox/Items/ItemBag.h"

#include <array>
#include <algorithm>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Backward compatible with Phase 15A's shop UI, but the purchased items
    // now go to ONE reusable ItemBag rather than three hard-coded counters.
    enum class ShopItem : std::size_t
    {
        HealthPotion = 0, ManaPotion = 1, Torch = 2, Count = 3
    };

    struct ShopCatalogEntry
    {
        ShopItem item;
        std::string_view name;
        int price;
        int initialStock;
        CatalogItemId inventoryItem;
    };

    class ShopInventoryModel final
    {
    public:
        enum class Result
        {
            Purchased, InsufficientGold, OutOfStock,
            PaymentUnavailable, InventoryFull
        };

        inline static constexpr std::array<ShopCatalogEntry, 3> Catalog{{
            {ShopItem::HealthPotion, "HEALTH POTION", 5, 8, CatalogItemId::HealthPotion},
            {ShopItem::ManaPotion,   "MANA POTION",   8, 6, CatalogItemId::ManaPotion},
            {ShopItem::Torch,        "TORCH",         3, 12, CatalogItemId::Torch}
        }};

        ShopInventoryModel() { Reset(); }
        void Reset()
        {
            m_bag.Clear();
            for (std::size_t i = 0; i < Catalog.size(); ++i)
                m_stock[i] = Catalog[i].initialStock;
        }

        int Owned(ShopItem item) const
        {
            const auto* entry = Entry(item);
            return entry ? m_bag.Count(entry->inventoryItem) : 0;
        }
        int Stock(ShopItem item) const
        {
            const auto index = static_cast<std::size_t>(item);
            return index < Catalog.size() ? m_stock[index] : 0;
        }
        const ItemBag& Bag() const { return m_bag; }
        ItemBag& Bag() { return m_bag; }

        // A successful purchase charges the existing Inventory exactly once,
        // then inserts the item in the shared bag and decrements shop stock.
        template <typename Charge>
        Result Buy(ShopItem item, int goldBalance, Charge&& charge)
        {
            const auto index = static_cast<std::size_t>(item);
            if (index >= Catalog.size()) return Result::OutOfStock;
            const auto& entry = Catalog[index];
            if (m_stock[index] <= 0) return Result::OutOfStock;
            if (!m_bag.CanAdd(entry.inventoryItem, 1)) return Result::InventoryFull;
            if (goldBalance < entry.price) return Result::InsufficientGold;
            if (!charge(entry.price)) return Result::PaymentUnavailable;
            // CanAdd was checked before charging; no other code can modify the
            // bag during this synchronous transaction.
            m_bag.Add(entry.inventoryItem, 1);
            --m_stock[index];
            return Result::Purchased;
        }

    private:
        static constexpr const ShopCatalogEntry* Entry(ShopItem item)
        {
            const auto index = static_cast<std::size_t>(item);
            return index < Catalog.size() ? &Catalog[index] : nullptr;
        }
        ItemBag m_bag;
        std::array<int, 3> m_stock{};
    };
}
