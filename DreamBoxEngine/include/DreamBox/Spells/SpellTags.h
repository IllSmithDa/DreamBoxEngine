#pragma once

#include <cstdint>

namespace DreamBox
{
    // Compatibility tags for future support modifiers (Phase 16B).
    // Flags describe what a spell does, independently of its element.
    enum class SpellTag : std::uint32_t
    {
        Projectile     = 1u << 0,
        Area           = 1u << 1,
        Beam           = 1u << 2,
        Impact         = 1u << 3,
        Damage         = 1u << 4,
        Healing        = 1u << 5,
        Elemental      = 1u << 6,
        Persistent     = 1u << 7,
        ChainEligible  = 1u << 8,
        ChillEligible  = 1u << 9
    };

    using SpellTagMask = std::uint32_t;

    constexpr SpellTagMask Tag(SpellTag tag) noexcept
    {
        return static_cast<SpellTagMask>(tag);
    }
    constexpr SpellTagMask operator|(SpellTag lhs, SpellTag rhs) noexcept
    {
        return Tag(lhs) | Tag(rhs);
    }
    constexpr SpellTagMask operator|(SpellTagMask lhs, SpellTag rhs) noexcept
    {
        return lhs | Tag(rhs);
    }
    constexpr SpellTagMask operator|(SpellTag lhs, SpellTagMask rhs) noexcept
    {
        return Tag(lhs) | rhs;
    }
    constexpr bool HasTag(SpellTagMask actual, SpellTag tag) noexcept
    {
        return (actual & Tag(tag)) != 0;
    }
    constexpr bool HasAllTags(SpellTagMask actual, SpellTagMask required) noexcept
    {
        return (actual & required) == required;
    }
    constexpr bool HasAnyTags(SpellTagMask actual, SpellTagMask requested) noexcept
    {
        return (actual & requested) != 0;
    }
}
