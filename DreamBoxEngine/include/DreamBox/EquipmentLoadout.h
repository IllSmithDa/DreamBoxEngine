#pragma once

#include "DreamBox/ItemBag.h"

#include <array>
#include <optional>
#include <utility>

namespace DreamBox
{
    // Equipped gear is held OUTSIDE of the bag, exactly once. Swaps are
    // transactional: a full bag cannot silently destroy the old equipment.
    // Future combat/defense systems can read MainHand and OffHand directly.
    class EquipmentLoadout final
    {
    public:
        std::optional<CatalogItemId> Equipped(EquipmentSlot slot) const
        {
            const int index = Index(slot);
            return index < 0 ? std::nullopt : m_equipped[static_cast<std::size_t>(index)];
        }

        bool TryEquip(ItemBag& bag, CatalogItemId item)
        {
            const ItemDefinition* definition = ItemCatalog::Find(item);
            if (!definition || definition->action != ItemAction::Equip) return false;
            const int index = Index(definition->equipmentSlot);
            if (index < 0 || bag.Count(item) < 1) return false;
            ItemBag modified = bag;
            if (!modified.Remove(item, 1)) return false;
            const auto old = m_equipped[static_cast<std::size_t>(index)];
            if (old && !modified.Add(*old, 1)) return false;
            bag = std::move(modified);
            m_equipped[static_cast<std::size_t>(index)] = item;
            return true;
        }

        bool TryUnequip(ItemBag& bag, EquipmentSlot slot)
        {
            const int index = Index(slot);
            if (index < 0) return false;
            const auto old = m_equipped[static_cast<std::size_t>(index)];
            if (!old) return false;
            if (!bag.Add(*old, 1)) return false;
            m_equipped[static_cast<std::size_t>(index)].reset();
            return true;
        }

        void Clear() { m_equipped = {}; } // Only call when starting a new session.

    private:
        static constexpr int Index(EquipmentSlot slot)
        {
            switch (slot)
            {
            case EquipmentSlot::MainHand: return 0;
            case EquipmentSlot::OffHand: return 1;
            case EquipmentSlot::None: default: return -1;
            }
        }
        std::array<std::optional<CatalogItemId>, 2> m_equipped{};
    };
}
