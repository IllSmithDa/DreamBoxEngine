#pragma once

#include <cmath>

namespace DreamBox
{
    // Pure C++ world-space aim state. Neither mouse nor touch is hard-coded here:
    // a future touch/controller adapter can call SetTarget with the same data.
    class AbilityAimController final
    {
    public:
        struct Point { float x = 0.0f; float y = 0.0f; };
        struct Result
        {
            Point direction{0.0f, 1.0f};
            Point target{};
            bool usesPointer = false;
        };

        static AbilityAimController& Session()
        {
            static AbilityAimController instance;
            return instance;
        }

        void Reset() noexcept
        {
            m_target = {};
            m_hasTarget = false;
        }

        // World-space coordinates must be inside the playable viewport.
        // An out-of-bounds pointer makes the old cardinal fallback active.
        void SetTarget(Point target, float worldWidth, float worldHeight) noexcept
        {
            m_hasTarget = std::isfinite(target.x) && std::isfinite(target.y) &&
                target.x >= 0.0f && target.y >= 0.0f &&
                target.x < worldWidth && target.y < worldHeight;
            if (m_hasTarget)
                m_target = target;
        }

        bool HasTarget() const noexcept { return m_hasTarget; }
        Point Target() const noexcept { return m_target; }

        Result Resolve(Point caster, Point fallback) const noexcept
        {
            const Point fallbackUnit = NormalizeOr(fallback, {0.0f, 1.0f});
            if (!m_hasTarget)
                return {fallbackUnit, caster, false};

            // Cursor inside the player's body is not a useful aiming vector.
            // Do not consume mana with a zero/NaN direction; use facing instead.
            const Point offset{m_target.x - caster.x, m_target.y - caster.y};
            const float lengthSquared = offset.x * offset.x + offset.y * offset.y;
            if (!std::isfinite(lengthSquared) || lengthSquared < 64.0f)
                return {fallbackUnit, caster, false};

            const float inverse = 1.0f / std::sqrt(lengthSquared);
            return {{offset.x * inverse, offset.y * inverse}, m_target, true};
        }

    private:
        Point m_target{};
        bool m_hasTarget = false;

        static Point NormalizeOr(Point value, Point fallback) noexcept
        {
            const float squared = value.x * value.x + value.y * value.y;
            if (!std::isfinite(squared) || squared < 0.000001f)
                return fallback;
            const float inv = 1.0f / std::sqrt(squared);
            return {value.x * inv, value.y * inv};
        }
    };
}
