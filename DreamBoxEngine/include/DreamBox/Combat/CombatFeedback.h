#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace DreamBox
{
    // Frame-based, platform-independent resource feedback.
    // Both the desktop HUD and a future touch UI can consume this state.
    enum class CombatNoticeTone { Info, Success, Warning, Danger };

    class CombatFeedback final
    {
    public:
        static CombatFeedback& Session()
        {
            static CombatFeedback state;
            return state;
        }

        void Reset() noexcept
        {
            m_message.clear();
            m_timeRemaining = 0.0f;
            m_tone = CombatNoticeTone::Info;
        }

        void Post(std::string message, CombatNoticeTone tone,
                  float durationSeconds = 1.6f)
        {
            if (message.empty() || !std::isfinite(durationSeconds) ||
                durationSeconds <= 0.0f)
                return;
            m_message = std::move(message);
            m_tone = tone;
            m_timeRemaining = std::clamp(durationSeconds, 0.05f, 5.0f);
        }

        void Update(float deltaSeconds) noexcept
        {
            if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f)
                return;
            m_timeRemaining = std::max(0.0f, m_timeRemaining - deltaSeconds);
            if (m_timeRemaining <= 0.0f)
                m_message.clear();
        }

        bool Visible() const noexcept
        {
            return m_timeRemaining > 0.0f && !m_message.empty();
        }
        const std::string& Message() const noexcept { return m_message; }
        CombatNoticeTone Tone() const noexcept { return m_tone; }
        float TimeRemaining() const noexcept { return m_timeRemaining; }

        static float FillFraction(int value, int maximum) noexcept
        {
            if (maximum <= 0) return 0.0f;
            return std::clamp(static_cast<float>(value) /
                              static_cast<float>(maximum), 0.0f, 1.0f);
        }
        static bool LowHealth(int health, int maximum) noexcept
        {
            return maximum > 0 && health > 0 &&
                FillFraction(health, maximum) <= 0.25f;
        }
        static bool CannotAffordSpell(int mana, int cost) noexcept
        {
            return cost > 0 && mana < cost;
        }
    private:
        std::string m_message;
        float m_timeRemaining = 0.0f;
        CombatNoticeTone m_tone = CombatNoticeTone::Info;
    };
}
