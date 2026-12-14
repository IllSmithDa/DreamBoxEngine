#pragma once

#include "DreamBox/Items/ItemCatalog.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

namespace DreamBox
{
    struct BagStack
    {
        CatalogItemId item;
        int quantity;
    };

    // A reusable, strictly validated stack inventory for supplies, equipment
    // and materials. No SDL dependency. It never tracks the existing gold
    // currency, which remains authoritative in the engine's Inventory class.
    class ItemBag final
    {
    public:
        explicit ItemBag(std::size_t maxSlots = 40) : m_maxSlots(maxSlots) {}

        std::size_t Capacity() const { return m_maxSlots; }
        std::size_t SlotsUsed() const { return m_stacks.size(); }
        const std::vector<BagStack>& Stacks() const { return m_stacks; }

        void Clear() { m_stacks.clear(); }

        int Count(CatalogItemId item) const
        {
            if (!ItemCatalog::Find(item)) return 0;
            int total = 0;
            for (const BagStack& stack : m_stacks)
                if (stack.item == item) total += stack.quantity;
            return total;
        }

        bool CanAdd(CatalogItemId item, int quantity) const
        {
            const auto* def = ItemCatalog::Find(item);
            if (!def || quantity <= 0) return false;
            // Compute capacity without overflow, including partially used
            // stacks and currently available slots.
            long long available = static_cast<long long>(m_maxSlots - m_stacks.size()) * def->maxStack;
            for (const BagStack& stack : m_stacks)
                if (stack.item == item) available += def->maxStack - stack.quantity;
            return available >= quantity;
        }

        bool Add(CatalogItemId item, int quantity)
        {
            if (!CanAdd(item, quantity)) return false;
            const int limit = ItemCatalog::Find(item)->maxStack;
            for (BagStack& stack : m_stacks)
            {
                if (quantity == 0) break;
                if (stack.item != item) continue;
                const int amount = std::min(quantity, limit - stack.quantity);
                stack.quantity += amount;
                quantity -= amount;
            }
            while (quantity > 0)
            {
                const int amount = std::min(quantity, limit);
                m_stacks.push_back({item, amount});
                quantity -= amount;
            }
            return true;
        }

        bool CanRemove(CatalogItemId item, int quantity) const
        {
            return quantity > 0 && Count(item) >= quantity;
        }

        bool Remove(CatalogItemId item, int quantity)
        {
            if (!CanRemove(item, quantity)) return false;
            for (BagStack& stack : m_stacks)
            {
                if (quantity == 0) break;
                if (stack.item != item) continue;
                const int amount = std::min(quantity, stack.quantity);
                stack.quantity -= amount;
                quantity -= amount;
            }
            m_stacks.erase(std::remove_if(m_stacks.begin(), m_stacks.end(),
                [](const BagStack& s){ return s.quantity == 0; }), m_stacks.end());
            return true;
        }

        int DistinctOwned() const
        {
            int total = 0;
            for (const ItemDefinition& item : ItemCatalog::Entries)
                if (Count(item.id) > 0) ++total;
            return total;
        }

        // All-or-nothing restoration for future save-game loaders.
        // On invalid items, invalid counts or overflow, existing bag is intact.
        bool Restore(const std::vector<BagStack>& stacks)
        {
            ItemBag candidate(m_maxSlots);
            for (const BagStack& stack : stacks)
                if (!candidate.Add(stack.item, stack.quantity)) return false;
            m_stacks.swap(candidate.m_stacks);
            return true;
        }

    private:
        std::size_t m_maxSlots;
        std::vector<BagStack> m_stacks;
    };
}
