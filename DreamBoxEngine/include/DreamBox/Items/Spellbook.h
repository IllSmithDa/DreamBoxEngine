#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Spells are learned abilities, NOT stackable physical inventory items.
    // This is a separate future-facing model; no spell effects are wired yet.
    enum class SpellId : unsigned char { Firebolt, HealingLight, Count };

    struct SpellDefinition
    {
        SpellId id;
        std::string_view key;
        std::string_view name;
        std::string_view description;
    };

    class Spellbook final
    {
    public:
        inline static constexpr std::array<SpellDefinition, 2> Catalog{{
            {SpellId::Firebolt, "firebolt", "FIREBOLT", "Future ranged fire attack"},
            {SpellId::HealingLight, "healing_light", "HEALING LIGHT", "Future healing ability"}
        }};

        bool Learn(SpellId id)
        {
            const auto n = static_cast<std::size_t>(id);
            if (n >= Catalog.size() || m_learned[n]) return false;
            m_learned[n] = true;
            return true;
        }
        bool Knows(SpellId id) const
        {
            const auto n = static_cast<std::size_t>(id);
            return n < Catalog.size() && m_learned[n];
        }
        void Clear() { m_learned.fill(false); }
        int LearnedCount() const
        {
            int n = 0;
            for (bool learned : m_learned) if (learned) ++n;
            return n;
        }
    private:
        std::array<bool, 2> m_learned{};
    };
}
