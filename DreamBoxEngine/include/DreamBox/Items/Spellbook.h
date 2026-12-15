#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace DreamBox
{
    // Learned abilities are not physical inventory items.
    // Firebolt is retained as a source-compatible alias for older code.
    enum class SpellId : unsigned char
    {
        Fireball = 0,
        Firebolt = Fireball,
        HealingLight = 1,
        Count = 2
    };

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
            {SpellId::Fireball, "fireball", "FIREBALL",
                "F: launches fire, traveling eight tiles before a fiery blast"},
            {SpellId::HealingLight, "healing_light", "HEALING LIGHT",
                "A future healing spell"}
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
            int result = 0;
            for (bool learned : m_learned) if (learned) ++result;
            return result;
        }
    private:
        std::array<bool, 2> m_learned{};
    };
}
