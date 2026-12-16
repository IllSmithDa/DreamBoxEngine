#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Text.h"
#include "DreamBox/Skills/SkillRegistry.h"
#include "DreamBox/Skills/SkillSelection.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <array>
#include <memory>
#include <string>

namespace DreamBox
{
    // K opens a modal, all-purpose SKILLS screen. Magic is playable today;
    // melee and ranged share this category model for future expansion.
    // Never mutates the item bag or Spellbook; only changes the active cast.
    // Layout is designed for the current 1024x576 DreamBox gameplay viewport.
    class SkillMenu final
    {
    public:
        static void BeginSession(SDL_Renderer* renderer,
                                 const std::string& fontPath)
        {
            State& s = Get();
            s.renderer = renderer;
            s.font = fontPath;
            s.open = false;
            s.waitForKRelease = false;
            s.category = SkillCategory::Magic;
            s.row = 0;
            for (auto& label : s.labels) label = {};
        }
        static bool IsOpen() noexcept { return Get().open; }
        static void Open() noexcept
        {
            State& s = Get();
            s.open = true;
            // The key press that opened the menu must not also close it.
            s.waitForKRelease = true;
            s.category = SkillCategory::Magic;
            s.row = 0;
            const SpellId active = SkillSelection::Session().SelectedMagic();
            for (int row = 0; row < SkillRegistry::Count(SkillCategory::Magic); ++row)
            {
                const auto* skill = SkillRegistry::At(SkillCategory::Magic, row);
                if (skill && skill->spellId == active) s.row = row;
            }
        }
        static void Close() noexcept { Get().open = false; }

        static void HandleInput(const Input& input, const Spellbook& book)
        {
            State& s = Get();
            if (!s.open) return;
            if (!input.IsKeyDown(SDL_SCANCODE_K))
                s.waitForKRelease = false;
            const bool closeWithK = !s.waitForKRelease &&
                input.IsKeyPressed(SDL_SCANCODE_K);
            if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE) || closeWithK)
            {
                Close();
                return;
            }
            if (input.IsKeyPressed(SDL_SCANCODE_TAB) ||
                input.IsKeyPressed(SDL_SCANCODE_RIGHT))
                SetCategory(s, (static_cast<int>(s.category) + 1) % 3);
            else if (input.IsKeyPressed(SDL_SCANCODE_LEFT))
                SetCategory(s, (static_cast<int>(s.category) + 2) % 3);
            if (input.IsKeyPressed(SDL_SCANCODE_UP))
                s.row = (s.row + SkillRegistry::Count(s.category) - 1)
                      % SkillRegistry::Count(s.category);
            if (input.IsKeyPressed(SDL_SCANCODE_DOWN))
                s.row = (s.row + 1) % SkillRegistry::Count(s.category);
            if (input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
                input.IsKeyPressed(SDL_SCANCODE_KP_ENTER))
                Activate(s, book);
            if (!input.WasPointPressed()) return;
            const SDL_FPoint p = input.GetPointPosition();
            if (SDL_PointInRectFloat(&p, &CloseButton))
            {
                Close();
                return;
            }
            for (int tab = 0; tab < 3; ++tab)
            {
                const SDL_FRect r = TabRect(tab);
                if (SDL_PointInRectFloat(&p, &r))
                {
                    SetCategory(s, tab);
                    return;
                }
            }
            for (int row = 0; row < SkillRegistry::Count(s.category); ++row)
            {
                const SDL_FRect r = RowRect(row);
                if (SDL_PointInRectFloat(&p, &r))
                {
                    s.row = row;
                    Activate(s, book);
                    return;
                }
            }
        }

        static void Render(SDL_Renderer* renderer, const Spellbook& book)
        {
            const State& s = Get();
            if (!renderer || !s.open) return;
            SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            Fill(renderer, {0,0,1024,576}, 4,8,14,205);
            Fill(renderer, Panel, 23,34,48);
            Border(renderer, Panel, 102,135,165);
            Fill(renderer, {Panel.x,Panel.y,Panel.w,8}, 71,124,173);
            Label(0, "SKILLS & ABILITIES", 23, 512, 58);
            Label(1, "Choose a magic spell to bind to F. Melee and ranged skills are here too.",
                  11.0f, 512, 92);
            Fill(renderer, CloseButton, 58,77,99);
            Border(renderer, CloseButton, 132,163,187);
            Label(2,"X", 18, 881, 56);

            constexpr std::array<const char*,3> tabs{{"MAGIC","MELEE","RANGED"}};
            for (int tab = 0; tab < 3; ++tab)
            {
                const SDL_FRect r = TabRect(tab);
                const bool active = static_cast<int>(s.category) == tab;
                Fill(renderer,r, active?62:35,active?105:54,active?148:76);
                Border(renderer,r,active?158:87,active?199:114,active?232:144);
                Label(3+tab,tabs[tab],15.0f,r.x+r.w*0.5f,r.y+9);
            }

            Fill(renderer,{128,166,445,292},16,26,38);
            Border(renderer,{128,166,445,292},61,87,109);
            const int count = SkillRegistry::Count(s.category);
            for (int row = 0; row < count; ++row)
            {
                const auto* skill = SkillRegistry::At(s.category,row);
                if (!skill) continue;
                const SDL_FRect r = RowRect(row);
                const bool selected = s.row == row;
                const bool assigned = skill->category == SkillCategory::Magic &&
                    SkillSelection::Session().SelectedMagic() == skill->spellId;
                Fill(renderer,r,selected?56:31,selected?87:49,selected?117:69);
                Border(renderer,r,selected?163:73,selected?191:104,selected?219:132);
                Label(7+row*2,std::string(skill->name),15.5f,r.x+150,r.y+13);
                std::string status = "COMING LATER";
                if (skill->category == SkillCategory::Magic)
                    status = !book.CanCast(skill->spellId)?"LOCKED":
                        assigned?"ACTIVE - F":"CLICK OR ENTER TO EQUIP";
                else if (skill->implemented)
                    status = "READY - SPACE / SWORD REQUIRED";
                Label(8+row*2,status,10.5f,r.x+200,r.y+43);
            }

            Fill(renderer,{588,166,305,292},29,43,61);
            Border(renderer,{588,166,305,292},67,96,124);
            const auto* skill = SkillRegistry::At(s.category, s.row);
            if (skill)
            {
                Label(19,std::string(skill->name),17,740,189);
                Label(20,std::string(skill->description),12,740,233);
                if (skill->category == SkillCategory::Magic)
                {
                    const auto* def = SpellRegistry::Find(skill->spellId);
                    if (def)
                    {
                        Label(21,"MANA: " + std::to_string(def->stats.manaCost),13,740,300);
                        Label(22,"RANGE: " + std::to_string(static_cast<int>(def->stats.maxRange)),13,740,329);
                        Label(23,"CAST WITH F",13,740,366);
                        Label(24,"Status effects and upgrades: planned",10,740,414);
                    }
                }
                else if (skill->category == SkillCategory::Melee)
                {
                    Label(21,"SPACE: SWORD ATTACK",12,740,300);
                    Label(22,"More melee abilities: upcoming",11,740,341);
                }
                else
                {
                    Label(21,"Future bows and ranged skills",11,740,300);
                    Label(22,"Not available for casting yet",11,740,341);
                }
            }
            Label(25,"K / ESC: CLOSE    TAB: CATEGORY    UP/DOWN: SELECT    ENTER: EQUIP MAGIC",
                  11.0f,512,484);
            Label(26,"F casts active magic  |  SPACE uses equipped sword  |  I opens inventory",
                  10.0f,512,506);
            SDL_SetRenderDrawBlendMode(renderer, oldBlend);
        }

        static void RenderHud(SDL_Renderer* renderer)
        {
            if (!renderer || Get().open) return;
            const auto* def = SpellRegistry::Find(
                SkillSelection::Session().SelectedMagic());
            Label(29,std::string("F: ") + (def ? std::string(def->name) : "SPELL") +
                  "    K: SKILLS",11.0f,512.0f,13.0f);
        }

    private:
        struct LabelEntry
        {
            std::string content;
            float size = 0.0f;
            std::unique_ptr<Text> text;
        };
        struct State
        {
            SDL_Renderer* renderer = nullptr;
            std::string font;
            bool open = false;
            bool waitForKRelease = false;
            SkillCategory category = SkillCategory::Magic;
            int row = 0;
            std::array<LabelEntry,40> labels{};
        };
        static State& Get() { static State s; return s; }
        inline static constexpr SDL_FRect Panel{112,38,800,500};
        inline static constexpr SDL_FRect CloseButton{865,51,32,30};
        static SDL_FRect TabRect(int tab)
        {
            return {128.0f+tab*254.0f,118.0f,242.0f,36.0f};
        }
        static SDL_FRect RowRect(int row)
        {
            return {139.0f,178.0f+row*88.0f,423.0f,74.0f};
        }
        static void SetCategory(State& s, int n)
        {
            s.category = static_cast<SkillCategory>(n);
            s.row = 0;
        }
        static void Activate(const State& s, const Spellbook& book)
        {
            const SkillDefinition* skill = SkillRegistry::At(s.category,s.row);
            if (skill && skill->category == SkillCategory::Magic)
                SkillSelection::Session().SelectMagic(skill->spellId,book);
        }
        static void Fill(SDL_Renderer* r, SDL_FRect b,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha=255)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderFillRect(r,&b);
        }
        static void Border(SDL_Renderer* r, SDL_FRect b,
                           Uint8 red,Uint8 green,Uint8 blue)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,255);
            SDL_RenderRect(r,&b);
        }
        static void Label(std::size_t index,const std::string& content,
                          float size,float centerX,float topY)
        {
            State& s = Get();
            if (!s.renderer || s.font.empty() || index >= s.labels.size()) return;
            LabelEntry& item = s.labels[index];
            if (!item.text || item.content != content || item.size != size)
            {
                item.content = content;
                item.size = size;
                item.text = std::make_unique<Text>(s.renderer,s.font,size,content);
            }
            item.text->RenderCentered(s.renderer,centerX,topY);
        }
    };
}
