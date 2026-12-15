#pragma once

#include "DreamBox/Skills/SkillRegistry.h"
#include "DreamBox/Items/Spellbook.h"

namespace DreamBox
{
    // Gameplay bindings are separate from the menu's current tab/highlight.
    // This will later become a multi-slot skill bar without changing SpellId.
    class SkillSelection final
    {
    public:
        static SkillSelection& Session()
        {
            static SkillSelection selection;
            return selection;
        }
        void Reset() noexcept { m_magic = SpellId::Fireball; }
        SpellId SelectedMagic() const noexcept { return m_magic; }
        bool SelectMagic(SpellId id, const Spellbook& book) noexcept
        {
            if (!book.CanCast(id)) return false;
            m_magic = id;
            return true;
        }
    private:
        SpellId m_magic = SpellId::Fireball;
    };
}
