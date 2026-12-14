#include "DreamBox/Items/WorldItemPickupData.h"
#include "DreamBox/PlayerVitals.h"
#include <cassert>
#include <iostream>
using namespace DreamBox;
int main()
{
    assert(WorldItemPickupData::Find("tree") == nullptr);
    assert(WorldItemPickupData::Find("gold") == nullptr);
    assert(WorldItemPickupData::Find("health_potion_pickup")->item == CatalogItemId::HealthPotion);
    assert(WorldItemPickupData::Find("mana_potion_pickup")->item == CatalogItemId::ManaPotion);
    assert(WorldItemPickupData::Find("torch_pickup")->item == CatalogItemId::Torch);
    assert(WorldItemPickupData::Find("standing_torch") == nullptr);
    ItemBag bag(2);
    auto& health = PlayerVitals::Session();
    health.Reset();
    assert(!health.UseHealthPotion(bag));
    assert(bag.Add(CatalogItemId::HealthPotion, 2));
    assert(!health.UseHealthPotion(bag)); // full HP must not consume
    assert(bag.Count(CatalogItemId::HealthPotion) == 2);
    assert(health.Damage(40));
    assert(health.Health() == 60);
    assert(health.UseHealthPotion(bag));
    assert(health.Health() == 95);
    assert(bag.Count(CatalogItemId::HealthPotion) == 1);
    assert(health.UseHealthPotion(bag));
    assert(health.Health() == 100);
    assert(bag.Count(CatalogItemId::HealthPotion) == 0);
    assert(!health.UseHealthPotion(bag));
    assert(health.Damage(200));
    assert(health.Health() == 0);
    health.Reset();
    assert(health.Health() == 100);
    assert(bag.Add(CatalogItemId::Torch, 1));
    assert(bag.Add(CatalogItemId::ManaPotion, 1));
    assert(bag.Count(CatalogItemId::Torch) == 1);
    assert(bag.Count(CatalogItemId::ManaPotion) == 1);
    std::cout << "World pickup catalog / PlayerVitals tests passed\n";
}
