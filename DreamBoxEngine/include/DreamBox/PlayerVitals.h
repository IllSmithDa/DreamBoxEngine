#pragma once

#include "DreamBox/Items/ItemBag.h"
#include <algorithm>

namespace DreamBox
{
    // First iteration: session-scoped health. No enemy damage yet.
    // Damage can be simulated in Play Test with F6 for QA.
    class PlayerVitals final
    {
    public:
        static constexpr int MaxHealth = 100;
        static constexpr int PotionHeal = 35;

        static PlayerVitals& Session()
        {
            static PlayerVitals state;
            return state;
        }

        int Health() const { return m_health; }
        void Reset() { m_health = MaxHealth; }

        bool Damage(int amount)
        {
            if (amount <= 0 || m_health == 0) return false;
            m_health = std::max(0, m_health - amount);
            return true;
        }

        // Never consume when already at full HP, or if the bag is empty.
        bool UseHealthPotion(ItemBag& bag)
        {
            if (m_health >= MaxHealth || !bag.CanRemove(CatalogItemId::HealthPotion, 1))
                return false;
            if (!bag.Remove(CatalogItemId::HealthPotion, 1)) return false;
            m_health = std::min(MaxHealth, m_health + PotionHeal);
            return true;
        }

    private:
        int m_health = MaxHealth;
    };
}
