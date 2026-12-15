#include "DreamBox/Skills/SkillRegistry.h"
#include "DreamBox/Skills/SkillSelection.h"
#include "DreamBox/Combat/ElementalProjectileController.h"
#include "DreamBox/Combat/FireballSpellController.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace DreamBox;

static int checks = 0;
static void Check(bool okay, const char* message)
{
    ++checks;
    if (!okay) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
static bool Close(float a, float b, float eps=0.025f)
{
    return std::fabs(a-b) < eps;
}

static_assert(SkillRegistry::Count(SkillCategory::Magic) == 3);
static_assert(SkillRegistry::Count(SkillCategory::Melee) == 1);
static_assert(SkillRegistry::Count(SkillCategory::Ranged) == 1);
static_assert(SkillRegistry::At(SkillCategory::Melee,0)->id == SkillId::SwordSlash);
static_assert(SpellRegistry::CanUseSupport(SpellId::LightningBolt,
    Tag(SpellTag::ChainEligible)));

int main()
{
    Spellbook book;
    auto& selection = SkillSelection::Session();
    selection.Reset();
    Check(selection.SelectedMagic() == SpellId::Fireball,"Default F remains Fireball");
    Check(!selection.SelectMagic(SpellId::IceShard,book),"Cannot bind unlearned spell");
    Check(book.Learn(SpellId::Fireball),"Learn Fireball");
    Check(book.Learn(SpellId::IceShard),"Learn frost");
    Check(book.Learn(SpellId::LightningBolt),"Learn lightning");
    Check(!book.CanCast(SpellId::HealingLight),"Unimplemented heal cannot cast");
    Check(selection.SelectMagic(SpellId::IceShard,book),"Bind ice");
    Check(selection.SelectedMagic() == SpellId::IceShard,"Correct binding");
    Check(selection.SelectMagic(SpellId::LightningBolt,book),"Bind lightning");
    Check(selection.SelectedMagic() == SpellId::LightningBolt,"Correct lightning binding");
    Check(!selection.SelectMagic(SpellId::HealingLight,book),"Reject prototype");
    Check(!selection.SelectMagic(static_cast<SpellId>(234),book),"Reject unknown ID");

    auto& mana = FireballSpellController::Session();
    auto& controller = ElementalProjectileController::Session();
    const auto clear = [](const ElementalProjectileController::Rect&) { return false; };
    const auto blocked = [](const ElementalProjectileController::Rect& r)
        { return r.x + r.w >= 165.0f; };
    for (SpellId id : {SpellId::IceShard,SpellId::LightningBolt})
    {
        const auto* def = SpellRegistry::Find(id);
        Check(def && def->castImplemented,"Elemental spell playable");
        for (auto facing : {ElementalProjectileController::Direction::Down,
                            ElementalProjectileController::Direction::Up,
                            ElementalProjectileController::Direction::Left,
                            ElementalProjectileController::Direction::Right})
        {
            mana.Reset(); controller.Reset();
            Check(controller.Cast(id,{100,100},facing,book.CanCast(id),mana),
                  "Cast in all directions");
            Check(mana.Mana() == FireballSpellController::MaxMana - def->stats.manaCost,
                  "Correct MP deducted from shared pool");
            Check(Close(std::hypot(controller.Heading().x,controller.Heading().y),1.0f),
                  "Projectile direction unit vector");
            Check(Close(std::hypot(controller.Position().x-100,
                                   controller.Position().y-100),
                  FireballSpellController::MuzzleOffset),"Muzzle offset");
            Check(!controller.Cast(id,{100,100},facing,true,mana),
                  "No overlapping elemental projectiles");
            Check(!mana.Cast({100,100},facing,true),
                  "Cannot spawn Fireball during elemental cooldown");
            controller.Update(0.05f,clear);
            Check(Close(controller.DistanceTraveled(),def->stats.travelSpeed*0.05f),
                  "Uses registry movement speed");
            for (int tick=0;tick<80 && controller.CurrentPhase() ==
                 ElementalProjectileController::Phase::Traveling;++tick)
                controller.Update(0.08f,clear);
            Check(controller.CurrentPhase() == ElementalProjectileController::Phase::Impact,
                  "Range expires into visible impact");
            Check(Close(controller.DistanceTraveled(),def->stats.maxRange),
                  "Registry distance limit");
            controller.Update(0.20f,clear);
            controller.Update(0.20f,clear);
            Check(!controller.Active(),"Impact fades away");
        }
    }

    mana.Reset(); controller.Reset();
    Check(!controller.Cast(SpellId::IceShard,{100,100},
            ElementalProjectileController::Direction::Right,false,mana),
          "Cast rejects unlearned spell");
    Check(mana.Mana() == 100,"Rejected cast costs nothing");
    Check(controller.Cast(SpellId::IceShard,{100,100},
           ElementalProjectileController::Direction::Right,true,mana),
          "Collision test cast");
    controller.Update(0.20f,blocked);
    Check(controller.CurrentPhase() == ElementalProjectileController::Phase::Impact,
          "Solid impact begins early");
    Check(controller.DistanceTraveled() < 40.0f,"Wall stops projectile");
    Check(controller.Position().x + SpellRegistry::Find(SpellId::IceShard)->stats.projectileRadius
          <= 165.01f,"No wall penetration");

    mana.Reset(); controller.Reset();
    Check(mana.Cast({100,100},FireballSpellController::Direction::Down,true),
          "Original Fireball remains working");
    Check(!controller.Cast(SpellId::LightningBolt,{100,100},
        ElementalProjectileController::Direction::Down,true,mana),
        "Frost/lightning cannot start while fireball is active");

    // Shared regen and potion model: the old mana controller stays authoritative.
    mana.Reset(); controller.Reset();
    Check(controller.Cast(SpellId::LightningBolt,{200,200},
        ElementalProjectileController::Direction::Down,true,mana),
        "Cast electricity");
    Check(mana.Mana() == 76,"Lightning mana cost 24");
    mana.Update(0.10f,clear);
    Check(mana.Mana() >= 76,"Existing mana regeneration still advances");

    std::cout << "Phase16BSkillCastingTests: " << checks << " checks passed\n";
    return 0;
}
