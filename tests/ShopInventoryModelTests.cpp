#include "DreamBox/Items/ShopInventoryModel.h"
#include <cassert>

int main()
{
    using namespace DreamBox;
    ShopInventoryModel shop;
    int gold = 50;
    auto charge = [&](int amount) {
        if (gold < amount) return false;
        gold -= amount;
        return true;
    };
    assert(shop.Owned(ShopItem::HealthPotion) == 0);
    assert(shop.Stock(ShopItem::HealthPotion) == 8);
    assert(shop.Buy(ShopItem::HealthPotion, gold, charge) ==
           ShopInventoryModel::Result::Purchased);
    assert(gold == 45);
    assert(shop.Owned(ShopItem::HealthPotion) == 1);
    assert(shop.Stock(ShopItem::HealthPotion) == 7);

    // No coins? Never call charge or mutate stock.
    int chargeCount = 0;
    auto failIfCalled = [&](int) { ++chargeCount; return false; };
    assert(shop.Buy(ShopItem::ManaPotion, 2, failIfCalled) ==
           ShopInventoryModel::Result::InsufficientGold);
    assert(chargeCount == 0);
    assert(shop.Stock(ShopItem::ManaPotion) == 6);

    assert(shop.Buy(ShopItem::ManaPotion, 50, failIfCalled) ==
           ShopInventoryModel::Result::PaymentUnavailable);
    assert(chargeCount == 1);
    assert(shop.Owned(ShopItem::ManaPotion) == 0);

    // Finish stock with a successful charge callback.
    auto alwaysCharge = [](int) { return true; };
    for (int i=0; i<7; ++i)
        assert(shop.Buy(ShopItem::HealthPotion, 100, alwaysCharge) ==
               ShopInventoryModel::Result::Purchased);
    assert(shop.Stock(ShopItem::HealthPotion) == 0);
    assert(shop.Buy(ShopItem::HealthPotion, 100, alwaysCharge) ==
           ShopInventoryModel::Result::OutOfStock);
    assert(shop.Owned(ShopItem::HealthPotion) == 8);

    shop.Reset();
    assert(shop.Owned(ShopItem::HealthPotion) == 0);
    assert(shop.Stock(ShopItem::HealthPotion) == 8);
    return 0;
}
