#include "DreamBox/PlayerEquipmentRenderer.h"
#include "DreamBox/Items/EquipmentLoadout.h"

#include <cassert>
#include <cmath>
#include <algorithm>

using namespace DreamBox;

static bool Near(float a, float b, float delta = 0.0005f)
{
    return std::fabs(a - b) < delta;
}

int main()
{
    ItemBag bag;
    EquipmentLoadout gear;
    assert(!PlayerEquipmentRenderer::HasSword(gear));
    assert(!PlayerEquipmentRenderer::HasShield(gear));
    assert(!PlayerEquipmentRenderer::HasCap(gear));
    assert(!PlayerEquipmentRenderer::HasVest(gear));
    assert(!PlayerEquipmentRenderer::HasBoots(gear));

    for (CatalogItemId id : {CatalogItemId::IronSword,
         CatalogItemId::WoodenShield, CatalogItemId::LeatherCap,
         CatalogItemId::LeatherVest, CatalogItemId::TravelerBoots})
    {
        assert(bag.Add(id, 1));
        assert(gear.TryEquip(bag, id));
        assert(bag.Count(id) == 0);
    }
    assert(PlayerEquipmentRenderer::HasSword(gear));
    assert(PlayerEquipmentRenderer::HasShield(gear));
    assert(PlayerEquipmentRenderer::HasCap(gear));
    assert(PlayerEquipmentRenderer::HasVest(gear));
    assert(PlayerEquipmentRenderer::HasBoots(gear));

    const auto idle = PlayerEquipmentRenderer::PoseForWalkFrame(0);
    const auto stepLeft = PlayerEquipmentRenderer::PoseForWalkFrame(1);
    const auto stepRight = PlayerEquipmentRenderer::PoseForWalkFrame(3);
    assert(Near(idle.bodyBob, 0.0f));
    assert(stepLeft.bodyBob < idle.bodyBob);
    assert(stepRight.bodyBob > idle.bodyBob);
    assert(stepLeft.handSway < stepRight.handSway);
    assert(stepLeft.bootStep == 1.0f && stepRight.bootStep == -1.0f);
    assert(Near(PlayerEquipmentRenderer::PoseForWalkFrame(4).bodyBob, 0.0f));
    assert(Near(PlayerEquipmentRenderer::PoseForWalkFrame(-3).bodyBob,
        stepLeft.bodyBob));

    const SDL_FRect player{100.0f, 200.0f, 48.0f, 48.0f};
    const auto rect = PlayerEquipmentRenderer::PixelRect(player, 5, 7, 6, 5);
    assert(Near(rect.x, 115.0f) && Near(rect.y, 221.0f));
    assert(Near(rect.w, 18.0f) && Near(rect.h, 15.0f));

    for (const auto facing : {MeleeAttackController::Facing::Down,
         MeleeAttackController::Facing::Up, MeleeAttackController::Facing::Left,
         MeleeAttackController::Facing::Right})
    {
        const auto early = MeleeAttackController::PoseAt(player, facing, 0.0f);
        const auto middle = MeleeAttackController::PoseAt(player, facing, 0.5f);
        const auto late = MeleeAttackController::PoseAt(player, facing, 1.0f);
        const float bladeLength = std::hypot(middle.tip.x - middle.guard.x,
            middle.tip.y - middle.guard.y);
        assert(bladeLength > 25.0f && bladeLength < 40.0f);
        assert(!Near(early.tip.x, late.tip.x) || !Near(early.tip.y, late.tip.y));
        assert(Near(std::hypot(middle.normal.x, middle.normal.y), 1.0f));
        assert(Near(MeleeAttackController::PoseAt(player,facing,-1.0f).tip.x,
            early.tip.x));
        assert(Near(MeleeAttackController::PoseAt(player,facing,2.0f).tip.y,
            late.tip.y));
        PlayerEquipmentRenderer::RenderBehind(nullptr, player, gear, facing, 1);
        PlayerEquipmentRenderer::RenderFront(nullptr, player, gear, facing, 3);
    }

    MeleeAttackController::BeginSession();
    MeleeAttackController::Update(0.016f, -1.0f, 0.0f);
    assert(MeleeAttackController::CurrentFacing() ==
        MeleeAttackController::Facing::Left);
    assert(MeleeAttackController::TrySwing(true));
    const auto attackPose = MeleeAttackController::CurrentSwordPose(player);
    MeleeAttackController::Update(0.075f, +1.0f, 0.0f);
    assert(MeleeAttackController::CurrentFacing() ==
        MeleeAttackController::Facing::Left); // locked for duration
    const auto midAttackPose = MeleeAttackController::CurrentSwordPose(player);
    assert(!Near(attackPose.tip.x, midAttackPose.tip.x) ||
        !Near(attackPose.tip.y, midAttackPose.tip.y));
    assert(!MeleeAttackController::TrySwing(true)); // cooldown
    MeleeAttackController::Render(nullptr, player);
    MeleeAttackController::Update(0.10f, 0.0f, 0.0f);
    MeleeAttackController::Update(0.10f, 0.0f, 0.0f);
    assert(!MeleeAttackController::IsSwinging());
    MeleeAttackController::Update(0.10f, +1.0f, 0.0f);
    assert(MeleeAttackController::CurrentFacing() ==
        MeleeAttackController::Facing::Right);

    assert(gear.TryUnequip(bag, EquipmentSlot::Feet));
    assert(!PlayerEquipmentRenderer::HasBoots(gear));
    assert(bag.Count(CatalogItemId::TravelerBoots) == 1);
}
