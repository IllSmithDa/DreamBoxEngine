#pragma once

#include "DreamBox/Combat/BattlefieldSpellController.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // SDL primitive placeholder visuals; later sprite effects can replace
    // only this renderer without changing any combat or target logic.
    class BattlefieldSpellRenderer final
    {
    public:
        using Controller = BattlefieldSpellController;
        using Point = Controller::Point;
        static void Render(SDL_Renderer* r, const Controller& spell)
        {
            if (!r || !spell.Active()) return;
            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(r, &previous);
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            const Point c = spell.Target();
            const float radius = spell.Radius();
            const float t = spell.Elapsed();
            switch (spell.CurrentPattern())
            {
            case Controller::Pattern::InfernoWall:
            {
                // A flaming barrier, perpendicular to the cast direction.
                const Point n{-spell.Direction().y,spell.Direction().x};
                for (int band=-2; band<=2; ++band)
                {
                    const float offset = band * 6.0f;
                    const Point a{c.x-n.x*radius+spell.Direction().x*offset,
                                  c.y-n.y*radius+spell.Direction().y*offset};
                    const Point b{c.x+n.x*radius+spell.Direction().x*offset,
                                  c.y+n.y*radius+spell.Direction().y*offset};
                    Line(r,a,b,255,band==0?216:108,
                         band==0?94:35,static_cast<Uint8>(130 - 14*std::abs(band)));
                }
                for (int i=-7;i<=7;++i)
                {
                    const float fraction = i/7.0f;
                    const Point base{c.x + n.x*radius*fraction,
                                     c.y + n.y*radius*fraction};
                    const float flame = 12.0f + (i%3+3)%3*7.0f +
                        8.0f*std::sin(t*10 + i*1.4f);
                    Line(r,base,{base.x,base.y-flame},255,176,45,215);
                }
                break;
            }
            case Controller::Pattern::CrystalPrison:
            {
                Ring(r,c,radius,112,218,255,155);
                Ring(r,c,radius*0.78f,182,245,255,135);
                for(int i=0;i<12;++i)
                {
                    constexpr float PI=3.1415926536f;
                    const float a=2*PI*i/12;
                    const Point base{c.x+std::cos(a)*radius*0.82f,
                                     c.y+std::sin(a)*radius*0.82f};
                    const float tipY = base.y-20.0f-8.0f*std::sin(t*3.0f+i);
                    Line(r,base,{base.x-7,tipY},112,227,255,215);
                    Line(r,{base.x-7,tipY},{base.x+6,base.y},210,248,255,215);
                }
                break;
            }
            case Controller::Pattern::ChainSurge:
            {
                Ring(r,c,radius,255,228,102,80);
                Point from = c;
                for (int i=0;i<spell.ChainCount();++i)
                {
                    const Point to = spell.ChainPoint(i);
                    // Zig-zag microsegments for an intentionally jagged arc.
                    constexpr int segments = 8;
                    for(int j=0;j<segments;++j)
                    {
                        const float a=static_cast<float>(j)/segments;
                        const float b=static_cast<float>(j+1)/segments;
                        const float jitterA=(j%2?5.0f:-5.0f);
                        const float jitterB=((j+1)%2?5.0f:-5.0f);
                        Point p{from.x+(to.x-from.x)*a,
                                from.y+(to.y-from.y)*a+(j==0?0.0f:jitterA)};
                        Point q{from.x+(to.x-from.x)*b,
                                from.y+(to.y-from.y)*b+(j==segments-1?0.0f:jitterB)};
                        Line(r,p,q,255,239,130,220);
                    }
                    Ring(r,to,9,153,220,255,215);
                    from=to;
                }
                break;
            }
            default: break;
            }
            SDL_SetRenderDrawBlendMode(r,previous);
        }

        static void RenderPreview(SDL_Renderer* r, SpellId id, Point caster,
                                  Point direction, Point pointer, bool usePointer,
                                  const ResolvedSpell& resolved)
        {
            if (!r || !Controller::Supports(id)) return;
            const float magnitude=std::hypot(direction.x,direction.y);
            if(magnitude<0.001f) return;
            direction={direction.x/magnitude,direction.y/magnitude};
            const float desired=usePointer?
                ((pointer.x-caster.x)*direction.x+(pointer.y-caster.y)*direction.y):
                resolved.stats.maxRange*0.60f;
            const float reach=std::clamp(desired,0.0f,resolved.stats.maxRange);
            const Point c{caster.x+direction.x*reach,
                          caster.y+direction.y*reach};
            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(r,&previous);
            SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
            if(id==SpellId::InfernoWall)
            {
                const Point tangent{-direction.y,direction.x};
                Line(r,{c.x-tangent.x*resolved.stats.blastRadius,
                        c.y-tangent.y*resolved.stats.blastRadius},
                       {c.x+tangent.x*resolved.stats.blastRadius,
                        c.y+tangent.y*resolved.stats.blastRadius},
                     252,153,74,145);
            }
            else
                Ring(r,c,resolved.stats.blastRadius,
                    id==SpellId::CrystalPrison?116:255,
                    id==SpellId::CrystalPrison?210:221,145,125);
            Line(r,caster,c,195,212,222,55);
            SDL_SetRenderDrawBlendMode(r,previous);
        }
    private:
        static void Line(SDL_Renderer* r, Point a, Point b,
                         Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderLine(r,a.x,a.y,b.x,b.y);
        }
        static void Ring(SDL_Renderer* r, Point c,float rad,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            if(rad<=0) return;
            constexpr int seg=40;
            constexpr float PI=3.1415926536f;
            for(int i=0;i<seg;++i)
            {
                float a=2*PI*i/seg,b=2*PI*(i+1)/seg;
                Line(r,{c.x+std::cos(a)*rad,c.y+std::sin(a)*rad},
                       {c.x+std::cos(b)*rad,c.y+std::sin(b)*rad},
                       red,green,blue,alpha);
            }
        }
    };
}
