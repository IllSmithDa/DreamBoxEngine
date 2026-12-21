#pragma once

#include "DreamBox/Spells/SpellDefinition.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Header-only, constexpr data registry. The array index matches the
    // persistent SpellId numeric value; old saves and Firebolt alias survive.
    class SpellRegistry final
    {
    public:
        inline static constexpr std::array<SpellDefinition, 13> Catalog{{
            {
                SpellId::Fireball, "fireball", "FIREBALL",
                "F: launches fire, traveling eight tiles before a fiery blast",
                SpellElement::Fire, SpellForm::Projectile,
                SpellTag::Projectile | SpellTag::Area | SpellTag::Impact |
                    SpellTag::Damage | SpellTag::Elemental,
                SpellStatus::Burning,
                {20, 0.26f, 360.0f, 320.0f, 8.0f, 56.0f, 0.42f, 0.0f},
                true
            },
            {
                SpellId::HealingLight, "healing_light", "HEALING LIGHT",
                "A future healing spell",
                SpellElement::None, SpellForm::Self,
                Tag(SpellTag::Healing), SpellStatus::None,
                {15, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
                false
            },
            {
                SpellId::IceShard, "ice_shard", "ICE SHARD",
                "Fast frost shard; briefly shatters at impact",
                SpellElement::Frost, SpellForm::Projectile,
                SpellTag::Projectile | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChillEligible,
                SpellStatus::Chilled,
                {15, 0.22f, 420.0f, 280.0f, 6.0f, 22.0f, 0.28f, 0.0f},
                true
            },
            {
                SpellId::LightningBolt, "lightning_bolt", "LIGHTNING BOLT",
                "Fast electric bolt with an impact spark",
                SpellElement::Lightning, SpellForm::Projectile,
                SpellTag::Projectile | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChainEligible,
                SpellStatus::Shocked,
                {24, 0.30f, 600.0f, 360.0f, 6.0f, 16.0f, 0.19f, 0.0f},
                true
            },
            // Phase 17E experimental shapes: distinct area/cast controllers.
            {
                SpellId::FlameWave, "flame_wave", "FLAME WAVE",
                "A broad wave of fire sweeps forward in a cone",
                SpellElement::Fire, SpellForm::Cone,
                SpellTag::Area | SpellTag::Damage | SpellTag::Elemental,
                SpellStatus::Burning,
                {35, 0.65f, 0.0f, 384.0f, 0.0f, 74.0f, 1.20f, 40.0f},
                true
            },
            {
                SpellId::FrostNova, "frost_nova", "FROST NOVA",
                "An expanding ring of cold around the caster",
                SpellElement::Frost, SpellForm::Nova,
                SpellTag::Area | SpellTag::Damage | SpellTag::Elemental |
                    SpellTag::ChillEligible,
                SpellStatus::Chilled,
                {39, 1.10f, 0.0f, 392.0f, 0.0f, 66.0f, 1.80f, 26.0f},
                true
            },
            {
                SpellId::ArcLash, "arc_lash", "ARC LASH",
                "A jagged electric sweep along the aimed line",
                SpellElement::Lightning, SpellForm::Beam,
                SpellTag::Area | SpellTag::Damage | SpellTag::Elemental |
                    SpellTag::ChainEligible,
                SpellStatus::Shocked,
                {38, 0.52f, 0.0f, 440.0f, 0.0f, 42.0f, 0.80f, 32.0f},
                true
            },
            // Phase 17F: timed ground-area experiments; all three are
            // target-position effects driven by the same shared MP pool.
            {
                SpellId::Cinderfall, "cinderfall", "CINDERFALL",
                "Target an area for four consecutive burning impacts",
                SpellElement::Fire, SpellForm::GroundArea,
                SpellTag::Area | SpellTag::Impact | SpellTag::Persistent |
                    SpellTag::Damage | SpellTag::Elemental,
                SpellStatus::Burning,
                {44, 0.90f, 0.0f, 416.0f, 0.0f, 88.0f, 1.80f, 27.0f},
                true
            },
            {
                SpellId::IceBarrage, "ice_barrage", "ICE BARRAGE",
                "Rain five icy volleys over a targeted area",
                SpellElement::Frost, SpellForm::GroundArea,
                SpellTag::Area | SpellTag::Impact | SpellTag::Persistent |
                    SpellTag::Damage | SpellTag::Elemental | SpellTag::ChillEligible,
                SpellStatus::Chilled,
                {50, 0.90f, 0.0f, 424.0f, 0.0f, 84.0f, 2.60f, 19.0f},
                true
            },
            {
                SpellId::Thunderburst, "thunderburst", "THUNDERBURST",
                "Three concentric thunder shockwaves expand at the target",
                SpellElement::Lightning, SpellForm::Nova,
                SpellTag::Area | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental,
                SpellStatus::Shocked,
                {57, 1.10f, 0.0f, 520.0f, 0.0f, 82.0f, 1.90f, 45.0f},
                true
            },
            // Phase 17G: persistent zone, crowd control, and chaining.
            {
                SpellId::InfernoWall, "inferno_wall", "INFERNO WALL",
                "A burning line at the aimed position, dealing damage in waves",
                SpellElement::Fire, SpellForm::Barrier,
                SpellTag::Area | SpellTag::Persistent | SpellTag::Damage |
                    SpellTag::Elemental,
                SpellStatus::Burning,
                {55, 1.25f, 0.0f, 448.0f, 0.0f, 104.0f, 2.50f, 30.0f},
                true
            },
            {
                SpellId::CrystalPrison, "crystal_prison", "CRYSTAL PRISON",
                "A circular crystal trap immobilizes Slimes temporarily",
                SpellElement::Frost, SpellForm::GroundArea,
                SpellTag::Area | SpellTag::Persistent | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChillEligible,
                SpellStatus::Chilled,
                {62, 1.40f, 0.0f, 456.0f, 0.0f, 108.0f, 3.60f, 48.0f},
                true
            },
            {
                SpellId::ChainSurge, "chain_surge", "CHAIN SURGE",
                "A powerful bolt leaps between up to four nearby Slimes",
                SpellElement::Lightning, SpellForm::Beam,
                SpellTag::Area | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChainEligible,
                SpellStatus::Shocked,
                {69, 1.35f, 0.0f, 560.0f, 0.0f, 108.0f, 2.70f, 48.0f},
                true
            }
        }};

        static constexpr const SpellDefinition* Find(SpellId id) noexcept
        {
            const auto n = static_cast<std::size_t>(id);
            return n < Catalog.size() && Catalog[n].id == id
                ? &Catalog[n] : nullptr;
        }

        static constexpr const SpellDefinition* FindByKey(
            std::string_view key) noexcept
        {
            for (const auto& spell : Catalog)
                if (spell.key == key) return &spell;
            return nullptr;
        }

        static constexpr const SpellDefinition& Fireball() noexcept
        {
            return Catalog[0];
        }

        static constexpr std::size_t CountFor(SpellElement element) noexcept
        {
            std::size_t count = 0;
            for (const auto& def : Catalog)
                if (def.element == element) ++count;
            return count;
        }

        static constexpr bool CanUseSupport(
            SpellId id, SpellTagMask requiredTags,
            SpellTagMask forbiddenTags = 0) noexcept
        {
            const auto* def = Find(id);
            return def && HasAllTags(def->tags, requiredTags) &&
                !HasAnyTags(def->tags, forbiddenTags);
        }

        static constexpr bool Valid() noexcept
        {
            if (Catalog.size() != static_cast<std::size_t>(SpellId::Count))
                return false;
            for (std::size_t i = 0; i < Catalog.size(); ++i)
            {
                const auto& spell = Catalog[i];
                if (static_cast<std::size_t>(spell.id) != i ||
                    spell.key.empty() || spell.name.empty() ||
                    spell.stats.manaCost < 0 || spell.stats.cooldownSeconds < 0)
                    return false;
                if (spell.castImplemented && spell.stats.manaCost <= 0)
                    return false;
                if (spell.form == SpellForm::Projectile &&
                    !HasTag(spell.tags, SpellTag::Projectile))
                    return false;
                for (std::size_t j = i + 1; j < Catalog.size(); ++j)
                    if (spell.key == Catalog[j].key) return false;
            }
            return true;
        }
    };

    static_assert(SpellRegistry::Valid(), "Invalid spell registry or ID mapping");
}
