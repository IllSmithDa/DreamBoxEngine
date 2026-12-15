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
        inline static constexpr std::array<SpellDefinition, 4> Catalog{{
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
                "Planned: a frost projectile that will chill targets",
                SpellElement::Frost, SpellForm::Projectile,
                SpellTag::Projectile | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChillEligible,
                SpellStatus::Chilled,
                {15, 0.22f, 420.0f, 280.0f, 6.0f, 0.0f, 0.0f, 0.0f},
                false
            },
            {
                SpellId::LightningBolt, "lightning_bolt", "LIGHTNING BOLT",
                "Planned: a fast bolt that could later chain between targets",
                SpellElement::Lightning, SpellForm::Projectile,
                SpellTag::Projectile | SpellTag::Impact | SpellTag::Damage |
                    SpellTag::Elemental | SpellTag::ChainEligible,
                SpellStatus::Shocked,
                {24, 0.30f, 600.0f, 360.0f, 6.0f, 0.0f, 0.0f, 0.0f},
                false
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
