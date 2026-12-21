#pragma once

#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Spells/SpellSupports.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace DreamBox
{
    // Phase 17G: three mouse-targeted battlefield spells. This is a
    // deterministic, render-independent model; it knows nothing about SDL.
    class BattlefieldSpellController final
    {
    public:
        using Point = FireballSpellController::Point;
        enum class Pattern { None, InfernoWall, CrystalPrison, ChainSurge };
        struct Pulse
        {
            Pattern pattern = Pattern::None;
            Point center{};
            Point direction{1.0f, 0.0f};
            float radius = 0.0f;
            int damage = 0;
            int index = 0;
        };

        static BattlefieldSpellController& Session()
        {
            static BattlefieldSpellController instance;
            return instance;
        }
        static constexpr bool Supports(SpellId id) noexcept
        {
            return id == SpellId::InfernoWall ||
                   id == SpellId::CrystalPrison || id == SpellId::ChainSurge;
        }
        void Reset() noexcept
        {
            m_pattern = Pattern::None;
            m_spell = SpellId::Count;
            m_target = {};
            m_direction = {1.0f, 0.0f};
            m_radius = m_duration = m_elapsed = 0.0f;
            m_damage = m_emitted = m_read = m_queued = 0;
            m_chainCount = 0;
            m_chain.fill({});
        }
        bool Cast(SpellId spell, Point caster, Point direction, Point target,
                  bool learned, const ResolvedSpell& resolved,
                  FireballSpellController& mana, float clearDistance = 100000.0f)
        {
            if (!Supports(spell) || !learned || Active() ||
                !std::isfinite(clearDistance) || clearDistance <= 0.0f ||
                !std::isfinite(caster.x) || !std::isfinite(caster.y) ||
                !std::isfinite(direction.x) || !std::isfinite(direction.y) ||
                !std::isfinite(target.x) || !std::isfinite(target.y)) return false;
            const auto* def = SpellRegistry::Find(spell);
            if (!def || !def->castImplemented || resolved.stats.maxRange <= 0 ||
                resolved.stats.blastRadius <= 0 || resolved.stats.blastDuration <= 0 ||
                resolved.stats.baseDamage <= 0) return false;
            const float length = std::hypot(direction.x, direction.y);
            if (length <= 0.0001f) return false;
            const Point unit{direction.x / length, direction.y / length};
            const float projected = (target.x - caster.x) * unit.x +
                                    (target.y - caster.y) * unit.y;
            const float distance = std::clamp(projected, 0.0f,
                std::min(clearDistance, resolved.stats.maxRange));
            if (distance < 8.0f) return false;
            if (!mana.TrySpendMana(resolved.stats.manaCost,
                                   resolved.stats.cooldownSeconds)) return false;
            Reset();
            m_spell = spell;
            m_pattern = spell == SpellId::InfernoWall ? Pattern::InfernoWall :
                        spell == SpellId::CrystalPrison ? Pattern::CrystalPrison :
                                                         Pattern::ChainSurge;
            m_target = {caster.x + unit.x * distance,
                        caster.y + unit.y * distance};
            m_direction = unit;
            m_radius = resolved.stats.blastRadius;
            m_duration = resolved.stats.blastDuration;
            m_damage = std::max(1, static_cast<int>(resolved.stats.baseDamage));
            return true;
        }
        void Update(float dt) noexcept
        {
            if (!Active() || !std::isfinite(dt) || dt <= 0) return;
            // Keep consistent with existing frame-step clamping.
            m_elapsed = std::min(m_duration, m_elapsed + std::min(dt, 0.1f));
            while (m_emitted < TotalPulses() &&
                   m_elapsed + 0.00001f >= PulseTime(m_emitted))
            {
                if (m_queued < static_cast<int>(m_queue.size()))
                    m_queue[m_queued++] = MakePulse(m_emitted);
                ++m_emitted;
            }
            if (m_elapsed >= m_duration) m_pattern = Pattern::None;
        }
        bool PopPulse(Pulse& out) noexcept
        {
            if (m_read == m_queued)
            {
                m_read = m_queued = 0;
                return false;
            }
            out = m_queue[m_read++];
            return true;
        }
        // Inferno Wall is a capsule running perpendicular to the cast ray.
        // Each wave can damage a Slime once; subsequent waves can hit again.
        static bool WallHits(const Pulse& pulse, float x, float y,
                             float padding = 0.0f) noexcept
        {
            if (pulse.pattern != Pattern::InfernoWall || pulse.radius <= 0)
                return false;
            const float dx = x - pulse.center.x, dy = y - pulse.center.y;
            const float along = -pulse.direction.y * dx + pulse.direction.x * dy;
            const float across = pulse.direction.x * dx + pulse.direction.y * dy;
            return std::abs(along) <= pulse.radius + std::max(0.0f, padding) &&
                std::abs(across) <= 16.0f + std::max(0.0f, padding);
        }
        // The prison radius is centered on the mouse-targeted point.
        static bool PrisonHits(const Pulse& pulse, float x, float y,
                               float padding = 0.0f) noexcept
        {
            const float reach = pulse.radius + std::max(0.0f, padding);
            const float dx = x - pulse.center.x, dy = y - pulse.center.y;
            return pulse.pattern == Pattern::CrystalPrison &&
                dx * dx + dy * dy <= reach * reach;
        }
        // Called only once when the actual hit is resolved. Allows the
        // renderer to show exactly which enemies were struck in sequence.
        template <typename Points>
        void RecordChain(const Points& points, int count) noexcept
        {
            m_chainCount = std::clamp(count, 0, static_cast<int>(m_chain.size()));
            for (int i = 0; i < m_chainCount; ++i)
                m_chain[i] = {points[i].x, points[i].y};
        }
        bool Active() const noexcept { return m_pattern != Pattern::None; }
        Pattern CurrentPattern() const noexcept { return m_pattern; }
        Point Target() const noexcept { return m_target; }
        Point Direction() const noexcept { return m_direction; }
        float Radius() const noexcept { return m_radius; }
        float Duration() const noexcept { return m_duration; }
        float Elapsed() const noexcept { return m_elapsed; }
        float Progress() const noexcept { return m_duration > 0 ?
            std::clamp(m_elapsed / m_duration, 0.0f, 1.0f) : 0.0f; }
        int TotalPulses() const noexcept
        {
            return m_pattern == Pattern::InfernoWall ? 5 : 1;
        }
        float PulseTime(int index) const noexcept
        {
            return m_pattern == Pattern::InfernoWall ? (0.20f + 0.48f * index) :
                   m_pattern == Pattern::CrystalPrison ? 0.25f :
                   m_pattern == Pattern::ChainSurge ? 0.18f : 100000.0f;
        }
        Pulse DescribePulse(int index) const noexcept { return MakePulse(index); }
        int ChainCount() const noexcept { return m_chainCount; }
        Point ChainPoint(int index) const noexcept
        {
            return index >= 0 && index < m_chainCount ? m_chain[index] : Point{};
        }
        int Damage() const noexcept { return m_damage; }
    private:
        Pulse MakePulse(int index) const noexcept
        {
            return {m_pattern, m_target, m_direction, m_radius, m_damage,index};
        }
        Pattern m_pattern = Pattern::None;
        SpellId m_spell = SpellId::Count;
        Point m_target{}, m_direction{1,0};
        float m_radius = 0, m_duration = 0, m_elapsed = 0;
        int m_damage = 0, m_emitted = 0, m_read = 0, m_queued = 0;
        std::array<Pulse,5> m_queue{};
        std::array<Point,5> m_chain{};
        int m_chainCount = 0;
    };
}
