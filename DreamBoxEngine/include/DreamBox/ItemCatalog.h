#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Independent catalog IDs. These intentionally DO NOT replace the existing
    // ItemId enum until Inventory.h / Inventory.cpp can be migrated together.
    enum class CatalogItemId : unsigned char
    {
        HealthPotion, ManaPotion, Torch,
        IronSword, WoodenShield, IronOre,
        LeatherCap, LeatherVest, TravelerBoots, CopperRing,
        Count
    };

    enum class ItemCategory : unsigned char
    {
        Consumables, Utilities, Equipment, Materials
    };

    enum class ItemAction : unsigned char
    {
        None, Consume, Equip, Place
    };

    // Slot IDs are stable, even before every type has equippable items.
    // None is not a wearable slot and is never shown in the loadout.
    enum class EquipmentSlot : unsigned char
    {
        None, MainHand, OffHand, Head, Chest, Hands, Legs, Feet, Accessory
    };

    enum class ItemIcon : unsigned char
    {
        HealthPotion, ManaPotion, Torch, Sword, Shield, Ore,
        Cap, Armor, Boots, Ring
    };

    struct ItemDefinition
    {
        CatalogItemId id;
        std::string_view saveKey; // stable, human-readable future save identifier
        std::string_view name;
        ItemCategory category;
        ItemAction action;
        ItemIcon icon;
        EquipmentSlot equipmentSlot;
        int maxStack;
        std::string_view description;
    };

    class ItemCatalog final
    {
    public:
        inline static constexpr std::array<ItemDefinition, 10> Entries{{
            {CatalogItemId::HealthPotion, "health_potion", "HEALTH POTION", ItemCategory::Consumables,
                ItemAction::Consume, ItemIcon::HealthPotion, EquipmentSlot::None, 20, "Restores HP once health is implemented."},
            {CatalogItemId::ManaPotion, "mana_potion", "MANA POTION", ItemCategory::Consumables,
                ItemAction::Consume, ItemIcon::ManaPotion, EquipmentSlot::None, 20, "Restores MP once magic is implemented."},
            {CatalogItemId::Torch, "torch", "TORCH", ItemCategory::Utilities,
                ItemAction::Place, ItemIcon::Torch, EquipmentSlot::None, 20, "A light source for future dark areas."},
            {CatalogItemId::IronSword, "iron_sword", "IRON SWORD", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Sword, EquipmentSlot::MainHand, 1, "A basic sword. Equip it in inventory to swing with Space."},
            {CatalogItemId::WoodenShield, "wooden_shield", "WOODEN SHIELD", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Shield, EquipmentSlot::OffHand, 1, "A basic offhand shield. Defense mechanics will be added later."},
            {CatalogItemId::IronOre, "iron_ore", "IRON ORE", ItemCategory::Materials,
                ItemAction::None, ItemIcon::Ore, EquipmentSlot::None, 99, "A material for future crafting."},
            {CatalogItemId::LeatherCap, "leather_cap", "LEATHER CAP", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Cap, EquipmentSlot::Head, 1, "A simple leather cap. Defensive attributes are not implemented yet."},
            {CatalogItemId::LeatherVest, "leather_vest", "LEATHER VEST", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Armor, EquipmentSlot::Chest, 1, "A lightweight leather vest. Defensive attributes are not implemented yet."},
            {CatalogItemId::TravelerBoots, "traveler_boots", "TRAVELER BOOTS", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Boots, EquipmentSlot::Feet, 1, "Sturdy traveling boots. Speed bonuses are not implemented yet."},
            {CatalogItemId::CopperRing, "copper_ring", "COPPER RING", ItemCategory::Equipment,
                ItemAction::Equip, ItemIcon::Ring, EquipmentSlot::Accessory, 1, "A simple copper ring. Magical bonuses are not implemented yet."}
        }};

        static constexpr const ItemDefinition* Find(CatalogItemId id)
        {
            const auto idx = static_cast<std::size_t>(id);
            if (idx >= Entries.size()) return nullptr;
            // Entries are indexed by the enum in this first catalog.
            return Entries[idx].id == id ? &Entries[idx] : nullptr;
        }

        static constexpr const ItemDefinition* FindByKey(std::string_view key)
        {
            for (const ItemDefinition& def : Entries)
                if (def.saveKey == key) return &def;
            return nullptr;
        }
    };
}
