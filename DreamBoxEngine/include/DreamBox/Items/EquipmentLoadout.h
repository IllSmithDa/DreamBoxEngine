#pragma once

#include "DreamBox/Items/ItemBag.h"

#include <array>
#include <cstddef>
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
        // Public slot order is the UI order; UI never keeps a duplicate list.
        inline static constexpr std::array<EquipmentSlot, 8> Slots{{
            EquipmentSlot::MainHand, EquipmentSlot::OffHand,
            EquipmentSlot::Head, EquipmentSlot::Chest,
            EquipmentSlot::Hands, EquipmentSlot::Legs,
            EquipmentSlot::Feet, EquipmentSlot::Accessory
        }};

        static constexpr const char* SlotName(EquipmentSlot slot)
        {
            switch (slot)
            {
            case EquipmentSlot::MainHand: return "MAIN HAND";
            case EquipmentSlot::OffHand: return "OFF HAND";
            case EquipmentSlot::Head: return "HEAD";
            case EquipmentSlot::Chest: return "CHEST";
            case EquipmentSlot::Hands: return "HANDS";
            case EquipmentSlot::Legs: return "LEGS";
            case EquipmentSlot::Feet: return "FEET";
            case EquipmentSlot::Accessory: return "ACCESSORY";
            case EquipmentSlot::None: default: return "UNKNOWN";
            }
        }

        int FilledSlots() const
        {
            int filled = 0;
            for (const auto& item : m_equipped)
                if (item.has_value()) ++filled;
            return filled;
        }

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
            case EquipmentSlot::Head: return 2;
            case EquipmentSlot::Chest: return 3;
            case EquipmentSlot::Hands: return 4;
            case EquipmentSlot::Legs: return 5;
            case EquipmentSlot::Feet: return 6;
            case EquipmentSlot::Accessory: return 7;
            case EquipmentSlot::None: default: return -1;
            }
        }
        std::array<std::optional<CatalogItemId>, Slots.size()> m_equipped{};
    };
}
