#pragma once

#include "DreamBox/Combat/CombatFeedback.h"
#include "DreamBox/Text.h"
#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_render.h>
#include <algorithm>
#include <array>
#include <memory>
#include <string>

namespace DreamBox
{
    // Phase 17C: a compact 1024x576-safe combat HUD. Uses the existing
    // Montserrat Text wrapper and SDL3 rectangles; no new texture assets.
    class CombatHudRenderer final
    {
    public:
        static void BeginSession(SDL_Renderer* renderer,
                                 const std::string& fontPath)
        {
            auto& s = Get();
            s.renderer = renderer;
            s.font = fontPath;
            for (auto& entry : s.labels) entry = {};
        }

        static void Render(SDL_Renderer* renderer,
                           int hp, int maxHp, int mp, int maxMp,
                           int hpPotions, int mpPotions,
                           int selectedSpellCost,
                           const CombatFeedback& feedback)
        {
            if (!renderer) return;
            SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

            Fill(renderer, {9,8,218,89}, 18,28,41,225);
            Fill(renderer, {11,10,214,85}, 42,56,73,230);

            const float hpRatio=CombatFeedback::FillFraction(hp,maxHp);
            const float mpRatio=CombatFeedback::FillFraction(mp,maxMp);
            const bool lowHealth=CombatFeedback::LowHealth(hp,maxHp);
            const bool lowMana=CombatFeedback::CannotAffordSpell(mp,selectedSpellCost);
            Bar(renderer, 15, 30, 205, 11, hpRatio,
                lowHealth ? 255 : 208, lowHealth ? 96 : 70, 77);
            Bar(renderer, 15, 60, 205, 11, mpRatio,
                lowMana ? 100 : 79, lowMana ? 127 : 156, 239);

            Label(0,"HP  " + std::to_string(std::max(0,hp)) + " / " +
                  std::to_string(std::max(0,maxHp)),11,117,13);
            Label(1,"MP  " + std::to_string(std::max(0,mp)) + " / " +
                  std::to_string(std::max(0,maxMp)) +
                  "   [" + std::to_string(std::max(0,selectedSpellCost)) + " TO CAST]",
                  10.3f,117,43);
            Label(2,"H: HP x" + std::to_string(std::max(0,hpPotions)) +
                  "    M: MP x" + std::to_string(std::max(0,mpPotions)),10,117,76);

            if (feedback.Visible())
            {
                const auto tone=feedback.Tone();
                const bool danger=tone==CombatNoticeTone::Danger;
                const bool warning=tone==CombatNoticeTone::Warning;
                Fill(renderer,{12,105,252,27},19,30,43,234);
                Fill(renderer,{12,105,4,27},danger ? 237 : warning ? 244 : 80,
                     danger ? 75 : warning ? 174 : 190,
                     danger ? 78 : warning ? 70 : 129);
                Label(3,feedback.Message(),10.6f,139,112);
            }
            else if (hp <= 0)
            {
                Label(3,"ZERO HP - COMBAT TEST",10,139,108);
            }
            else if (lowHealth)
            {
                Label(3,"LOW HEALTH!  H: POTION",10,139,108);
            }
            else if (lowMana)
            {
                Label(3,"LOW MANA!  M: POTION",10,139,108);
            }
            // Don't let the old toast linger on screen behind resource alerts.
            SDL_SetRenderDrawBlendMode(renderer, oldBlend);
        }

    private:
        struct LabelEntry
        {
            std::string textValue;
            float fontSize = 0.0f;
            std::unique_ptr<Text> object;
        };
        struct State
        {
            SDL_Renderer* renderer = nullptr;
            std::string font;
            std::array<LabelEntry,4> labels{};
        };
        static State& Get() { static State state; return state; }

        static void Label(std::size_t i,const std::string& content,
                          float size,float centerX,float topY)
        {
            auto& s=Get();
            if (i>=s.labels.size() || !s.renderer || s.font.empty()) return;
            auto& label=s.labels[i];
            if (!label.object || label.textValue!=content || label.fontSize!=size)
            {
                label.textValue=content;
                label.fontSize=size;
                label.object=std::make_unique<Text>(s.renderer,s.font,size,content);
            }
            label.object->RenderCentered(s.renderer,centerX,topY);
        }
        static void Fill(SDL_Renderer* r, const SDL_FRect& bounds,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha=255)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderFillRect(r,&bounds);
        }
        static void Bar(SDL_Renderer* r,float x,float y,float width,float height,
                        float ratio,Uint8 red,Uint8 green,Uint8 blue)
        {
            Fill(r,{x,y,width,height},12,19,28);
            Fill(r,{x+2,y+2,(width-4)*std::clamp(ratio,0.0f,1.0f),height-4},
                 red,green,blue);
        }
    };
}
