#pragma once

#include <algorithm>
#include <cmath>
#include <SDL3/SDL_render.h>
#include "DreamBox/Input/AbilityAimController.h"
#include "DreamBox/Spells/SpellRegistry.h"

namespace DreamBox
{
    class AimPreviewRenderer final
    {
    public:
        // A short dashed line and reticle communicate direction and max reach.
        // This is intentionally NOT a wall-aware predicted impact location.
        static void Render(SDL_Renderer* renderer,
                           AbilityAimController::Point playerCenter,
                           const AbilityAimController::Result& aim,
                           float maxRange,
                           SpellId selected)
        {
            if (!renderer || !aim.usesPointer || !(maxRange > 0.0f)) return;

            Uint8 red=255, green=169, blue=99;
            if (selected == SpellId::IceShard)
            { red=113; green=212; blue=245; }
            else if (selected == SpellId::LightningBolt)
            { red=246; green=220; blue=111; }

            SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            const float ox=playerCenter.x;
            const float oy=playerCenter.y;
            const float vx=aim.direction.x;
            const float vy=aim.direction.y;
            const float targetDist = std::hypot(aim.target.x-ox, aim.target.y-oy);
            const float reach = std::min(maxRange,targetDist);

            // Only the first portion of the ray is drawn to keep the world
            // unobstructed even when the cursor is across the screen.
            const float visible = std::min(110.0f, reach);
            SDL_SetRenderDrawColor(renderer, red,green,blue,135);
            for (float d=30.0f; d<visible; d+=15.0f)
            {
                const float end=std::min(d+7.0f,visible);
                SDL_RenderLine(renderer, ox+vx*d, oy+vy*d,
                              ox+vx*end, oy+vy*end);
            }

            // Reticle is clamped to maximum spell reach, not through walls.
            const float tx=ox+vx*reach;
            const float ty=oy+vy*reach;
            SDL_SetRenderDrawColor(renderer,red,green,blue,205);
            SDL_RenderLine(renderer,tx-8.0f,ty,tx-3.0f,ty);
            SDL_RenderLine(renderer,tx+3.0f,ty,tx+8.0f,ty);
            SDL_RenderLine(renderer,tx,ty-8.0f,tx,ty-3.0f);
            SDL_RenderLine(renderer,tx,ty+3.0f,tx,ty+8.0f);
            SDL_SetRenderDrawBlendMode(renderer,oldBlend);
        }
    };
}
