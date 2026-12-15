#include "DreamBox/Items/ItemCatalog.h"
#include "DreamBox/Items/ItemBag.h"
#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Items/ShopInventoryModel.h"
#include "DreamBox/Items/WorldItemPickupData.h"

// Tests the canonical Items/ include paths after removing legacy shims.
#include <cassert>
#include <type_traits>

static_assert(std::is_same_v<decltype(DreamBox::ItemCatalog::Entries)::value_type,
                             DreamBox::ItemDefinition>);

int main()
{
    using namespace DreamBox;

    ItemBag bag(4);
    assert(bag.Add(CatalogItemId::IronSword, 1));
    assert(bag.Count(CatalogItemId::IronSword) == 1);

    EquipmentLoadout loadout;
    assert(loadout.TryEquip(bag, CatalogItemId::IronSword));
    assert(bag.Count(CatalogItemId::IronSword) == 0);
    assert(loadout.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword);
    assert(loadout.TryUnequip(bag, EquipmentSlot::MainHand));
    assert(bag.Count(CatalogItemId::IronSword) == 1);

    auto* pickup = WorldItemPickupData::Find("leather_vest_pickup");
    assert(pickup != nullptr);
    assert(pickup->item == CatalogItemId::LeatherVest);

    Spellbook spells;
    assert(spells.Learn(SpellId::Firebolt));
    assert(spells.Knows(SpellId::Firebolt));

    ShopInventoryModel shop;
    const int initial = shop.Stock(ShopItem::Torch);
    bool charged = false;
    const auto result = shop.Buy(ShopItem::Torch, 30,
        [&](int price) { charged = (price == 3); return true; });
    assert(charged);
    assert(result == ShopInventoryModel::Result::Purchased);
    assert(shop.Stock(ShopItem::Torch) == initial - 1);
    assert(shop.Bag().Count(CatalogItemId::Torch) == 1);
    return 0;
}
