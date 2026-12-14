#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/Items/WorldItemPickupData.h"
#include "DreamBox/Items/ItemBag.h"
#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/MeleeAttackController.h"

#include <cassert>
#include <filesystem>
#include <string>
#include <iostream>

using namespace DreamBox;
int main()
{
    static_assert(ItemCatalog::Find(CatalogItemId::IronSword) != nullptr);
    assert(WorldObjectLayer::Supports("iron_sword_pickup"));
    assert(WorldItemPickupData::Find("iron_sword_pickup"));
    assert(WorldItemPickupData::Find("iron_sword_pickup")->item == CatalogItemId::IronSword);
    assert(WorldItemPickupData::Find("campfire") == nullptr);

    WorldObjectLayer objects;
    assert(objects.Place("iron_sword_pickup", 4, 5));
    assert(objects.Place("campfire", 7, 5));
    assert(objects.Objects().size() == 2);
    const std::filesystem::path map = std::filesystem::temp_directory_path() / "dreambox_15d_test.txt";
    std::string error;
    assert(objects.Write(map, error));
    WorldObjectLayer loaded;
    assert(loaded.Read(map, error));
    assert(loaded.At(4, 5) && loaded.At(4, 5)->type == "iron_sword_pickup");
    assert(loaded.At(7, 5) && loaded.At(7, 5)->type == "campfire");
    std::filesystem::remove(WorldObjectLayer::SidecarPath(map));

    ItemBag bag;
    EquipmentLoadout gear;
    assert(bag.Add(CatalogItemId::IronSword, 1));
    assert(gear.TryEquip(bag,CatalogItemId::IronSword));
    assert(bag.Count(CatalogItemId::IronSword) == 0);
    assert(gear.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword);
    assert(!gear.TryEquip(bag,CatalogItemId::IronSword));
    assert(gear.TryUnequip(bag,EquipmentSlot::MainHand));
    assert(bag.Count(CatalogItemId::IronSword) == 1);
    assert(!gear.Equipped(EquipmentSlot::MainHand).has_value());

    MeleeAttackController::BeginSession();
    assert(!MeleeAttackController::TrySwing(false));
    MeleeAttackController::Update(0.02f, 1.0f, 0.0f);
    assert(MeleeAttackController::CurrentFacing() == MeleeAttackController::Facing::Right);
    assert(MeleeAttackController::TrySwing(true));
    assert(MeleeAttackController::IsSwinging());
    assert(!MeleeAttackController::TrySwing(true));
    MeleeAttackController::Update(0.1f, 0, 0);
    assert(MeleeAttackController::Progress() > 0.0f);
    for(int i=0;i<10;++i) MeleeAttackController::Update(0.1f,0,0);
    assert(!MeleeAttackController::IsSwinging());
    assert(MeleeAttackController::TrySwing(true));
    MeleeAttackController::BeginSession();
    assert(!MeleeAttackController::IsSwinging());
    std::cout << "Phase15D tests passed\n";
}
