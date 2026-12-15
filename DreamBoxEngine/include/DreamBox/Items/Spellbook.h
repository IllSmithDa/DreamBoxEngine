#pragma once

#include "DreamBox/Spells/SpellRegistry.h"

#include <array>
#include <cstddef>

namespace DreamBox
{
    // Tracks learned spells only. Supports/upgrades and hotkey bindings will
    // be separate per-spell data in a later phase, not bag inventory stacks.
    class Spellbook final
    {
    public:
        // Preserve the public Catalog used by existing inventory/UI code.
        inline static constexpr const auto& Catalog = SpellRegistry::Catalog;

        bool Learn(SpellId id)
        {
            if (!SpellRegistry::Find(id)) return false;
            const auto n = static_cast<std::size_t>(id);
            if (m_learned[n]) return false;
            m_learned[n] = true;
            return true;
        }

        bool Knows(SpellId id) const
        {
            if (!SpellRegistry::Find(id)) return false;
            return m_learned[static_cast<std::size_t>(id)];
        }

        bool CanCast(SpellId id) const
        {
            const auto* def = SpellRegistry::Find(id);
            return def && def->castImplemented && Knows(id);
        }

        void Clear() noexcept { m_learned.fill(false); }

        int LearnedCount() const noexcept
        {
            int result = 0;
            for (bool known : m_learned) if (known) ++result;
            return result;
        }

    private:
        std::array<bool, static_cast<std::size_t>(SpellId::Count)> m_learned{};
    };
}
