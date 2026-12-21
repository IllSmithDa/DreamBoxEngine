#pragma once

#include "DreamBox/Combat/AdvancedConceptSpellController.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // Shape-drawn placeholders: no new textures required. Future sprite FX
    // can replace only this renderer without changing targeting or damage.
    class AdvancedConceptSpellRenderer final
    {
    public:
        using Controller = AdvancedConceptSpellController;
        using Point = Controller::Point;
        using Pulse = Controller::Pulse;

        static void Render(SDL_Renderer* renderer, const Controller& spell)
        {
            if (!renderer || !spell.Active()) return;
            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &previous);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            const float elapsed = spell.Elapsed();
            const Point target = spell.Target();
            const float radius = spell.Radius();
            switch (spell.CurrentPattern())
            {
            case Controller::Pattern::Cinderfall:
                Ring(renderer, target, radius, 244, 96, 32, 62);
                break;
            case Controller::Pattern::IceBarrage:
                Ring(renderer, target, radius, 125, 219, 255, 68);
                break;
            case Controller::Pattern::Thunderburst:
                Ring(renderer, target, radius, 246, 224, 98, 55);
                break;
            default: break;
            }
            for (int i = 0; i < spell.PulseCount(); ++i)
            {
                const auto p = spell.DescribePulse(i);
                const float age = elapsed - spell.PulseTime(i);
                if (age < -0.55f || age > 0.34f) continue;
                if (age < 0.0f)
                {
                    // Telegraph upcoming impacts; safe before collision.
                    const float soon = std::clamp(1.0f + age / 0.55f, 0.0f, 1.0f);
                    const Uint8 alpha = static_cast<Uint8>(30 + 95 * soon);
                    const auto color = p.pattern == Controller::Pattern::Cinderfall
                        ? Color{255,137,69} : p.pattern == Controller::Pattern::IceBarrage
                        ? Color{103,211,255} : Color{246,224,98};
                    Ring(renderer,p.center,p.outerRadius,color.r,color.g,color.b,alpha);
                    if(p.pattern == Controller::Pattern::Cinderfall)
                        FallingStreaks(renderer,p.center,p.outerRadius,soon,255,144,48);
                    else if(p.pattern == Controller::Pattern::IceBarrage)
                        FallingStreaks(renderer,p.center,p.outerRadius,soon,126,225,255);
                }
                else
                {
                    const float life = 1.0f - age / 0.34f;
                    const Uint8 alpha = static_cast<Uint8>(std::clamp(life,0.0f,1.0f)*222);
                    if(p.pattern == Controller::Pattern::Thunderburst)
                    {
                        Ring(renderer,p.center,p.outerRadius,255,244,140,alpha);
                        Ring(renderer,p.center,std::max(3.0f,p.outerRadius-4),88,172,255,alpha);
                        for(int k=0;k<12;++k)
                        {
                            constexpr float PI = 3.14159265f;
                            const float a = (2.0f*PI*k)/12;
                            const Point inner{p.center.x+std::cos(a)*(p.outerRadius-9),
                                              p.center.y+std::sin(a)*(p.outerRadius-9)};
                            const Point outer{p.center.x+std::cos(a+0.10f)*(p.outerRadius+8),
                                              p.center.y+std::sin(a+0.10f)*(p.outerRadius+8)};
                            Line(renderer,inner,outer,255,220,86,alpha);
                        }
                    }
                    else
                    {
                        const auto color = p.pattern == Controller::Pattern::Cinderfall
                            ? Color{255,111,40} : Color{145,228,255};
                        Ring(renderer,p.center,p.outerRadius*std::max(0.25f,1.0f-age),
                             color.r,color.g,color.b,alpha);
                        Ring(renderer,p.center,p.outerRadius*0.48f,
                             250,245,205,static_cast<Uint8>(alpha/2));
                        if (p.pattern == Controller::Pattern::IceBarrage)
                            CrystalShards(renderer,p.center,p.outerRadius,alpha);
                    }
                }
            }
            SDL_SetRenderDrawBlendMode(renderer, previous);
        }

        static void RenderPreview(SDL_Renderer* renderer, SpellId id,
                                  Point caster, Point aimDirection,
                                  Point cursorTarget, bool validPointer,
                                  const ResolvedSpell& stats)
        {
            if (!renderer || !Controller::Supports(id)) return;
            const float mag=std::hypot(aimDirection.x,aimDirection.y);
            if (mag < 0.00001f) return;
            aimDirection={aimDirection.x/mag,aimDirection.y/mag};
            float distance=stats.stats.maxRange*0.60f;
            if(validPointer)
                distance=std::clamp((cursorTarget.x-caster.x)*aimDirection.x+
                                    (cursorTarget.y-caster.y)*aimDirection.y,
                                    0.0f,stats.stats.maxRange);
            Point target{caster.x+aimDirection.x*distance,
                         caster.y+aimDirection.y*distance};
            SDL_BlendMode previous = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer,&previous);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            const Color color=id==SpellId::Cinderfall ? Color{255,153,75} :
                              id==SpellId::IceBarrage ? Color{124,222,255} :
                                                         Color{245,220,93};
            Line(renderer,caster,target,color.r,color.g,color.b,45);
            Ring(renderer,target,stats.stats.blastRadius,
                 color.r,color.g,color.b,75);
            Cross(renderer,target,7,color.r,color.g,color.b,160);
            SDL_SetRenderDrawBlendMode(renderer,previous);
        }

    private:
        struct Color { Uint8 r,g,b; };
        static void Line(SDL_Renderer* r, Point a, Point b,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderLine(r,a.x,a.y,b.x,b.y);
        }
        static void Ring(SDL_Renderer* r, Point c,float radius,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            if(radius <= 0.0f)return;
            constexpr int Segments=48;
            constexpr float PI=3.14159265f;
            for(int i=0;i<Segments;++i)
            {
                const float a=2*PI*i/Segments,b=2*PI*(i+1)/Segments;
                Line(r,{c.x+std::cos(a)*radius,c.y+std::sin(a)*radius},
                       {c.x+std::cos(b)*radius,c.y+std::sin(b)*radius},
                       red,green,blue,alpha);
            }
        }
        static void Cross(SDL_Renderer* r,Point p,float half,
                          Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha)
        {
            Line(r,{p.x-half,p.y},{p.x+half,p.y},red,green,blue,alpha);
            Line(r,{p.x,p.y-half},{p.x,p.y+half},red,green,blue,alpha);
        }
        static void FallingStreaks(SDL_Renderer* r,Point c,float radius,float step,
                                   Uint8 red,Uint8 green,Uint8 blue)
        {
            for(int i=0;i<9;++i)
            {
                const float offset=(i-4)*0.20f*radius;
                const float y=c.y-radius*0.9f+(i%3)*radius*0.33f+step*radius*0.6f;
                const Point a{c.x+offset,y-radius*0.28f};
                const Point b{c.x+offset-radius*0.08f,y};
                Line(r,a,b,red,green,blue,176);
            }
        }
        static void CrystalShards(SDL_Renderer* r,Point c,float radius,Uint8 alpha)
        {
            for(int i=0;i<7;++i)
            {
                constexpr float PI=3.14159265f;
                const float angle=2*PI*i/7;
                const Point a{c.x+std::cos(angle)*radius*0.36f,
                              c.y+std::sin(angle)*radius*0.36f};
                const Point b{a.x+std::cos(angle)*radius*0.38f,
                              a.y+std::sin(angle)*radius*0.38f};
                Line(r,a,b,190,240,255,alpha);
            }
        }
    };
}
