#pragma once

#include "DreamBox/Spells/SpellRegistry.h"
#include <array>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Skill categories are independent of element. Future melee, ranged and
    // hybrid abilities can share hotbars and support modifiers.
    enum class SkillCategory { Magic, Melee, Ranged };
    enum class SkillId { Fireball, IceShard, LightningBolt, SwordSlash, BowShot };

    struct SkillDefinition
    {
        SkillId id;
        SkillCategory category;
        std::string_view name;
        std::string_view description;
        SpellId spellId;  // Only meaningful when category == Magic.
        bool implemented;
        std::string_view binding;
    };

    class SkillRegistry final
    {
    public:
        inline static constexpr std::array<SkillDefinition, 5> Catalog{{
            {SkillId::Fireball,SkillCategory::Magic,"FIREBALL",
             "Exploding fire projectile",SpellId::Fireball,true,"F"},
            {SkillId::IceShard,SkillCategory::Magic,"ICE SHARD",
             "Fast frost shard and shatter",SpellId::IceShard,true,"F"},
            {SkillId::LightningBolt,SkillCategory::Magic,"LIGHTNING BOLT",
             "Rapid electric projectile",SpellId::LightningBolt,true,"F"},
            {SkillId::SwordSlash,SkillCategory::Melee,"SWORD SLASH",
             "Swing an equipped Iron Sword",SpellId::Count,true,"SPACE"},
            {SkillId::BowShot,SkillCategory::Ranged,"BOW SHOT",
             "Planned for ranged weapons",SpellId::Count,false,"--"}
        }};
        static constexpr int Count(SkillCategory category) noexcept
        {
            int result=0;
            for (const auto& skill : Catalog)
                if (skill.category == category) ++result;
            return result;
        }
        static constexpr const SkillDefinition* At(SkillCategory category,
                                                   int row) noexcept
        {
            if (row < 0) return nullptr;
            for (const auto& skill : Catalog)
            {
                if (skill.category != category) continue;
                if (row-- == 0) return &skill;
            }
            return nullptr;
        }
    };
}
