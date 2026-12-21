#pragma once

#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Spells/SpellSupports.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace DreamBox
{
    // Phase 17F: world-space, targeted spell experiments.
    // Pure C++ simulation: no SDL, enemy-system, or input dependency.
    // Each timed impact produces one Pulse that gameplay consumes ONCE.
    class AdvancedConceptSpellController final
    {
    public:
        using Point = FireballSpellController::Point;
        enum class Pattern { None, Cinderfall, IceBarrage, Thunderburst };

        struct Pulse
        {
            Point center{};
            float outerRadius = 0.0f;
            float innerRadius = 0.0f; // 0 = solid disc; positive = shock ring
            int damage = 0;
            int index = 0;
            Pattern pattern = Pattern::None;
        };

        static AdvancedConceptSpellController& Session()
        {
            static AdvancedConceptSpellController instance;
            return instance;
        }

        static constexpr bool Supports(SpellId id) noexcept
        {
            return id == SpellId::Cinderfall || id == SpellId::IceBarrage ||
                   id == SpellId::Thunderburst;
        }

        void Reset() noexcept
        {
            m_pattern = Pattern::None;
            m_spell = SpellId::Count;
            m_origin = {};
            m_target = {};
            m_direction = {0.0f, 1.0f};
            m_radius = 0.0f;
            m_duration = 0.0f;
            m_elapsed = 0.0f;
            m_damage = 0;
            m_emitted = 0;
            m_read = 0;
            m_queued = 0;
        }

        // 'desiredTarget' comes from an input-independent world-space aim.
        // 'clearDistance' is the caller's line-of-sight limit from the caster.
        // No MP is spent for invalid, unlearned, busy, or unaffordable casts.
        bool Cast(SpellId spell, Point caster, Point aim,
                  Point desiredTarget, bool learned,
                  const ResolvedSpell& resolved, FireballSpellController& mana,
                  float clearDistance = 100000.0f)
        {
            if (!Supports(spell) || !learned || Active()) return false;
            const SpellDefinition* def = SpellRegistry::Find(spell);
            if (!def || !def->castImplemented || !std::isfinite(clearDistance) ||
                clearDistance <= 0.0f || !std::isfinite(caster.x) ||
                !std::isfinite(caster.y) || !std::isfinite(aim.x) ||
                !std::isfinite(aim.y) || !std::isfinite(desiredTarget.x) ||
                !std::isfinite(desiredTarget.y)) return false;
            const float length = std::hypot(aim.x, aim.y);
            if (length < 0.0001f) return false;
            const Point unit{aim.x / length, aim.y / length};
            const float towardX = desiredTarget.x - caster.x;
            const float towardY = desiredTarget.y - caster.y;
            // Never allow the target beyond the resolved spell reach or a wall.
            const float alongAim = towardX * unit.x + towardY * unit.y;
            const float capped = std::clamp(alongAim, 0.0f,
                std::max(0.0f, std::min(clearDistance, resolved.stats.maxRange)));
            if (capped < 8.0f || resolved.stats.blastRadius <= 0.0f ||
                resolved.stats.blastDuration <= 0.0f ||
                resolved.stats.baseDamage <= 0.0f) return false;
            if (!mana.TrySpendMana(resolved.stats.manaCost,
                                   resolved.stats.cooldownSeconds)) return false;

            Reset();
            m_spell = spell;
            m_pattern = spell == SpellId::Cinderfall ? Pattern::Cinderfall :
                        spell == SpellId::IceBarrage ? Pattern::IceBarrage :
                                                         Pattern::Thunderburst;
            m_origin = caster;
            m_direction = unit;
            m_target = {caster.x + unit.x * capped, caster.y + unit.y * capped};
            m_radius = resolved.stats.blastRadius;
            m_duration = resolved.stats.blastDuration;
            m_damage = std::max(1, static_cast<int>(resolved.stats.baseDamage));
            return true;
        }

        // Limit a single frame's step to match the existing gameplay controllers.
        // Repeated updates safely produce every pulse; nothing depends on FPS.
        void Update(float dt) noexcept
        {
            if (!Active() || !std::isfinite(dt) || dt <= 0.0f) return;
            m_elapsed = std::min(m_duration, m_elapsed + std::min(dt, 0.1f));
            while (m_emitted < PulseCount() &&
                   m_elapsed + 0.00001f >= PulseTime(m_emitted))
            {
                if (m_queued < static_cast<int>(m_pulses.size()))
                    m_pulses[m_queued++] = MakePulse(m_emitted);
                ++m_emitted;
            }
            // Stop the visuals after the configured effect duration; pending
            // impact events are still available for Drain through PopPulse.
            if (m_elapsed >= m_duration) m_pattern = Pattern::None;
        }

        bool PopPulse(Pulse& out) noexcept
        {
            if (m_read >= m_queued)
            {
                m_read = 0;
                m_queued = 0;
                return false;
            }
            out = m_pulses[m_read++];
            return true;
        }

        static bool PulseHits(const Pulse& pulse, float x, float y,
                              float enemyRadius = 0.0f) noexcept
        {
            if (pulse.damage <= 0 || pulse.outerRadius <= 0.0f) return false;
            const float distance = std::hypot(x - pulse.center.x,
                                              y - pulse.center.y);
            const float padding = std::max(0.0f, enemyRadius);
            return distance <= pulse.outerRadius + padding &&
                   distance + padding >= pulse.innerRadius;
        }

        bool Active() const noexcept { return m_pattern != Pattern::None; }
        Pattern CurrentPattern() const noexcept { return m_pattern; }
        SpellId CurrentSpell() const noexcept { return m_spell; }
        Point Origin() const noexcept { return m_origin; }
        Point Target() const noexcept { return m_target; }
        Point Direction() const noexcept { return m_direction; }
        float Radius() const noexcept { return m_radius; }
        float Elapsed() const noexcept { return m_elapsed; }
        float Duration() const noexcept { return m_duration; }
        int PulseCount() const noexcept
        {
            return m_pattern == Pattern::Cinderfall ? 4 :
                   m_pattern == Pattern::IceBarrage ? 5 :
                   m_pattern == Pattern::Thunderburst ? 3 : 0;
        }
        float Progress() const noexcept
        {
            return m_duration > 0.0f ?
                std::clamp(m_elapsed / m_duration, 0.0f, 1.0f) : 0.0f;
        }
        float PulseTime(int index) const noexcept
        {
            // Consistent timing, independent of renderer frame rate.
            switch (m_pattern)
            {
            case Pattern::Cinderfall: return 0.22f + 0.40f * index;
            case Pattern::IceBarrage: return 0.20f + 0.45f * index;
            case Pattern::Thunderburst: return 0.17f + 0.46f * index;
            default: return 100000.0f;
            }
        }
        // The renderer can reconstruct the same impact positions without
        // observing/enqueuing collision events or consuming the pulse queue.
        Pulse DescribePulse(int index) const noexcept { return MakePulse(index); }

    private:
        Pulse MakePulse(int index) const noexcept
        {
            Pulse pulse;
            pulse.pattern = m_pattern;
            pulse.index = index;
            pulse.damage = m_damage;
            const Point tangent{-m_direction.y, m_direction.x};
            if (m_pattern == Pattern::Cinderfall)
            {
                constexpr std::array<float,4> sideways{-0.28f,0.33f,-0.10f,0.24f};
                constexpr std::array<float,4> forward{-0.20f,-0.08f,0.29f,0.20f};
                const int i = std::clamp(index,0,3);
                pulse.center = {m_target.x + tangent.x * sideways[i] * m_radius +
                                   m_direction.x * forward[i] * m_radius,
                                m_target.y + tangent.y * sideways[i] * m_radius +
                                   m_direction.y * forward[i] * m_radius};
                pulse.outerRadius = m_radius * 0.72f;
            }
            else if (m_pattern == Pattern::IceBarrage)
            {
                constexpr std::array<float,5> spread{-0.48f,0.31f,0.02f,-0.25f,0.48f};
                const int i = std::clamp(index,0,4);
                pulse.center = {m_target.x + tangent.x * spread[i] * m_radius,
                                m_target.y + tangent.y * spread[i] * m_radius};
                pulse.outerRadius = m_radius * 0.75f;
            }
            else if (m_pattern == Pattern::Thunderburst)
            {
                pulse.center = m_target;
                // Increasing shock rings; an enemy is damaged when the ring
                // reaches it, rather than repeatedly taking every nova pulse.
                const int i = std::clamp(index,0,2);
                const float steps[3]{0.36f,0.69f,1.0f};
                pulse.outerRadius = m_radius * steps[i];
                pulse.innerRadius = i == 0 ? 0.0f :
                    m_radius * steps[i-1] + 5.0f;
            }
            return pulse;
        }

        Pattern m_pattern = Pattern::None;
        SpellId m_spell = SpellId::Count;
        Point m_origin{};
        Point m_target{};
        Point m_direction{0.0f,1.0f};
        float m_radius = 0.0f;
        float m_duration = 0.0f;
        float m_elapsed = 0.0f;
        int m_damage = 0;
        int m_emitted = 0;
        std::array<Pulse, 5> m_pulses{};
        int m_read = 0;
        int m_queued = 0;
    };
}
