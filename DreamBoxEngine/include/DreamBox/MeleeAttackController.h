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

        // World-space pose used by PlayerEquipmentRenderer to draw the *actual*
        // equipped sword. One pose feeds both the blade and the attack trail;
        // callers never have to guess where the blade should be.
        struct SwordPose
        {
            SDL_FPoint grip{};   // handle / hand position
            SDL_FPoint guard{};  // crossguard at base of blade
            SDL_FPoint tip{};    // end of blade
            SDL_FPoint normal{}; // unit perpendicular to blade
        };

        static SwordPose PoseAt(const SDL_FRect& player, Facing facing,
            float progress)
        {
            progress = std::clamp(progress, 0.0f, 1.0f);
            const float angle = FacingAngle(facing) - 1.05f + progress * 2.10f;
            const float dx = std::cos(angle), dy = std::sin(angle);
            const float unit = std::min(player.w, player.h);
            const float cx = player.x + player.w * 0.5f;
            const float cy = player.y + player.h * 0.5f;
            const float handRadius = unit * 0.30f;
            const float guardRadius = unit * 0.43f;
            const float bladeTipRadius = unit * 1.05f;
            return {
                {cx + dx * handRadius, cy + dy * handRadius},
                {cx + dx * guardRadius, cy + dy * guardRadius},
                {cx + dx * bladeTipRadius, cy + dy * bladeTipRadius},
                {-dy, dx}
            };
        }

        static SwordPose CurrentSwordPose(const SDL_FRect& player)
        {
            return PoseAt(player, CurrentFacing(), Progress());
        }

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

        // Phase 15I.2: draw ONLY the fading swing trail. The real moving
        // sword is now drawn by PlayerEquipmentRenderer, using SwordPose.
        // This prevents duplicate blades while leaving the existing GameScene
        // rendering call order and attack timing intact.
        static void Render(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            if (!renderer || !IsSwinging()) return;
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &prior);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            for (int i = 1; i <= 5; ++i)
            {
                const float behind = Progress() - i * 0.057f;
                if (behind < 0.0f) continue;
                const SwordPose old = PoseAt(player, CurrentFacing(), behind);
                const SwordPose near = PoseAt(player, CurrentFacing(),
                    std::max(0.0f, behind - 0.035f));
                SDL_SetRenderDrawColor(renderer, 141, 212, 246,
                    static_cast<Uint8>(145 - i * 21));
                SDL_RenderLine(renderer,
                    old.tip.x, old.tip.y,
                    near.tip.x, near.tip.y);
                // A second, shorter streak follows the middle of the blade.
                SDL_SetRenderDrawColor(renderer, 211, 237, 250,
                    static_cast<Uint8>(89 - i * 13));
                SDL_RenderLine(renderer,
                    old.guard.x + (old.tip.x - old.guard.x) * 0.77f,
                    old.guard.y + (old.tip.y - old.guard.y) * 0.77f,
                    near.guard.x + (near.tip.x - near.guard.x) * 0.77f,
                    near.guard.y + (near.tip.y - near.guard.y) * 0.77f);
            }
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
