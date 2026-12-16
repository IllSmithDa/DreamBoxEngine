#pragma once
#include "DreamBox/Spells/SpellRegistry.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    enum class SpellSupportId : unsigned char
    {
        GreaterBlast, FasterProjectiles, MultipleProjectiles, Count
    };

    struct SpellSupportDefinition
    {
        SpellSupportId id;
        std::string_view name;
        std::string_view description;
        SpellTagMask required;
        float manaMultiplier;
    };

    class SpellSupportRegistry final
    {
    public:
        inline static constexpr std::array<SpellSupportDefinition,3> Catalog{{
            {SpellSupportId::GreaterBlast,"GREATER BLAST","Impact radius +45%", Tag(SpellTag::Area),1.30f},
            {SpellSupportId::FasterProjectiles,"FASTER PROJECTILES","Projectile speed +35%",Tag(SpellTag::Projectile),1.20f},
            {SpellSupportId::MultipleProjectiles,"MULTIPLE PROJECTILES","Three shots in a fan",Tag(SpellTag::Projectile),1.50f}
        }};
        static constexpr const SpellSupportDefinition* Find(SpellSupportId id) noexcept
        {
            const auto i=static_cast<std::size_t>(id);
            return i<Catalog.size() ? &Catalog[i] : nullptr;
        }
        static constexpr bool Compatible(SpellId spell,SpellSupportId support) noexcept
        {
            const auto* s=Find(support);
            const auto* def=SpellRegistry::Find(spell);
            return s && def && def->castImplemented &&
                SpellRegistry::CanUseSupport(spell,s->required);
        }
    };

    struct ResolvedSpell
    {
        SpellStats stats{};
        int projectileCount=1;
        float spreadRadians=0.0f;
    };

    // Session-only starter system; every learned spell has its own two slots.
    // No persistent save format is changed in this phase.
    class SpellSupportLoadout final
    {
    public:
        static constexpr int Slots=2;
        static SpellSupportLoadout& Session() { static SpellSupportLoadout result;return result; }
        void Reset() noexcept
        {
            for(auto& row:m_slots)row.fill(SpellSupportId::Count);
        }
        bool Equipped(SpellId spell,SpellSupportId support) const noexcept
        {
            const auto i=static_cast<std::size_t>(spell);
            if(i>=m_slots.size())return false;
            for(const auto s:m_slots[i])if(s==support)return true;
            return false;
        }
        int UsedSlots(SpellId spell) const noexcept
        {
            const auto i=static_cast<std::size_t>(spell);
            if(i>=m_slots.size())return 0;
            int count=0;for(const auto id:m_slots[i])if(id!=SpellSupportId::Count)++count;
            return count;
        }
        bool Toggle(SpellId spell,SpellSupportId support) noexcept
        {
            if(!SpellSupportRegistry::Compatible(spell,support))return false;
            auto& row=m_slots[static_cast<std::size_t>(spell)];
            for(auto& cell:row)if(cell==support){cell=SpellSupportId::Count;return true;}
            for(auto& cell:row)if(cell==SpellSupportId::Count){cell=support;return true;}
            return false;
        }
        ResolvedSpell Resolve(SpellId spell) const noexcept
        {
            ResolvedSpell resolved{};
            const auto* def=SpellRegistry::Find(spell);
            if(!def)return resolved;
            resolved.stats=def->stats;
            float costMultiplier=1.0f;
            for(const auto& entry:SpellSupportRegistry::Catalog)
            {
                if(!Equipped(spell,entry.id))continue;
                costMultiplier *=entry.manaMultiplier;
                switch(entry.id)
                {
                    case SpellSupportId::GreaterBlast:resolved.stats.blastRadius*=1.45f;break;
                    case SpellSupportId::FasterProjectiles:resolved.stats.travelSpeed*=1.35f;break;
                    case SpellSupportId::MultipleProjectiles:
                        resolved.projectileCount=3;
                        resolved.spreadRadians=0.20f;
                        break;
                    default:break;
                }
            }
            resolved.stats.manaCost=static_cast<int>(std::ceil(
                static_cast<float>(def->stats.manaCost)*costMultiplier-0.00001f));
            return resolved;
        }
    private:
        std::array<std::array<SpellSupportId,Slots>,static_cast<std::size_t>(SpellId::Count)> m_slots=[] {
            std::array<std::array<SpellSupportId,Slots>,static_cast<std::size_t>(SpellId::Count)> s{};
            for(auto& row:s)row.fill(SpellSupportId::Count);
            return s;
        }();
    };
}
