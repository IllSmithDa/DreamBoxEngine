#pragma once

#include "DreamBox/Spells/SpellRegistry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace DreamBox
{
    // Phase 16C exploration catalog. These are design previews, NOT learned
    // spells, cast implementations, damage calculations, or save-file IDs.
    // SpellId::Count means the concept cannot be bound/cast yet.
    // Fireball, Ice Shard and Lightning Bolt link to existing castable IDs.
    struct SpellConcept
    {
        SpellElement element;
        int tier; // 1..10 within this element
        std::string_view name;
        std::string_view form;
        std::string_view description;
        std::string_view signature; // future mechanic; does not run yet
        int powerIndex;             // illustrative comparison, not damage
        int reachUnits;             // max cast/reach extent (not always projectile travel)
        int areaRadiusUnits;        // indicative effect coverage, even for non-circles
        float effectSeconds;        // indicative effect lifetime, not cooldown
        int manaCost;               // illustrative for unimplemented tiers
        SpellId playableId;         // Count for concept-only spells
    };

    class SpellConceptCatalog final
    {
    public:
        static constexpr int TiersPerElement = 10;
        static constexpr int ElementCount = 3;
        static constexpr int TotalConcepts = TiersPerElement * ElementCount;
        inline static constexpr std::array<SpellElement, 3> Elements{
            SpellElement::Fire, SpellElement::Frost, SpellElement::Lightning
        };

        // Numbers deliberately scale upward tier-by-tier for visual design
        // comparison. Do NOT feed them into casting or combat yet.
        // Starter rows read the real registry values to avoid drifting.
        inline static constexpr std::array<SpellConcept, TotalConcepts> Catalog{{
            // FIRE
            {SpellElement::Fire,1,"Fireball","Projectile + Blast",
             "Explodes at the end of its flight","Burn on impact (planned)",10,
             static_cast<int>(SpellRegistry::Fireball().stats.maxRange),
             static_cast<int>(SpellRegistry::Fireball().stats.blastRadius),
             SpellRegistry::Fireball().stats.blastDuration,
             SpellRegistry::Fireball().stats.manaCost,SpellId::Fireball},
            {SpellElement::Fire,2,"Ember Javelin","Piercing Line",
             "A hot spear cuts through a line","Flame trail",20,352,62,0.8f,27,SpellId::Count},
            {SpellElement::Fire,3,"Flame Wave","Cone",
             "A broad rushing wall of flame","Push and ignite (status planned)",30,384,74,1.2f,35,SpellId::FlameWave},
            {SpellElement::Fire,4,"Cinderfall","Targeted Area",
             "An ember shower sweeps the ground","Repeated impact bursts",40,416,88,1.8f,44,SpellId::Cinderfall},
            {SpellElement::Fire,5,"Inferno Wall","Persistent Barrier",
             "A long wall of burning ground","Zone denial",50,448,104,2.5f,55,SpellId::InfernoWall},
            {SpellElement::Fire,6,"Phoenix Rush","Dash + Trail",
             "Dash forward in blazing wings","Rebirth pulse",60,480,122,3.2f,66,SpellId::Count},
            {SpellElement::Fire,7,"Magma Eruption","Ground Bursts",
             "Molten vents erupt in succession","Lava pools",70,512,144,4.2f,78,SpellId::Count},
            {SpellElement::Fire,8,"Solar Flare","Nova + Blind",
             "Blinding heat floods a wide area","Flash and scorch",80,544,166,5.5f,92,SpellId::Count},
            {SpellElement::Fire,9,"Cataclysm","Roaming Storm",
             "Multiple firestorms sweep the field","Moving hazards",90,576,192,7.0f,108,SpellId::Count},
            {SpellElement::Fire,10,"Sunfall","Meteor + Inferno",
             "A falling sun ignites the battlefield","Massive lingering blaze",100,640,224,10.0f,130,SpellId::Count},

            // FROST
            {SpellElement::Frost,1,"Ice Shard","Projectile + Shatter",
             "A quick ice spike breaks on impact","Chill on hit (planned)",10,
             static_cast<int>(SpellRegistry::Find(SpellId::IceShard)->stats.maxRange),
             static_cast<int>(SpellRegistry::Find(SpellId::IceShard)->stats.blastRadius),
             SpellRegistry::Find(SpellId::IceShard)->stats.blastDuration,
             SpellRegistry::Find(SpellId::IceShard)->stats.manaCost,SpellId::IceShard},
            {SpellElement::Frost,2,"Frost Needle","Twin Projectiles",
             "Twin needles fan out and splinter","Stacking chill",20,320,32,0.65f,22,SpellId::Count},
            {SpellElement::Frost,3,"Glacial Spear","Piercing Line",
             "A heavy ice lance pierces targets","Shatter fragments",30,360,46,1.2f,30,SpellId::Count},
            {SpellElement::Frost,4,"Frost Nova","Expanding Nova",
             "An icy ring expands from the caster","Area slow (status planned)",40,392,66,1.8f,39,SpellId::FrostNova},
            {SpellElement::Frost,5,"Ice Barrage","Projectile Barrage",
             "Blades rain repeatedly on a zone","Repeated chill",50,424,84,2.6f,50,SpellId::IceBarrage},
            {SpellElement::Frost,6,"Crystal Prison","Targeted Field",
             "A crystal cage traps a target zone","Temporary bind",60,456,108,3.6f,62,SpellId::CrystalPrison},
            {SpellElement::Frost,7,"Blizzard","Persistent Storm",
             "Snow and blades cover a battlefield","Layered freeze",70,488,132,4.8f,75,SpellId::Count},
            {SpellElement::Frost,8,"Glacier Rampart","Barrier + Spikes",
             "A colossal ice ridge blocks movement","Shattering wall",80,520,160,6.2f,90,SpellId::Count},
            {SpellElement::Frost,9,"Absolute Zero","Time-Locked Field",
             "A deep freeze immobilizes a wide zone","Mass freeze",90,552,194,8.0f,110,SpellId::Count},
            {SpellElement::Frost,10,"Eternal Winter","World-Scale Storm",
             "A vast winter storm persists on the map","Moving permafrost",100,640,230,12.0f,135,SpellId::Count},

            // LIGHTNING
            {SpellElement::Lightning,1,"Lightning Bolt","Projectile + Spark",
             "A fast electric bolt sparks on impact","Shock on hit (planned)",10,
             static_cast<int>(SpellRegistry::Find(SpellId::LightningBolt)->stats.maxRange),
             static_cast<int>(SpellRegistry::Find(SpellId::LightningBolt)->stats.blastRadius),
             SpellRegistry::Find(SpellId::LightningBolt)->stats.blastDuration,
             SpellRegistry::Find(SpellId::LightningBolt)->stats.manaCost,SpellId::LightningBolt},
            {SpellElement::Lightning,2,"Spark Lance","Rapid Projectile",
             "Charged bolts streak across the map","Repeat strike",20,400,28,0.5f,30,SpellId::Count},
            {SpellElement::Lightning,3,"Arc Lash","Sweeping Arc",
             "An arc lashes across multiple foes","Short jump (status planned)",30,440,42,0.8f,38,SpellId::ArcLash},
            {SpellElement::Lightning,4,"Forked Storm","Branching Line",
             "A bolt forks into several paths","Multi-target fork",40,480,60,1.3f,47,SpellId::Count},
            {SpellElement::Lightning,5,"Thunderburst","Impact Nova",
             "A thunderclap expands on impact","Staggering shockwave",50,520,82,1.9f,57,SpellId::Thunderburst},
            {SpellElement::Lightning,6,"Chain Surge","Chaining Burst",
             "A surge leaps repeatedly between foes","Long chain",60,560,108,2.7f,69,SpellId::ChainSurge},
            {SpellElement::Lightning,7,"Storm Cage","Persistent Field",
             "An electric cage pulses over a zone","Repeated discharges",70,600,136,3.7f,82,SpellId::Count},
            {SpellElement::Lightning,8,"Tempest Crown","Orbiting Storm",
             "Lightning orbs orbit and strike nearby","Automatic strikes",80,640,168,5.0f,98,SpellId::Count},
            {SpellElement::Lightning,9,"Skybreaker","Sky Strike",
             "Giant bolts crash into marked ground","Delayed thunder pillars",90,704,198,7.0f,118,SpellId::Count},
            {SpellElement::Lightning,10,"Worldstorm","Map-Wide Tempest",
             "A raging storm tears across the map","Self-spreading chain storm",100,768,240,10.0f,145,SpellId::Count}
        }};

        static constexpr const SpellConcept* At(SpellElement element,
                                                int row) noexcept
        {
            if (row < 0 || row >= TiersPerElement) return nullptr;
            for (const auto& entry : Catalog)
                if (entry.element == element && entry.tier == row + 1)
                    return &entry;
            return nullptr;
        }

        static constexpr bool Valid() noexcept
        {
            if (Catalog.size() != TotalConcepts) return false;
            for (int e = 0; e < ElementCount; ++e)
            {
                for (int i = 0; i < TiersPerElement; ++i)
                {
                    const auto* x = At(Elements[e], i);
                    if (!x || x->tier != i + 1 || x->name.empty() ||
                        x->form.empty() || x->description.empty() ||
                        x->signature.empty() || x->powerIndex != (i + 1) * 10 ||
                        x->manaCost <= 0 || x->reachUnits <= 0 ||
                        x->areaRadiusUnits <= 0 || x->effectSeconds <= 0)
                        return false;
                    if (i > 0)
                    {
                        const auto* prior = At(Elements[e],i - 1);
                        if (!prior || x->reachUnits <= prior->reachUnits ||
                            x->areaRadiusUnits <= prior->areaRadiusUnits ||
                            x->effectSeconds <= prior->effectSeconds ||
                            x->manaCost <= prior->manaCost)
                            return false;
                        // Only the six explicitly implemented concepts are
                        // bindable above tier one. All other rows are previews.
                        const SpellId expected =
                            e == 0 && i == 2 ? SpellId::FlameWave :
                            e == 0 && i == 3 ? SpellId::Cinderfall :
                            e == 0 && i == 4 ? SpellId::InfernoWall :
                            e == 1 && i == 3 ? SpellId::FrostNova :
                            e == 1 && i == 4 ? SpellId::IceBarrage :
                            e == 1 && i == 5 ? SpellId::CrystalPrison :
                            e == 2 && i == 2 ? SpellId::ArcLash :
                            e == 2 && i == 4 ? SpellId::Thunderburst :
                            e == 2 && i == 5 ? SpellId::ChainSurge :
                            SpellId::Count;
                        if (x->playableId != expected) return false;
                    }
                    else
                    {
                        const SpellId starter = e == 0 ? SpellId::Fireball :
                            e == 1 ? SpellId::IceShard : SpellId::LightningBolt;
                        if (x->playableId != starter) return false;
                    }
                }
            }
            return true;
        }
    };
    static_assert(SpellConceptCatalog::Valid(), "Invalid spell concept tiers");
}
