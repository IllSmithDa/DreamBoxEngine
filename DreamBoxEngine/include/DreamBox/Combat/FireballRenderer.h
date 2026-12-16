#pragma once

#include "DreamBox/Combat/FireballSpellController.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>

#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // Textureless, pixel-art flame and expanding blast. No new PNG asset.
    class FireballRenderer final
    {
    public:
        static void Render(SDL_Renderer* renderer, const FireballSpellController& spell)
        {
            if (!renderer || !spell.Active()) return;
            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &previous);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            for (int projectile = 0; projectile < spell.ProjectileCount(); ++projectile)
            {
            if (spell.CurrentPhase(projectile) == FireballSpellController::Phase::Idle) continue;
            const auto p = spell.Position(projectile);
            if (spell.CurrentPhase(projectile) == FireballSpellController::Phase::Traveling)
            {
                const auto heading = spell.Heading(projectile);
                // The three-square tail lags behind the traveling projectile.
                for (int i = 3; i >= 1; --i)
                {
                    const float size = 6.0f - i * 0.8f;
                    Fill(renderer,
                        {p.x - heading.x * i * 7.0f - size / 2.0f,
                         p.y - heading.y * i * 7.0f - size / 2.0f,
                         size, size}, 250, 110, 28,
                         static_cast<Uint8>(170 - i * 35));
                }
                Disc(renderer, p.x, p.y, 11.0f, 224, 65, 18, 110);
                Disc(renderer, p.x, p.y, 8.0f, 246, 122, 30, 255);
                Disc(renderer, p.x - 1.0f, p.y - 1.0f, 4.4f,
                     255, 217, 92, 255);
                Fill(renderer, {p.x - 2.0f,p.y - 3.0f,3.0f,3.0f},
                     255, 250, 209, 255);
            }
            else
            {
                const float progress = spell.BlastProgress(projectile);
                const float radius = spell.BlastRadius(projectile);
                const float fade = std::clamp((1.0f - progress) * 1.6f, 0.0f, 1.0f);
                const Uint8 outerAlpha = static_cast<Uint8>(fade * 145.0f);
                const Uint8 innerAlpha = static_cast<Uint8>(fade * 225.0f);
                Disc(renderer, p.x, p.y, radius, 245, 73, 20, outerAlpha);
                Disc(renderer, p.x, p.y, radius * 0.75f,
                     254, 143, 37, innerAlpha);
                Disc(renderer, p.x, p.y, radius * 0.43f,
                     255, 217, 98, static_cast<Uint8>(fade * 205.0f));
                if (progress < 0.58f)
                    Disc(renderer, p.x, p.y, radius * 0.19f,
                         255, 249, 209,
                         static_cast<Uint8>((0.58f - progress) * 390.0f));

                // Eight angular sparks around the blast circumference.
                constexpr float pi = 3.14159265358979323846f;
                for (int i = 0; i < 8; ++i)
                {
                    const float angle = (2.0f * pi * i) / 8.0f;
                    const float bx = p.x + std::cos(angle) * radius * 0.92f;
                    const float by = p.y + std::sin(angle) * radius * 0.92f;
                    Fill(renderer, {bx - 2.0f, by - 2.0f, 4.0f, 4.0f},
                         255, 192, 68, outerAlpha);
                }
            }
            }
            SDL_SetRenderDrawBlendMode(renderer, previous);
        }

    private:
        static void Fill(SDL_Renderer* renderer, const SDL_FRect& rect,
                         Uint8 r, Uint8 g, Uint8 b, Uint8 a)
        {
            if (a == 0) return;
            SDL_SetRenderDrawColor(renderer, r, g, b, a);
            SDL_RenderFillRect(renderer, &rect);
        }
        // Pixelated horizontal stripes produce a convincing round fireball
        // without a texture or hundreds of per-pixel draw calls.
        static void Disc(SDL_Renderer* renderer, float cx, float cy,
                         float radius, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
        {
            if (radius <= 0.0f || a == 0) return;
            constexpr float stripe = 3.0f;
            for (float y = -radius; y <= radius; y += stripe)
            {
                const float half = std::sqrt(std::max(0.0f,
                    radius * radius - y * y));
                Fill(renderer, {cx - half, cy + y, half * 2.0f, stripe},
                     r, g, b, a);
            }
        }
    };
}
