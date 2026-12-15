#pragma once

#include <algorithm>
#include <cmath>

#include "DreamBox/Items/ItemBag.h"
#include "DreamBox/Spells/SpellRegistry.h"

namespace DreamBox
{
    // Simulation and mana model: no SDL dependencies. The renderer is kept
    // separate, so this class is straightforward to test without a window.
    class FireballSpellController final
    {
    public:
        struct Point { float x = 0.0f; float y = 0.0f; };
        struct Rect { float x = 0.0f; float y = 0.0f; float w = 0.0f; float h = 0.0f; };
        enum class Direction { Down, Up, Left, Right };
        enum class Phase { Idle, Traveling, Exploding };

        static constexpr int MaxMana = 100;
        static constexpr int ManaCost = SpellRegistry::Fireball().stats.manaCost;
        static constexpr int ManaPotionRestore = 45;
        static constexpr float ManaRegenPerSecond = 4.0f;
        static constexpr float Speed = SpellRegistry::Fireball().stats.travelSpeed;
        static constexpr float MaxDistance = SpellRegistry::Fireball().stats.maxRange;
        static constexpr float ProjectileRadius = SpellRegistry::Fireball().stats.projectileRadius;
        static constexpr float BlastDuration = SpellRegistry::Fireball().stats.blastDuration;
        static constexpr float MaxBlastRadius = SpellRegistry::Fireball().stats.blastRadius;
        static constexpr float CooldownSeconds = SpellRegistry::Fireball().stats.cooldownSeconds;
        static constexpr float MuzzleOffset = 26.0f;

        static FireballSpellController& Session()
        {
            static FireballSpellController state;
            return state;
        }

        void Reset()
        {
            m_phase = Phase::Idle;
            m_position = {};
            m_direction = {};
            m_traveled = 0.0f;
            m_blastElapsed = 0.0f;
            m_cooldown = 0.0f;
            m_mana = static_cast<float>(MaxMana);
        }

        int Mana() const
        {
            return std::clamp(static_cast<int>(m_mana + 0.001f), 0, MaxMana);
        }
        Phase CurrentPhase() const { return m_phase; }
        Point Position() const { return m_position; }
        Point Heading() const { return m_direction; }
        float DistanceTraveled() const { return m_traveled; }
        bool Active() const { return m_phase != Phase::Idle; }
        float Cooldown() const { return m_cooldown; }
        float BlastProgress() const
        {
            return std::clamp(m_blastElapsed / BlastDuration, 0.0f, 1.0f);
        }
        float BlastRadius() const
        {
            // Fast initial expansion with a softer finish.
            const float p = BlastProgress();
            const float eased = 1.0f - (1.0f - p) * (1.0f - p);
            return ProjectileRadius + (MaxBlastRadius - ProjectileRadius) * eased;
        }

        // One MP/cooldown pool for the entire Magic category. Frost and
        // lightning spend through this method; Mana Potions remain shared.
        bool TrySpendMana(int cost, float cooldownSeconds)
        {
            if (cost < 0 || Active() || m_cooldown > 0.0f ||
                m_mana < static_cast<float>(cost))
                return false;
            m_mana -= static_cast<float>(cost);
            m_cooldown = std::max(0.0f, cooldownSeconds);
            return true;
        }

        bool Cast(Point playerCenter, Direction facing, bool learned)
        {
            if (!learned || !SpellRegistry::Fireball().castImplemented ||
                !TrySpendMana(ManaCost, CooldownSeconds))
                return false;

            m_direction = Unit(facing);
            m_position = {playerCenter.x + m_direction.x * MuzzleOffset,
                          playerCenter.y + m_direction.y * MuzzleOffset};
            m_traveled = 0.0f;
            m_blastElapsed = 0.0f;
            m_phase = Phase::Traveling;
            return true;
        }

        // The collision predicate receives the projectile's world-space AABB.
        // At most 5px is advanced per collision check to prevent tunneling
        // through thin walls when a frame takes longer than usual.
        template <typename Blocked>
        void Update(float deltaTime, Blocked&& blocked)
        {
            if (!(deltaTime > 0.0f)) return;
            const float dt = std::min(deltaTime, 0.20f);
            m_cooldown = std::max(0.0f, m_cooldown - dt);
            m_mana = std::min(static_cast<float>(MaxMana),
                m_mana + dt * ManaRegenPerSecond);

            if (m_phase == Phase::Exploding)
            {
                m_blastElapsed += dt;
                if (m_blastElapsed >= BlastDuration)
                {
                    m_phase = Phase::Idle;
                    m_blastElapsed = 0.0f;
                }
                return;
            }
            if (m_phase != Phase::Traveling) return;

            float remainder = std::min(Speed * dt, MaxDistance - m_traveled);
            // The emitter is already beside the player and should not be
            // rejected merely because the player sprite touches a wall.
            while (remainder > 0.00001f)
            {
                const float step = std::min(remainder, 5.0f);
                const Point next{m_position.x + m_direction.x * step,
                                 m_position.y + m_direction.y * step};
                const Rect candidate{next.x - ProjectileRadius,
                                     next.y - ProjectileRadius,
                                     ProjectileRadius * 2.0f,
                                     ProjectileRadius * 2.0f};
                if (blocked(candidate))
                {
                    BeginBlast();
                    return;
                }
                m_position = next;
                m_traveled += step;
                remainder -= step;
            }
            if (m_traveled >= MaxDistance - 0.0001f)
                BeginBlast();
        }

        bool UseManaPotion(ItemBag& bag)
        {
            if (m_mana >= static_cast<float>(MaxMana) - 0.0001f ||
                !bag.Remove(CatalogItemId::ManaPotion, 1))
                return false;
            m_mana = std::min(static_cast<float>(MaxMana),
                m_mana + ManaPotionRestore);
            return true;
        }

    private:
        Phase m_phase = Phase::Idle;
        Point m_position{};
        Point m_direction{};
        float m_traveled = 0.0f;
        float m_blastElapsed = 0.0f;
        float m_cooldown = 0.0f;
        float m_mana = static_cast<float>(MaxMana);

        void BeginBlast()
        {
            m_phase = Phase::Exploding;
            m_blastElapsed = 0.0f;
        }
        static Point Unit(Direction facing)
        {
            switch (facing)
            {
            case Direction::Down: return {0.0f, 1.0f};
            case Direction::Up: return {0.0f, -1.0f};
            case Direction::Left: return {-1.0f, 0.0f};
            case Direction::Right: return {1.0f, 0.0f};
            }
            return {0.0f, 1.0f};
        }
    };
}
