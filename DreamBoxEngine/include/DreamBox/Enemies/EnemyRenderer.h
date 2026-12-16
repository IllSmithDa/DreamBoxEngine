#pragma once

#include "DreamBox/Enemies/EnemySystem.h"
#include "DreamBox/WorldObjectLayer.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // The Slime uses the same 12x12 pixel-art icon as the editor palette.
    // Position, bounce, hit flash and health bars are purely visual.
    class EnemyRenderer final
    {
    public:
        // Lightweight in-world HP HUD; no additional fonts or textures.
        static void RenderPlayerHealth(SDL_Renderer* renderer, int hp, int maxHp)
        {
            if (!renderer || maxHp <= 0) return;
            const float ratio = std::clamp(
                static_cast<float>(hp) / static_cast<float>(maxHp), 0.0f, 1.0f);
            const SDL_FRect frame{14.0f, 13.0f, 150.0f, 15.0f};
            const SDL_FRect background{16.0f, 15.0f, 146.0f, 11.0f};
            const SDL_FRect fill{16.0f, 15.0f, 146.0f * ratio, 11.0f};
            SDL_SetRenderDrawColor(renderer, 24, 30, 41, 235);
            SDL_RenderFillRect(renderer, &frame);
            SDL_SetRenderDrawColor(renderer, 81, 39, 44, 255);
            SDL_RenderFillRect(renderer, &background);
            SDL_SetRenderDrawColor(renderer, 215, 65, 73, 255);
            SDL_RenderFillRect(renderer, &fill);
        }

        static void Render(SDL_Renderer* renderer, const EnemySystem& system)
        {
            if (!renderer) return;
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &prior);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            for (const SlimeEnemy& e : system.Enemies())
            {
                if (!e.Alive() && e.deathTime > 0.40f) continue;
                const float bounce = e.Alive() ?
                    std::sin(e.animationTime * 7.5f) * 1.6f : 0.0f;
                const float fade = e.Alive() ? 1.0f :
                    std::clamp(1.0f - e.deathTime / 0.40f, 0.0f, 1.0f);
                const float scale = e.Alive() ? 1.0f : (0.8f * fade + 0.2f);
                const float size = e.size * scale;
                const SDL_FRect body{
                    e.x - size * 0.5f,
                    e.y - size * 0.5f - bounce + (1.0f - scale) * 10.0f,
                    size, size
                };

                if (e.Alive())
                {
                    const SDL_FRect shadow{e.x - e.size * 0.46f,
                        e.y + e.size * 0.36f, e.size * 0.92f, 3.0f};
                    SDL_SetRenderDrawColor(renderer, 18, 37, 28, 100);
                    SDL_RenderFillRect(renderer, &shadow);
                }
                WorldObjectLayer::DrawIcon(renderer, "slime", body, 0,
                    static_cast<Uint8>(std::clamp(fade, 0.0f, 1.0f) * 255.0f));

                if (e.Alive())
                {
                    const float ratio = static_cast<float>(e.health) /
                        static_cast<float>(EnemySystem::SlimeMaxHealth);
                    const SDL_FRect back{e.x - 17.0f, body.y - 10.0f, 34.0f, 5.0f};
                    const SDL_FRect fill{back.x + 1.0f, back.y + 1.0f,
                        32.0f * ratio, 3.0f};
                    SDL_SetRenderDrawColor(renderer, 29, 34, 43, 240);
                    SDL_RenderFillRect(renderer, &back);
                    SDL_SetRenderDrawColor(renderer, 94, 219, 87, 255);
                    SDL_RenderFillRect(renderer, &fill);
                }
                if (e.hurtFlash > 0.0f)
                {
                    SDL_SetRenderDrawColor(renderer, 255, 239, 234,
                        static_cast<Uint8>(std::min(125.0f, e.hurtFlash * 550.0f)));
                    SDL_RenderFillRect(renderer, &body);
                }
            }
            SDL_SetRenderDrawBlendMode(renderer, prior);
        }
    };
}
