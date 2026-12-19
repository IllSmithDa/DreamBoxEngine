#pragma once

#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Spells/SpellSupports.h"
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // First three non-projectile spell experiments: a forward cone, a self
    // nova, and a swept electric arc. Pure C++ game logic; no SDL dependency.
    // Collision clipping is supplied by the world at cast time for line
    // effects. The controller never owns enemies, player input, or mana.
    class ConceptAreaSpellController final
    {
    public:
        using Point = FireballSpellController::Point;
        enum class Shape { None, Cone, Nova, Arc };

        static ConceptAreaSpellController& Session()
        {
            static ConceptAreaSpellController instance;
            return instance;
        }

        static constexpr bool Supports(SpellId id) noexcept
        {
            return id == SpellId::FlameWave || id == SpellId::FrostNova ||
                   id == SpellId::ArcLash;
        }

        void Reset() noexcept
        {
            m_shape = Shape::None;
            m_id = SpellId::Count;
            m_elapsed = 0.0f;
            m_lifetime = 0.0f;
            m_limit = 0.0f;
            m_stats = {};
            m_center = {};
            m_aim = {0.0f, 1.0f};
        }

        bool Cast(SpellId id, Point center, Point aim, bool learned,
                  const ResolvedSpell& resolved,
                  FireballSpellController& mana,
                  float worldReachLimit = 100000.0f)
        {
            if (!Supports(id) || !learned || Active()) return false;
            const auto* def = SpellRegistry::Find(id);
            if (!def || !def->castImplemented) return false;
            const float magnitude = std::sqrt(aim.x * aim.x + aim.y * aim.y);
            if (!std::isfinite(magnitude) || magnitude < 0.0001f ||
                !std::isfinite(worldReachLimit)) return false;
            // All spells, including experiments, use the existing MP pool.
            if (!mana.TrySpendMana(resolved.stats.manaCost,
                                   resolved.stats.cooldownSeconds)) return false;
            m_id = id;
            m_shape = id == SpellId::FlameWave ? Shape::Cone :
                      id == SpellId::FrostNova ? Shape::Nova : Shape::Arc;
            m_center = center;
            m_aim = {aim.x / magnitude, aim.y / magnitude};
            m_stats = resolved.stats;
            m_elapsed = 0.0f;
            m_lifetime = std::max(0.05f, m_stats.blastDuration);
            m_limit = m_shape == Shape::Nova ? m_stats.blastRadius :
                std::max(0.0f, std::min(m_stats.maxRange, worldReachLimit));
            return true;
        }

        void Update(float dt) noexcept
        {
            if (!Active() || !(dt > 0.0f)) return;
            m_elapsed += std::min(dt, 0.20f);
            if (m_elapsed >= m_lifetime) m_shape = Shape::None;
        }

        bool Active() const noexcept { return m_shape != Shape::None; }
        Shape CurrentShape() const noexcept { return m_shape; }
        SpellId CurrentSpell() const noexcept { return m_id; }
        Point Center() const noexcept { return m_center; }
        Point Direction() const noexcept { return m_aim; }
        float Elapsed() const noexcept { return m_elapsed; }
        float Duration() const noexcept { return m_lifetime; }
        float Limit() const noexcept { return m_limit; }
        float Width() const noexcept { return m_stats.blastRadius; }
        float Progress() const noexcept
        {
            return m_lifetime > 0.0f ?
                std::clamp(m_elapsed / m_lifetime, 0.0f, 1.0f) : 0.0f;
        }
        float CurrentReach() const noexcept
        {
            if (!Active()) return 0.0f;
            const float p = Progress();
            const float sweep = m_shape == Shape::Arc ? 0.32f :
                                m_shape == Shape::Nova ? 0.85f : 0.72f;
            return m_limit * std::clamp(p / sweep, 0.0f, 1.0f);
        }
        int Damage() const noexcept
        {
            return std::max(0, static_cast<int>(m_stats.baseDamage));
        }

        // Shape-aware hit check with an enemy's approximate collision radius.
        // EnemySystem owns per-cast hit tokens, so a persistent effect hits
        // each Slime at most once, even if Update() checks every frame.
        bool Contains(float x, float y, float targetRadius = 0.0f) const noexcept
        {
            if (!Active()) return false;
            const float dx = x - m_center.x;
            const float dy = y - m_center.y;
            const float reach = CurrentReach();
            if (m_shape == Shape::Nova)
                return dx * dx + dy * dy <=
                       (reach + targetRadius) * (reach + targetRadius);
            const float forward = dx * m_aim.x + dy * m_aim.y;
            const float sideways = std::abs(dx * m_aim.y - dy * m_aim.x);
            if (forward < -targetRadius || forward > reach + targetRadius)
                return false;
            if (m_shape == Shape::Cone)
            {
                const float fraction = m_limit > 0.0f ?
                    std::clamp(forward / m_limit, 0.0f, 1.0f) : 0.0f;
                return sideways <= m_stats.blastRadius * (0.12f + 0.88f * fraction)
                                  + targetRadius;
            }
            // Arc Lash uses a fairly narrow swath centered on the aim ray.
            return sideways <= m_stats.blastRadius * 0.5f + targetRadius;
        }

    private:
        Shape m_shape = Shape::None;
        SpellId m_id = SpellId::Count;
        Point m_center{};
        Point m_aim{0.0f, 1.0f};
        SpellStats m_stats{};
        float m_elapsed = 0.0f;
        float m_lifetime = 0.0f;
        float m_limit = 0.0f;
    };
}
