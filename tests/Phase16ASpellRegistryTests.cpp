#include "DreamBox/Spells/SpellRegistry.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Combat/FireballSpellController.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace DreamBox;

static int checks = 0;
static void Check(bool condition, const char* message)
{
    ++checks;
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

static bool Near(float a, float b)
{
    return std::fabs(a - b) < 0.005f;
}

static_assert(SpellRegistry::Valid());
static_assert(SpellRegistry::Find(SpellId::Firebolt) ==
              SpellRegistry::Find(SpellId::Fireball));
static_assert(SpellRegistry::CountFor(SpellElement::Fire) == 1);
static_assert(SpellRegistry::CountFor(SpellElement::Frost) == 1);
static_assert(SpellRegistry::CountFor(SpellElement::Lightning) == 1);
static_assert(SpellRegistry::CanUseSupport(SpellId::Fireball,
    Tag(SpellTag::Projectile) | SpellTag::Area));
static_assert(!SpellRegistry::CanUseSupport(SpellId::IceShard,
    Tag(SpellTag::Area)));

int main()
{
    // Existing numeric IDs and key strings are save-compatible.
    Check(static_cast<int>(SpellId::Fireball) == 0, "Fireball ID remains 0");
    Check(static_cast<int>(SpellId::HealingLight) == 1, "HealingLight ID remains 1");
    Check(static_cast<int>(SpellId::IceShard) == 2, "IceShard new ID");
    Check(static_cast<int>(SpellId::LightningBolt) == 3, "LightningBolt new ID");
    Check(Spellbook::Catalog.size() == 4, "Spellbook delegates to registry");
    Check(Spellbook::Catalog[0].key == "fireball", "Original Fireball key");
    Check(Spellbook::Catalog[1].key == "healing_light", "Original Healing Light key");
    Check(SpellRegistry::FindByKey("fireball")->id == SpellId::Fireball, "Key lookup");
    Check(SpellRegistry::FindByKey("ice_shard")->element == SpellElement::Frost,
          "Frost registration");
    Check(SpellRegistry::FindByKey("lightning_bolt")->element == SpellElement::Lightning,
          "Lightning registration");
    Check(SpellRegistry::FindByKey("unknown_spell") == nullptr, "Unknown key");
    Check(SpellRegistry::Find(static_cast<SpellId>(255)) == nullptr, "Invalid ID");

    // Intent/status metadata are descriptive only, not a damage implementation.
    const auto* fire = SpellRegistry::Find(SpellId::Fireball);
    const auto* ice  = SpellRegistry::Find(SpellId::IceShard);
    const auto* bolt = SpellRegistry::Find(SpellId::LightningBolt);
    Check(fire && fire->castImplemented, "Fireball remains playable");
    Check(ice && !ice->castImplemented, "Ice Shard remains prototype-only");
    Check(bolt && !bolt->castImplemented, "Lightning Bolt remains prototype-only");
    Check(ice->intendedStatus == SpellStatus::Chilled, "Frost intent");
    Check(bolt->intendedStatus == SpellStatus::Shocked, "Lightning intent");
    Check(SpellRegistry::CanUseSupport(SpellId::LightningBolt,
            Tag(SpellTag::ChainEligible)), "Future chain support eligibility");
    Check(!SpellRegistry::CanUseSupport(SpellId::Fireball,
            Tag(SpellTag::ChainEligible)), "Fireball not chain-eligible by default");
    Check(!SpellRegistry::CanUseSupport(SpellId::Fireball,
            Tag(SpellTag::Projectile), Tag(SpellTag::Area)),
          "Forbidden tag restrictions");

    Spellbook book;
    Check(book.Learn(SpellId::Firebolt), "Original Firebolt alias learns Fireball");
    Check(book.Knows(SpellId::Fireball), "Alias points to same learned state");
    Check(book.CanCast(SpellId::Fireball), "Known playable spell can cast");
    Check(!book.Learn(SpellId::Fireball), "No duplicate learn");
    Check(book.Learn(SpellId::IceShard), "Can track learned prototype");
    Check(book.Knows(SpellId::IceShard), "Prototype recorded in spellbook");
    Check(!book.CanCast(SpellId::IceShard), "Prototype cannot cast");
    Check(book.Learn(SpellId::LightningBolt), "Can track second prototype");
    Check(!book.CanCast(SpellId::LightningBolt), "Lightning not castable yet");
    Check(!book.Learn(static_cast<SpellId>(99)), "Reject bad spell IDs");
    Check(book.LearnedCount() == 3, "Learned count across elements");
    book.Clear();
    Check(book.LearnedCount() == 0, "Clear learned state");

    // Fireball's existing runtime now uses registry values (one source of truth).
    using Fireball = FireballSpellController;
    Check(Fireball::ManaCost == fire->stats.manaCost, "Mana cost from registry");
    Check(Near(Fireball::Speed, fire->stats.travelSpeed), "Speed from registry");
    Check(Near(Fireball::MaxDistance, fire->stats.maxRange), "Range from registry");
    Check(Near(Fireball::MaxBlastRadius, fire->stats.blastRadius), "Blast from registry");
    Check(Near(Fireball::CooldownSeconds, fire->stats.cooldownSeconds),
          "Cooldown from registry");

    auto& runtime = Fireball::Session();
    runtime.Reset();
    Check(!runtime.Cast({100, 100}, Fireball::Direction::Right, false),
          "Unlearned cast must fail");
    Check(runtime.Cast({100, 100}, Fireball::Direction::Right, true),
          "Existing Fireball cast succeeds");
    Check(runtime.Mana() == 80, "Casting deducts 20 mana");
    const auto open = [](const Fireball::Rect&) { return false; };
    for (int i = 0; i < 30 && runtime.CurrentPhase() == Fireball::Phase::Traveling; ++i)
        runtime.Update(0.1f, open);
    Check(runtime.CurrentPhase() == Fireball::Phase::Exploding,
          "Projectile becomes blast at range limit");
    Check(Near(runtime.DistanceTraveled(), 320.0f), "Existing 320-unit travel");
    runtime.Update(0.42f, open);
    runtime.Update(0.42f, open); // Frame delta clamped to 0.2s; 3 frames to fade.
    runtime.Update(0.42f, open);
    Check(!runtime.Active(), "Blast expires");

    runtime.Reset();
    Check(runtime.Cast({100,100}, Fireball::Direction::Right, true), "Second cast");
    runtime.Update(0.2f, [](const Fireball::Rect& r) {
        return r.x + r.w >= 177.0f;
    });
    Check(runtime.CurrentPhase() == Fireball::Phase::Exploding,
          "Solid collision triggers early blast");
    Check(runtime.DistanceTraveled() < 320.0f, "Collision before full range");

    ItemBag bag;
    Check(bag.Add(CatalogItemId::ManaPotion, 1), "Mana potion in bag");
    Check(runtime.UseManaPotion(bag), "Mana potion restores mana");
    Check(bag.Count(CatalogItemId::ManaPotion) == 0, "Mana potion deducted");

    std::cout << "Phase16ASpellRegistryTests: " << checks << " checks passed\n";
    return 0;
}
