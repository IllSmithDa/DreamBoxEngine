#include "DreamBox/Items/ItemCatalog.h"
#include "DreamBox/Items/ItemBag.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Items/EquipmentLoadout.h"
#include ".DreamBox/Items/ShopInventoryModel.h"

#include <cassert>
#include <vector>

int main()
{
    using namespace DreamBox;

    // Catalog: stable keys, item classifications, and no invented ownership.
    static_assert(ItemCatalog::Find(CatalogItemId::HealthPotion)->maxStack == 20);
    static_assert(ItemCatalog::Find(CatalogItemId::IronSword)->maxStack == 1);
    static_assert(ItemCatalog::FindByKey("iron_ore")->id == CatalogItemId::IronOre);
    static_assert(ItemCatalog::FindByKey("not_real") == nullptr);

    // Stack splitting, fixed slots, and transactional failure on overflow.
    ItemBag bag(2);
    assert(bag.Add(CatalogItemId::HealthPotion, 30));
    assert(bag.Count(CatalogItemId::HealthPotion) == 30);
    assert(bag.SlotsUsed() == 2);
    assert(bag.Add(CatalogItemId::HealthPotion, 10));
    assert(bag.Count(CatalogItemId::HealthPotion) == 40);
    assert(!bag.CanAdd(CatalogItemId::HealthPotion, 1));
    assert(!bag.Add(CatalogItemId::Torch, 1));
    assert(bag.Count(CatalogItemId::Torch) == 0);
    assert(!bag.Add(CatalogItemId::HealthPotion, 0));
    assert(!bag.Add(CatalogItemId::HealthPotion, -1));
    assert(!bag.Add(CatalogItemId::Count, 1));
    assert(!bag.Remove(CatalogItemId::HealthPotion, 41));
    assert(bag.Count(CatalogItemId::HealthPotion) == 40);
    assert(bag.Remove(CatalogItemId::HealthPotion, 21));
    assert(bag.Count(CatalogItemId::HealthPotion) == 19);
    assert(bag.SlotsUsed() == 1);
    assert(bag.Add(CatalogItemId::IronSword, 1));
    assert(!bag.Add(CatalogItemId::IronSword, 1));
    assert(bag.DistinctOwned() == 2);
    assert(!bag.Restore({{CatalogItemId::IronSword, 3}})); // 3 swords, 2 slots
    assert(bag.Count(CatalogItemId::HealthPotion) == 19);
    assert(bag.Restore({{CatalogItemId::IronOre, 5},{CatalogItemId::Torch, 2}}));
    assert(bag.Count(CatalogItemId::IronOre) == 5);
    assert(bag.Count(CatalogItemId::HealthPotion) == 0);
    assert(bag.Count(CatalogItemId::Torch) == 2);

    // Shop: one shared bag receives purchases and currency is charged once.
    ShopInventoryModel shop;
    int gold = 50;
    int charges = 0;
    auto charge = [&](int amount) {
        if (gold < amount) return false;
        gold -= amount;
        ++charges;
        return true;
    };
    assert(shop.Buy(ShopItem::HealthPotion, gold, charge) == ShopInventoryModel::Result::Purchased);
    assert(gold == 45 && charges == 1);
    assert(shop.Bag().Count(CatalogItemId::HealthPotion) == 1);
    assert(shop.Owned(ShopItem::HealthPotion) == 1);
    assert(shop.Stock(ShopItem::HealthPotion) == 7);
    assert(shop.Buy(ShopItem::ManaPotion, 1, charge) == ShopInventoryModel::Result::InsufficientGold);
    assert(charges == 1);
    for (int i=0; i<7; ++i)
        assert(shop.Buy(ShopItem::HealthPotion, 100, [](int){return true;}) == ShopInventoryModel::Result::Purchased);
    assert(shop.Buy(ShopItem::HealthPotion, 100, charge) == ShopInventoryModel::Result::OutOfStock);
    assert(charges == 1);

    // Full bag means no purchase and the charge callback is not invoked.
    ShopInventoryModel fullShop;
    for (int i=0; i<40; ++i)
        assert(fullShop.Bag().Add(CatalogItemId::IronSword, 1));
    int unexpectedCharges=0;
    auto impossibleCharge = [&](int) { ++unexpectedCharges; return true; };
    assert(fullShop.Buy(ShopItem::Torch, 500, impossibleCharge) ==
           ShopInventoryModel::Result::InventoryFull);
    assert(unexpectedCharges == 0);
    assert(fullShop.Stock(ShopItem::Torch) == 12);

    // Equipping moves an item out of the bag rather than duplicating it.
    ItemBag gearBag(2);
    assert(gearBag.Add(CatalogItemId::IronSword, 1));
    assert(gearBag.Add(CatalogItemId::WoodenShield, 1));
    EquipmentLoadout loadout;
    assert(loadout.TryEquip(gearBag, CatalogItemId::IronSword));
    assert(gearBag.Count(CatalogItemId::IronSword) == 0);
    assert(loadout.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword);
    assert(loadout.TryEquip(gearBag, CatalogItemId::WoodenShield));
    assert(loadout.Equipped(EquipmentSlot::OffHand) == CatalogItemId::WoodenShield);
    assert(!loadout.TryEquip(gearBag, CatalogItemId::Torch));
    assert(loadout.TryUnequip(gearBag, EquipmentSlot::MainHand));
    assert(gearBag.Count(CatalogItemId::IronSword) == 1);
    assert(!loadout.TryUnequip(gearBag, EquipmentSlot::MainHand));

    // Distinct learned-spell storage. No physical slots are consumed.
    Spellbook book;
    assert(!book.Knows(SpellId::Firebolt));
    assert(book.Learn(SpellId::Firebolt));
    assert(!book.Learn(SpellId::Firebolt));
    assert(book.Knows(SpellId::Firebolt));
    assert(book.LearnedCount() == 1);
    assert(!book.Learn(SpellId::Count));
    book.Clear();
    assert(book.LearnedCount() == 0);
    return 0;
}
