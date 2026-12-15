#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Items/Spellbook.h"
#include <cassert>
#include <cmath>

using namespace DreamBox;
using Fireball = FireballSpellController;

static bool Close(float a, float b, float eps = 0.01f)
{
    return std::fabs(a - b) < eps;
}

int main()
{
    Spellbook spellbook;
    Fireball magic;
    magic.Reset();
    assert(spellbook.LearnedCount() == 0);
    assert(!magic.Cast({100, 100}, Fireball::Direction::Right,
                       spellbook.Knows(SpellId::Fireball)));
    assert(magic.Mana() == Fireball::MaxMana);
    assert(spellbook.Learn(SpellId::Fireball));
    assert(spellbook.Knows(SpellId::Firebolt)); // backcompat alias
    assert(!spellbook.Learn(SpellId::Firebolt));
    assert(Spellbook::Catalog[0].name == "FIREBALL");
    assert(Spellbook::Catalog[0].key == "fireball");

    // Spawn is 26px ahead of the player, then move exactly 320 world units.
    assert(magic.Cast({100,100}, Fireball::Direction::Right, true));
    assert(Close(magic.Position().x, 126));
    assert(Close(magic.Position().y, 100));
    assert(magic.Mana() == 80);
    assert(!magic.Cast({100,100}, Fireball::Direction::Right, true));
    const auto clear = [](const Fireball::Rect&) { return false; };
    for (int i = 0; i < 30 &&
        magic.CurrentPhase() == Fireball::Phase::Traveling; ++i)
        magic.Update(0.10f, clear);
    assert(magic.CurrentPhase() == Fireball::Phase::Exploding);
    assert(Close(magic.DistanceTraveled(), Fireball::MaxDistance));
    assert(Close(magic.Position().x, 446));
    const float first = magic.BlastRadius();
    magic.Update(0.12f, clear);
    assert(magic.BlastRadius() > first);
    magic.Update(0.12f, clear);
    assert(magic.BlastRadius() <= Fireball::MaxBlastRadius);
    magic.Update(0.20f, clear);
    assert(!magic.Active());

    // Wall impact: stop before entering the blocked rectangle, explode there.
    magic.Reset();
    assert(magic.Cast({100,100}, Fireball::Direction::Right, true));
    int checks = 0;
    const auto wall = [&](const Fireball::Rect& bounds)
    {
        ++checks;
        return bounds.x + bounds.w > 171.0f;
    };
    magic.Update(0.20f, wall);
    assert(checks > 4); // stepped collision, not one huge jump
    assert(magic.CurrentPhase() == Fireball::Phase::Exploding);
    assert(magic.DistanceTraveled() < 72.0f);
    assert(magic.Position().x + Fireball::ProjectileRadius <= 171.01f);

    // Direction test: all four facings launch outward from player center.
    for (const auto direction : {Fireball::Direction::Up,
                                 Fireball::Direction::Down,
                                 Fireball::Direction::Left,
                                 Fireball::Direction::Right})
    {
        magic.Reset();
        assert(magic.Cast({200, 200}, direction, true));
        const auto pos = magic.Position();
        const auto heading = magic.Heading();
        assert(Close(std::hypot(heading.x, heading.y), 1.0f));
        assert(Close(std::hypot(pos.x - 200, pos.y - 200), Fireball::MuzzleOffset));
        magic.Update(0.05f, clear);
        assert(Close(magic.DistanceTraveled(), 18.0f));
    }

    // A Mana Potion consumes exactly one item and never at full MP.
    ItemBag bag;
    assert(bag.Add(CatalogItemId::ManaPotion, 2));
    magic.Reset();
    assert(!magic.UseManaPotion(bag));
    assert(bag.Count(CatalogItemId::ManaPotion) == 2);
    assert(magic.Cast({100,100}, Fireball::Direction::Down, true));
    assert(magic.UseManaPotion(bag));
    assert(magic.Mana() == Fireball::MaxMana);
    assert(bag.Count(CatalogItemId::ManaPotion) == 1);
    assert(!magic.UseManaPotion(bag));

    // Five consecutive casts (with resets of only the projectile timer)
    // drain mana; spells then require a potion or passive recovery.
    magic.Reset();
    for (int i = 0; i < 5; ++i)
    {
        assert(magic.Cast({0,0}, Fireball::Direction::Down, true));
        for (int tick = 0; tick < 15 && magic.Active(); ++tick)
            magic.Update(0.20f, clear);
    }
    assert(magic.Mana() >= 0 && magic.Mana() < 50);
    assert(magic.UseManaPotion(bag));
    assert(bag.Count(CatalogItemId::ManaPotion) == 0);

    // Huge delta times are clamped; bad or zero times don't advance.
    magic.Reset();
    assert(magic.Cast({0,0}, Fireball::Direction::Up, true));
    magic.Update(-2.0f, clear);
    magic.Update(0.0f, clear);
    assert(Close(magic.DistanceTraveled(), 0));
    magic.Update(12.0f, clear);
    assert(magic.DistanceTraveled() <= Fireball::Speed * 0.2f + 0.01f);
    return 0;
}
