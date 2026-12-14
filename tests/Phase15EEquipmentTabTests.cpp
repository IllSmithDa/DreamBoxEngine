#include "DreamBox/Items/EquipmentLoadout.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace DreamBox;
int main()
{
    static_assert(EquipmentLoadout::Slots.size() == 8);
    assert(std::strcmp(EquipmentLoadout::SlotName(EquipmentSlot::MainHand), "MAIN HAND") == 0);
    assert(std::strcmp(EquipmentLoadout::SlotName(EquipmentSlot::Accessory), "ACCESSORY") == 0);
    ItemBag bag(3);
    EquipmentLoadout gear;
    for (auto slot : EquipmentLoadout::Slots) assert(!gear.Equipped(slot));
    assert(gear.FilledSlots() == 0);
    assert(bag.Add(CatalogItemId::IronSword, 1));
    assert(gear.TryEquip(bag, CatalogItemId::IronSword));
    assert(gear.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword);
    assert(gear.FilledSlots() == 1);
    assert(bag.Count(CatalogItemId::IronSword) == 0);
    assert(!gear.TryEquip(bag, CatalogItemId::IronSword));
    assert(gear.FilledSlots() == 1);
    // The catalog supports a shield in the offhand: one item per slot.
    assert(bag.Add(CatalogItemId::WoodenShield, 1));
    assert(gear.TryEquip(bag, CatalogItemId::WoodenShield));
    assert(gear.FilledSlots() == 2);
    assert(gear.Equipped(EquipmentSlot::OffHand) == CatalogItemId::WoodenShield);
    assert(gear.TryUnequip(bag, EquipmentSlot::MainHand));
    assert(gear.Equipped(EquipmentSlot::OffHand) == CatalogItemId::WoodenShield);
    assert(bag.Count(CatalogItemId::IronSword) == 1);
    assert(!gear.TryUnequip(bag, EquipmentSlot::MainHand));
    assert(gear.TryUnequip(bag, EquipmentSlot::OffHand));
    assert(gear.FilledSlots() == 0);
    // Full bag must not discard equipped gear.
    ItemBag full(1);
    EquipmentLoadout singleton;
    assert(full.Add(CatalogItemId::IronSword, 1));
    assert(singleton.TryEquip(full, CatalogItemId::IronSword));
    assert(full.Add(CatalogItemId::ManaPotion, 1));
    assert(!singleton.TryUnequip(full, EquipmentSlot::MainHand));
    assert(singleton.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword);
    assert(full.Count(CatalogItemId::ManaPotion) == 1);
    assert(full.Count(CatalogItemId::IronSword) == 0);
    singleton.Clear();
    assert(singleton.FilledSlots() == 0);
    std::cout << "Phase15E equipment tests passed\n";
}
