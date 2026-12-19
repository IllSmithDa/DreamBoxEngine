#pragma once

#include "DreamBox/Combat/ConceptAreaSpellController.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <cmath>

namespace DreamBox
{
    // No texture assets. These are deliberately expressive prototype FX.
    class ConceptAreaSpellRenderer final
    {
    public:
        using Spell = ConceptAreaSpellController;
        using Point = Spell::Point;
        static void Render(SDL_Renderer* r, const Spell& spell)
        {
            if (!r || !spell.Active()) return;
            SDL_BlendMode old = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(r, &old);
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            if (spell.CurrentShape() == Spell::Shape::Cone) DrawCone(r, spell, false);
            else if (spell.CurrentShape() == Spell::Shape::Nova) DrawNova(r, spell, false);
            else if (spell.CurrentShape() == Spell::Shape::Arc) DrawArc(r, spell, false);
            SDL_SetRenderDrawBlendMode(r, old);
        }
        static void RenderPreview(SDL_Renderer* r, SpellId id, Point origin,
                                  Point direction, const ResolvedSpell& resolved)
        {
            if (!r || !Spell::Supports(id)) return;
            SDL_BlendMode old = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(r, &old);
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            const float length = std::hypot(direction.x, direction.y);
            if (length <= 0.0001f) { SDL_SetRenderDrawBlendMode(r, old); return; }
            direction = {direction.x / length, direction.y / length};
            const float reach = id == SpellId::FrostNova ?
                resolved.stats.blastRadius : resolved.stats.maxRange;
            if (id == SpellId::FrostNova)
                Circle(r, origin, reach, 85, 202, 255, 72);
            else if (id == SpellId::FlameWave)
            {
                const Point side{-direction.y, direction.x};
                const float width = resolved.stats.blastRadius;
                const Point endpoint{origin.x + direction.x * reach,
                                     origin.y + direction.y * reach};
                Line(r, origin, {endpoint.x + side.x * width, endpoint.y + side.y * width},
                     255, 164, 72, 85);
                Line(r, origin, {endpoint.x - side.x * width, endpoint.y - side.y * width},
                     255, 164, 72, 85);
                Line(r, {endpoint.x + side.x * width, endpoint.y + side.y * width},
                        {endpoint.x - side.x * width, endpoint.y - side.y * width},
                     255, 164, 72, 85);
            }
            else
            {
                Line(r, origin, {origin.x + direction.x * reach,
                                 origin.y + direction.y * reach}, 245, 222, 75, 85);
            }
            SDL_SetRenderDrawBlendMode(r, old);
        }
    private:
        static void Line(SDL_Renderer* r, Point a, Point b,
                         Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha)
        {
            SDL_SetRenderDrawColor(r, red, green, blue, alpha);
            SDL_RenderLine(r, a.x, a.y, b.x, b.y);
        }
        static void Circle(SDL_Renderer* r, Point center, float radius,
                           Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha)
        {
            if (radius <= 0.0f) return;
            constexpr int Segments = 40;
            constexpr float Pi = 3.14159265f;
            for (int i=0; i<Segments; ++i)
            {
                const float a = 2.0f * Pi * static_cast<float>(i) / Segments;
                const float b = 2.0f * Pi * static_cast<float>(i+1) / Segments;
                Line(r, {center.x + radius * std::cos(a), center.y + radius * std::sin(a)},
                        {center.x + radius * std::cos(b), center.y + radius * std::sin(b)},
                     red, green, blue, alpha);
            }
        }
        static void DrawCone(SDL_Renderer* r, const Spell& s, bool)
        {
            const float reach = s.CurrentReach();
            const Point o = s.Center(), d = s.Direction(), n{-d.y,d.x};
            const float fullness = s.Limit() > 0 ? reach/s.Limit() : 0;
            const float edgeWidth = s.Width() * (0.12f + 0.88f * fullness);
            const Point end{o.x + d.x * reach,o.y + d.y * reach};
            for (int i=-6; i<=6; ++i)
            {
                const float fan = static_cast<float>(i)/6.0f;
                const Point p{end.x + n.x*fan*edgeWidth, end.y + n.y*fan*edgeWidth};
                Line(r,o,p,255, static_cast<Uint8>(126+(6-std::abs(i))*12),52,
                     static_cast<Uint8>(38+(6-std::abs(i))*10));
                const Point head{p.x-d.x*12.0f,p.y-d.y*12.0f};
                Line(r,head,p,255,221,91,210);
            }
            for (int edge=-1;edge<=1;edge+=2)
                Line(r,o,{end.x+n.x*edge*edgeWidth,end.y+n.y*edge*edgeWidth},
                     255,84,23,220);
            Circle(r,end,std::max(3.0f,reach*0.037f),255,210,76,185);
        }
        static void DrawNova(SDL_Renderer* r, const Spell& s, bool)
        {
            const float reach = s.CurrentReach();
            const Point center = s.Center();
            Circle(r,center,reach,153,231,255,225);
            Circle(r,center,std::max(1.0f,reach-8.0f),73,161,234,140);
            Circle(r,center,std::max(1.0f,reach*0.60f),211,250,255,90);
            for (int i=0;i<16;++i)
            {
                const float a = static_cast<float>(i)*0.392699082f;
                const Point at{center.x+std::cos(a)*reach,center.y+std::sin(a)*reach};
                const float spike=7.0f + (i%4)*3.0f;
                Line(r,at,{at.x+std::cos(a)*spike,at.y+std::sin(a)*spike},
                     214,247,255,200);
            }
        }
        static void DrawArc(SDL_Renderer* r, const Spell& s, bool)
        {
            const Point o=s.Center(),d=s.Direction(),n{-d.y,d.x};
            const float length=s.CurrentReach();
            if(length <= 0.001f)return;
            constexpr int Segments=18;
            Point prior=o;
            for(int i=1;i<=Segments;++i)
            {
                const float t=static_cast<float>(i)/Segments;
                const float jitter=std::sin(s.Elapsed()*63.0f+i*6.1f)*s.Width()*0.38f;
                const Point next{o.x+d.x*length*t+n.x*jitter,
                                 o.y+d.y*length*t+n.y*jitter};
                Line(r,prior,next,80,183,255,150);
                Line(r,prior,next,255,239,119,245);
                if(i%3==0)
                {
                    const Point fork{next.x+n.x*s.Width()*(i%2?1.0f:-1.0f),
                                     next.y+n.y*s.Width()*(i%2?1.0f:-1.0f)};
                    Line(r,next,fork,255,220,98,135);
                }
                prior=next;
            }
            Circle(r,prior,8.0f,255,245,136,205);
        }
    };
}
