#include "DreamBox/Items/PlayerEquipmentRenderer.h"

#include <cassert>
#include <cmath>

using namespace DreamBox;

int main()
{
    ItemBag bag;
    EquipmentLoadout gear;
    assert(!PlayerEquipmentRenderer::HasSword(gear));
    assert(!PlayerEquipmentRenderer::HasShield(gear));
    assert(!PlayerEquipmentRenderer::HasCap(gear));
    assert(!PlayerEquipmentRenderer::HasVest(gear));

    assert(bag.Add(CatalogItemId::IronSword, 1));
    assert(bag.Add(CatalogItemId::WoodenShield, 1));
    assert(bag.Add(CatalogItemId::LeatherCap, 1));
    assert(bag.Add(CatalogItemId::LeatherVest, 1));
    assert(gear.TryEquip(bag, CatalogItemId::IronSword));
    assert(gear.TryEquip(bag, CatalogItemId::WoodenShield));
    assert(gear.TryEquip(bag, CatalogItemId::LeatherCap));
    assert(gear.TryEquip(bag, CatalogItemId::LeatherVest));
    assert(PlayerEquipmentRenderer::HasSword(gear));
    assert(PlayerEquipmentRenderer::HasShield(gear));
    assert(PlayerEquipmentRenderer::HasCap(gear));
    assert(PlayerEquipmentRenderer::HasVest(gear));
    assert(bag.Count(CatalogItemId::IronSword) == 0);

    assert(gear.TryUnequip(bag, EquipmentSlot::OffHand));
    assert(!PlayerEquipmentRenderer::HasShield(gear));
    assert(bag.Count(CatalogItemId::WoodenShield) == 1);
    assert(gear.TryUnequip(bag, EquipmentSlot::Head));
    assert(!PlayerEquipmentRenderer::HasCap(gear));

    // Pixel coordinates are relative to original 16x16 sheet, not the
    // character's world-space collision bounds. Player sprites are 48x48.
    const SDL_FRect player{100.0f, 200.0f, 48.0f, 48.0f};
    const SDL_FRect pixel = PlayerEquipmentRenderer::PixelRect(player,
        5.0f, 7.0f, 6.0f, 5.0f);
    assert(std::fabs(pixel.x - 115.0f) < 0.001f);
    assert(std::fabs(pixel.y - 221.0f) < 0.001f);
    assert(std::fabs(pixel.w - 18.0f) < 0.001f);
    assert(std::fabs(pixel.h - 15.0f) < 0.001f);
    const SDL_FRect outside = PlayerEquipmentRenderer::PixelRect(player,
        -2.0f, 10.0f, 2.0f, 1.0f);
    assert(std::fabs(outside.x - 94.0f) < 0.001f);

    // No renderer available should be safe, in any direction and frame.
    for (const auto facing : {MeleeAttackController::Facing::Down,
                              MeleeAttackController::Facing::Up,
                              MeleeAttackController::Facing::Left,
                              MeleeAttackController::Facing::Right})
    {
        PlayerEquipmentRenderer::RenderBehind(nullptr, player, gear, facing, 0);
        PlayerEquipmentRenderer::RenderFront(nullptr, player, gear, facing, 1);
    }
    MeleeAttackController::BeginSession();
    assert(MeleeAttackController::TrySwing(true));
    assert(MeleeAttackController::IsSwinging());
    PlayerEquipmentRenderer::RenderFront(nullptr, player, gear,
        MeleeAttackController::Facing::Down, 0);

    return 0;
}
