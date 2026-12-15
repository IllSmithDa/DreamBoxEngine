#pragma once

#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Spells/SpellRegistry.h"
#include <algorithm>

namespace DreamBox
{
    // Shared frost/lightning projectile simulation. It does not damage actors
    // yet; status effects remain declarative until hostile combat is added.
    // Fireball keeps its existing, fully backwards-compatible controller.
    class ElementalProjectileController final
    {
    public:
        using Point = FireballSpellController::Point;
        using Rect = FireballSpellController::Rect;
        using Direction = FireballSpellController::Direction;
        enum class Phase { Idle, Traveling, Impact };

        static ElementalProjectileController& Session()
        {
            static ElementalProjectileController instance;
            return instance;
        }

        void Reset() noexcept
        {
            m_phase = Phase::Idle;
            m_id = SpellId::IceShard;
            m_position = {};
            m_heading = {};
            m_traveled = 0.0f;
            m_elapsed = 0.0f;
        }

        Phase CurrentPhase() const noexcept { return m_phase; }
        bool Active() const noexcept { return m_phase != Phase::Idle; }
        SpellId CurrentSpell() const noexcept { return m_id; }
        Point Position() const noexcept { return m_position; }
        Point Heading() const noexcept { return m_heading; }
        float DistanceTraveled() const noexcept { return m_traveled; }
        float Elapsed() const noexcept { return m_elapsed; }
        float ImpactProgress() const noexcept
        {
            const auto* spell = SpellRegistry::Find(m_id);
            const float duration = spell ? spell->stats.blastDuration : 0.0f;
            return duration > 0.0f
                ? std::clamp(m_elapsed / duration, 0.0f, 1.0f) : 1.0f;
        }

        bool Cast(SpellId id, Point playerCenter, Direction facing,
                  bool learned, FireballSpellController& mana)
        {
            const auto* spell = SpellRegistry::Find(id);
            if (!learned || Active() || mana.Active() || !spell ||
                !spell->castImplemented ||
                (id != SpellId::IceShard && id != SpellId::LightningBolt) ||
                spell->form != SpellForm::Projectile ||
                !mana.TrySpendMana(spell->stats.manaCost,
                                   spell->stats.cooldownSeconds))
                return false;

            m_id = id;
            m_heading = Unit(facing);
            m_position = {
                playerCenter.x + m_heading.x * FireballSpellController::MuzzleOffset,
                playerCenter.y + m_heading.y * FireballSpellController::MuzzleOffset
            };
            m_phase = Phase::Traveling;
            m_traveled = 0.0f;
            m_elapsed = 0.0f;
            return true;
        }

        // Advance in <=5px collision steps, even during long frames.
        template <typename Blocked>
        void Update(float deltaTime, Blocked&& blocked)
        {
            if (!(deltaTime > 0.0f) || !Active()) return;
            const float dt = std::min(deltaTime, 0.20f);
            const auto* spell = SpellRegistry::Find(m_id);
            if (!spell) { Reset(); return; }
            if (m_phase == Phase::Impact)
            {
                m_elapsed += dt;
                if (m_elapsed >= spell->stats.blastDuration)
                    Reset();
                return;
            }

            m_elapsed += dt;
            const auto& stats = spell->stats;
            float remaining = std::min(stats.travelSpeed * dt,
                                       stats.maxRange - m_traveled);
            while (remaining > 0.00001f)
            {
                const float step = std::min(5.0f, remaining);
                const Point next{m_position.x + m_heading.x * step,
                                 m_position.y + m_heading.y * step};
                const Rect candidate{
                    next.x - stats.projectileRadius,
                    next.y - stats.projectileRadius,
                    stats.projectileRadius * 2.0f,
                    stats.projectileRadius * 2.0f
                };
                if (blocked(candidate)) { BeginImpact(); return; }
                m_position = next;
                m_traveled += step;
                remaining -= step;
            }
            if (m_traveled >= stats.maxRange - 0.0001f)
                BeginImpact();
        }

    private:
        Phase m_phase = Phase::Idle;
        SpellId m_id = SpellId::IceShard;
        Point m_position{};
        Point m_heading{};
        float m_traveled = 0.0f;
        float m_elapsed = 0.0f;

        void BeginImpact() noexcept
        {
            m_phase = Phase::Impact;
            m_elapsed = 0.0f;
        }
        static Point Unit(Direction d) noexcept
        {
            switch (d)
            {
            case Direction::Up: return {0.0f,-1.0f};
            case Direction::Left: return {-1.0f,0.0f};
            case Direction::Right: return {1.0f,0.0f};
            case Direction::Down: default: return {0.0f,1.0f};
            }
        }
    };
}
