#pragma once

#include "DreamBox/Combat/ElementalProjectileController.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    class ElementalProjectileRenderer final
    {
    public:
        static void Render(SDL_Renderer* renderer,
                           const ElementalProjectileController& spell)
        {
            if (!renderer || !spell.Active()) return;
            SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            for (int projectile=0;projectile<spell.ProjectileCount();++projectile)
            {
            if (spell.CurrentPhase(projectile)==ElementalProjectileController::Phase::Idle) continue;
            const auto pos = spell.Position(projectile);
            const auto direction = spell.Heading(projectile);
            const bool frost = spell.CurrentSpell() == SpellId::IceShard;
            const float p = spell.ImpactProgress(projectile);
            if (spell.CurrentPhase(projectile) == ElementalProjectileController::Phase::Traveling)
            {
                if (frost)
                {
                    // Pale pointed shard, moving with a cyan contrail.
                    for (int i=1; i<=3; ++i)
                        Rect(renderer,
                            pos.x - direction.x*(i*7.0f) - 2.0f,
                            pos.y - direction.y*(i*7.0f) - 2.0f,
                            4.0f,4.0f, 60,175,226,
                            static_cast<Uint8>(160-i*35));
                    Line(renderer,pos.x-direction.y*5.0f, pos.y+direction.x*5.0f,
                         pos.x+direction.x*12.0f,
                         pos.y+direction.y*12.0f,120,211,245,255);
                    Line(renderer,pos.x+direction.y*5.0f, pos.y-direction.x*5.0f,
                         pos.x+direction.x*12.0f,
                         pos.y+direction.y*12.0f,199,242,255,255);
                    Rect(renderer,pos.x-3.0f,pos.y-3.0f,6,6,222,251,255,255);
                }
                else
                {
                    // Electric zigzag, deliberately angular to contrast with ice.
                    const float tx = pos.x-direction.x*23.0f;
                    const float ty = pos.y-direction.y*23.0f;
                    const float cx = pos.x-direction.x*10.0f + direction.y*5.0f;
                    const float cy = pos.y-direction.y*10.0f - direction.x*5.0f;
                    Line(renderer,tx,ty,cx,cy,115,157,246,180);
                    Line(renderer,cx,cy,pos.x,pos.y,254,220,79,255);
                    Line(renderer,pos.x-direction.y*6.0f,pos.y+direction.x*6.0f,
                         pos.x+direction.x*10.0f,pos.y+direction.y*10.0f,
                         255,249,180,255);
                    Rect(renderer,pos.x-3.5f,pos.y-3.5f,7,7,248,237,120,255);
                }
            }
            else
            {
                // Brief non-damaging impact pulse. Area damage comes later.
                const float radius = spell.ImpactRadius();
                const float r = 4.0f + radius*p;
                const Uint8 alpha = static_cast<Uint8>((1.0f-p)*220.0f);
                for (int i = 0; i < 8; ++i)
                {
                    constexpr float pi = 3.14159265358979323846f;
                    const float angle = (2.0f*pi*i)/8.0f;
                    const float dx = std::cos(angle)*r;
                    const float dy = std::sin(angle)*r;
                    Rect(renderer,pos.x+dx-2.0f,pos.y+dy-2.0f,
                         frost?5.0f:3.0f,frost?5.0f:3.0f,
                         frost?135:246,frost?220:218,frost?255:80,alpha);
                }
                Rect(renderer,pos.x-2.0f,pos.y-2.0f,4,4,
                     frost?215:255,frost?247:242,frost?255:158,alpha);
            }
            }
            SDL_SetRenderDrawBlendMode(renderer, oldBlend);
        }

    private:
        static void Rect(SDL_Renderer* r,float x,float y,float w,float h,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            const SDL_FRect rect{x,y,w,h};
            SDL_RenderFillRect(r,&rect);
        }
        static void Line(SDL_Renderer* r,float x1,float y1,float x2,float y2,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderLine(r,x1,y1,x2,y2);
        }
    };
}
