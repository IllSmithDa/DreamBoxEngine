#pragma once

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_blendmode.h>

#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // Phase 15D: a small standalone, purely visual weapon animation.
    // This is deliberately NOT an NPC damage system: friendly characters
    // cannot be attacked, and damage/collision with future enemies will
    // be added in a separate phase.
    class MeleeAttackController final
    {
    public:
        enum class Facing { Down, Up, Left, Right };

        static void BeginSession()
        {
            State& state = Current();
            state = {};
        }

        static void Update(float dt, float movementX, float movementY)
        {
            State& state = Current();
            dt = std::clamp(dt, 0.0f, 0.10f);
            state.cooldown = std::max(0.0f, state.cooldown - dt);
            if (state.swinging)
            {
                state.elapsed += dt;
                if (state.elapsed >= SwingSeconds)
                    state.swinging = false;
            }

            // Remember the last walking direction while standing still.
            // An active swing locks its initial direction until completion.
            if (!state.swinging && (movementX != 0.0f || movementY != 0.0f))
            {
                if (std::fabs(movementX) >= std::fabs(movementY))
                    state.facing = movementX < 0.0f ? Facing::Left : Facing::Right;
                else
                    state.facing = movementY < 0.0f ? Facing::Up : Facing::Down;
            }
        }

        static bool TrySwing(bool swordEquipped)
        {
            State& state = Current();
            if (!swordEquipped || state.swinging || state.cooldown > 0.0f)
                return false;
            state.swinging = true;
            state.elapsed = 0.0f;
            state.cooldown = SwingSeconds + RecoverySeconds;
            return true;
        }

        static bool IsSwinging() { return Current().swinging; }
        static Facing CurrentFacing() { return Current().facing; }
        static float Progress()
        {
            return std::clamp(Current().elapsed / SwingSeconds, 0.0f, 1.0f);
        }

        static void Render(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            if (!renderer || !IsSwinging()) return;
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &prior);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            const float angle = FacingAngle(Current().facing)
                - 1.05f + Progress() * 2.10f;
            const float cx = player.x + player.w * 0.5f;
            const float cy = player.y + player.h * 0.5f;
            const float scale = std::max(0.6f, player.w / 48.0f);
            const float dx = std::cos(angle), dy = std::sin(angle);
            const float px = -dy, py = dx;

            // A trailing arc that fades behind the current sword position.
            // Rendered as small straight segments to stay SDL3-only.
            for (int i = 1; i <= 4; ++i)
            {
                const float alpha = std::max(0.0f, Progress() - i * 0.065f);
                if (alpha <= 0.0f) continue;
                const float priorAngle = FacingAngle(Current().facing)
                    - 1.05f + alpha * 2.10f;
                const float endAngle = priorAngle + 0.12f;
                const float radius = 49.0f * scale;
                SDL_SetRenderDrawColor(renderer, 144, 213, 249,
                    static_cast<Uint8>(130 - i * 19));
                SDL_RenderLine(renderer,
                    cx + radius * std::cos(priorAngle),
                    cy + radius * std::sin(priorAngle),
                    cx + radius * std::cos(endAngle),
                    cy + radius * std::sin(endAngle));
            }

            // Hilt, gold crossguard, and a three-pixel silver blade.
            const float base = 20.0f * scale;
            const float tip = 53.0f * scale;
            const float hx = cx + dx * base, hy = cy + dy * base;
            const float tx = cx + dx * tip, ty = cy + dy * tip;

            SDL_SetRenderDrawColor(renderer, 78, 47, 34, 255);
            SDL_RenderLine(renderer, cx + dx * (base - 8.0f * scale),
                cy + dy * (base - 8.0f * scale), hx, hy);
            SDL_SetRenderDrawColor(renderer, 239, 185, 77, 255);
            SDL_RenderLine(renderer, hx + px * 8.0f * scale,
                hy + py * 8.0f * scale,
                hx - px * 8.0f * scale,
                hy - py * 8.0f * scale);
            SDL_SetRenderDrawColor(renderer, 83, 112, 142, 255);
            SDL_RenderLine(renderer, hx + px * 2.0f * scale,
                hy + py * 2.0f * scale,
                tx + px * 2.0f * scale,
                ty + py * 2.0f * scale);
            SDL_SetRenderDrawColor(renderer, 197, 215, 229, 255);
            SDL_RenderLine(renderer, hx - px * 1.0f * scale,
                hy - py * 1.0f * scale,
                tx - px * 1.0f * scale,
                ty - py * 1.0f * scale);
            SDL_SetRenderDrawColor(renderer, 250, 251, 252, 255);
            SDL_RenderLine(renderer, hx + dx * 5.0f * scale,
                hy + dy * 5.0f * scale,
                tx - dx * 3.0f * scale,
                ty - dy * 3.0f * scale);

            SDL_SetRenderDrawBlendMode(renderer, prior);
        }

    private:
        static constexpr float SwingSeconds = 0.26f;
        static constexpr float RecoverySeconds = 0.15f;
        struct State
        {
            bool swinging = false;
            float elapsed = 0.0f;
            float cooldown = 0.0f;
            Facing facing = Facing::Down;
        };
        static State& Current()
        {
            static State state{};
            return state;
        }
        static float FacingAngle(Facing facing)
        {
            constexpr float pi = 3.14159265358979323846f;
            switch (facing)
            {
            case Facing::Right: return 0.0f;
            case Facing::Down: return pi * 0.5f;
            case Facing::Left: return pi;
            case Facing::Up: default: return -pi * 0.5f;
            }
        }
    };
}
