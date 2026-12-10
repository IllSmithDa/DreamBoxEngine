#pragma once

#include <array>
#include <algorithm>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Phase 15A: small, session-scoped supply catalog. Existing Inventory
    // remains the authority for GoldCoin currency. Purchased supplies are
    // tracked here until ItemId/Inventory are extended with their item types.
    enum class ShopItem : std::size_t
    {
        HealthPotion = 0,
        ManaPotion = 1,
        Torch = 2,
        Count = 3
    };

    struct ShopCatalogEntry
    {
        ShopItem item;
        std::string_view name;
        int price;
        int initialStock;
    };

    class ShopInventoryModel final
    {
    public:
        enum class Result
        {
            Purchased,
            InsufficientGold,
            OutOfStock,
            PaymentUnavailable
        };

        static constexpr std::array<ShopCatalogEntry, 3> Catalog{{
            {ShopItem::HealthPotion, "HEALTH POTION", 5, 8},
            {ShopItem::ManaPotion, "MANA POTION", 8, 6},
            {ShopItem::Torch, "TORCH", 3, 12}
        }};

        ShopInventoryModel() { Reset(); }

        void Reset()
        {
            m_owned.fill(0);
            for (std::size_t i = 0; i < Catalog.size(); ++i)
                m_stock[i] = Catalog[i].initialStock;
        }

        int Owned(ShopItem item) const { return m_owned[Index(item)]; }
        int Stock(ShopItem item) const { return m_stock[Index(item)]; }

        // Charge callback must atomically deduct this price from the actual
        // player Inventory. No supply/stock changes on failed payment.
        template <typename Charge>
        Result Buy(ShopItem item, int goldBalance, Charge&& charge)
        {
            const auto index = Index(item);
            if (m_stock[index] == 0) return Result::OutOfStock;
            const int price = Catalog[index].price;
            if (goldBalance < price) return Result::InsufficientGold;
            if (!charge(price)) return Result::PaymentUnavailable;
            --m_stock[index];
            ++m_owned[index];
            return Result::Purchased;
        }

    private:
        static std::size_t Index(ShopItem item)
        {
            return std::min(static_cast<std::size_t>(item), Catalog.size() - 1);
        }
        std::array<int, 3> m_owned{};
        std::array<int, 3> m_stock{};
    };
}
