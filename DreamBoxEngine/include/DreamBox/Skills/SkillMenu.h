#pragma once

#include "DreamBox/Input.h"
#include "DreamBox/Text.h"
#include "DreamBox/Skills/SkillRegistry.h"
#include "DreamBox/Skills/SkillSelection.h"
#include "DreamBox/Spells/SpellConceptCatalog.h"
#include "DreamBox/Spells/SpellSupports.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace DreamBox
{
    // Phase 16C: browsable 10-tier elemental design previews in the existing
    // unified K menu. Three extra non-projectile experiments can now be cast.
    // All remaining concepts are still previews.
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
            s.element = SpellElement::Fire;
            s.row = 0;
            s.supportsView = false;
            s.supportRow = 0;
            SpellSupportLoadout::Session().Reset();
            for (auto& label : s.labels) label = {};
        }

        static bool IsOpen() noexcept { return Get().open; }

        static void Open() noexcept
        {
            State& s = Get();
            s.open = true;
            s.waitForKRelease = true;
            s.category = SkillCategory::Magic;
            s.row = 0;
            s.supportsView = false;
            s.supportRow = 0;
            // Initial Magic tab follows the currently assigned playable spell.
            if (const auto* def = SpellRegistry::Find(
                    SkillSelection::Session().SelectedMagic()))
                if (IsSupportedElement(def->element)) s.element = def->element;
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

            if (s.category == SkillCategory::Magic &&
                input.IsKeyPressed(SDL_SCANCODE_S))
            {
                ToggleSupportView(s);
                return;
            }

            if (input.IsKeyPressed(SDL_SCANCODE_TAB) ||
                input.IsKeyPressed(SDL_SCANCODE_RIGHT))
                SetCategory(s, (static_cast<int>(s.category) + 1) % 3);
            else if (input.IsKeyPressed(SDL_SCANCODE_LEFT))
                SetCategory(s, (static_cast<int>(s.category) + 2) % 3);

            // Fast elemental navigation, without changing world movement keys.
            if (s.category == SkillCategory::Magic)
            {
                if (input.IsKeyPressed(SDL_SCANCODE_1)) SetElement(s,0);
                if (input.IsKeyPressed(SDL_SCANCODE_2)) SetElement(s,1);
                if (input.IsKeyPressed(SDL_SCANCODE_3)) SetElement(s,2);
            }

            const int count = s.category == SkillCategory::Magic
                ? SpellConceptCatalog::TiersPerElement
                : SkillRegistry::Count(s.category);
            if (s.supportsView && s.category == SkillCategory::Magic)
            {
                if (input.IsKeyPressed(SDL_SCANCODE_UP))
                    s.supportRow = (s.supportRow+2)%3;
                if (input.IsKeyPressed(SDL_SCANCODE_DOWN))
                    s.supportRow = (s.supportRow+1)%3;
                if (input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
                    input.IsKeyPressed(SDL_SCANCODE_KP_ENTER))
                    ToggleChosenSupport(s,book);
            }
            else
            {
            if (count > 0)
            {
                if (input.IsKeyPressed(SDL_SCANCODE_UP))
                    s.row = (s.row + count - 1) % count;
                if (input.IsKeyPressed(SDL_SCANCODE_DOWN))
                    s.row = (s.row + 1) % count;
            }
            if (input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
                input.IsKeyPressed(SDL_SCANCODE_KP_ENTER))
                Activate(s, book);

            }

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
                    SetCategory(s,tab);
                    return;
                }
            }

            if (s.category == SkillCategory::Magic)
            {
                for (int tab = 0; tab < 3; ++tab)
                {
                    const SDL_FRect r = ElementTabRect(tab);
                    if (SDL_PointInRectFloat(&p,&r))
                    {
                        SetElement(s,tab);
                        return;
                    }
                }
                if (!s.supportsView && SDL_PointInRectFloat(&p,&PreviousPage))
                {
                    s.row = 0;
                    return;
                }
                if (!s.supportsView && SDL_PointInRectFloat(&p,&NextPage))
                {
                    s.row = 5;
                    return;
                }
            }
            if (s.category == SkillCategory::Magic &&
                SDL_PointInRectFloat(&p, &SupportButton))
            {
                ToggleSupportView(s);
                return;
            }
            if (s.category == SkillCategory::Magic && s.supportsView)
            {
                for (int i=0;i<3;++i)
                {
                    const SDL_FRect r = SupportRowRect(i);
                    if (SDL_PointInRectFloat(&p,&r))
                    {
                        s.supportRow=i;
                        ToggleChosenSupport(s,book);
                        return;
                    }
                }
                // While supports are open, do not interpret clicks in the
                // concept list as support choices.
                return;
            }
            const int first = s.category == SkillCategory::Magic
                ? PageStart(s.row) : 0;
            const int visible = s.category == SkillCategory::Magic
                ? RowsPerPage : SkillRegistry::Count(s.category);
            for (int i = 0; i < visible; ++i)
            {
                const int row = first + i;
                if (row >= count) break;
                const SDL_FRect r = RowRect(i);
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
            Fill(renderer,{0,0,1024,576},4,8,14,205);
            Fill(renderer,Panel,23,34,48);
            Border(renderer,Panel,102,135,165);
            Fill(renderer,{Panel.x,Panel.y,Panel.w,8},71,124,173);
            Label(0,"SKILLS & ABILITIES",23,512,54);
            Label(1,"Browse 30 spells; three experimental area spells are now playable.",
                  10.5f,512,90);
            Fill(renderer,CloseButton,58,77,99);
            Border(renderer,CloseButton,132,163,187);
            Label(2,"X",18,881,56);

            constexpr std::array<const char*,3> tabs{{"MAGIC","MELEE","RANGED"}};
            for (int tab=0; tab<3; ++tab)
            {
                const SDL_FRect r=TabRect(tab);
                const bool active=static_cast<int>(s.category)==tab;
                Fill(renderer,r,active?62:35,active?105:54,active?148:76);
                Border(renderer,r,active?158:87,active?199:114,active?232:144);
                Label(3+tab,tabs[tab],15.0f,r.x+r.w*0.5f,r.y+9);
            }

            if (s.category == SkillCategory::Magic)
                DrawMagic(renderer,s,book);
            else
                DrawOther(renderer,s);

            Label(33,"K / ESC: CLOSE   TAB: CATEGORY   1/2/3: ELEMENT   S: SUPPORTS",
                  10.3f,512,481);
            Label(34,"UP/DOWN: BROWSE   ENTER: EQUIP/TOGGLE   F: CAST   SPACE: SWORD",
                  10.3f,512,506);
            SDL_SetRenderDrawBlendMode(renderer,oldBlend);
        }

        static void RenderHud(SDL_Renderer* renderer)
        {
            if (!renderer || Get().open) return;
            const auto* def=SpellRegistry::Find(
                SkillSelection::Session().SelectedMagic());
            const auto selected=SkillSelection::Session().SelectedMagic();
            const auto config=SpellSupportLoadout::Session().Resolve(selected);
            Label(35,std::string("F: ") +
                  (def?std::string(def->name):"SPELL") + "  ["+
                  std::to_string(config.stats.manaCost)+" MP]    K: SKILLS",
                  11.0f,512.0f,13.0f);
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
            SpellElement element = SpellElement::Fire;
            int row = 0;
            bool supportsView = false;
            int supportRow = 0;
            std::array<LabelEntry,48> labels{};
        };
        static State& Get() { static State s; return s; }

        static constexpr int RowsPerPage = 5;
        inline static constexpr SDL_FRect Panel{112,38,800,500};
        inline static constexpr SDL_FRect CloseButton{865,51,32,30};
        inline static constexpr SDL_FRect PreviousPage{146,429,156,27};
        inline static constexpr SDL_FRect NextPage{399,429,156,27};
        inline static constexpr SDL_FRect SupportButton{628,425,221,30};
        static constexpr SDL_FRect SupportRowRect(int row)
        {return {607.0f,247.0f+static_cast<float>(row)*49.0f,264.0f,44.0f};}
        static constexpr SDL_FRect TabRect(int tab)
        { return {128.0f + tab*254.0f,118.0f,242.0f,36.0f}; }
        static constexpr SDL_FRect ElementTabRect(int tab)
        { return {139.0f + tab*142.0f,164.0f,139.0f,31.0f}; }
        static constexpr SDL_FRect RowRect(int visibleRow)
        { return {139.0f,209.0f + visibleRow*42.0f,423.0f,37.0f}; }
        static constexpr int PageStart(int row)
        { return (row / RowsPerPage) * RowsPerPage; }
        static constexpr bool IsSupportedElement(SpellElement e)
        { return e == SpellElement::Fire || e == SpellElement::Frost ||
                 e == SpellElement::Lightning; }

        static void SetElement(State& s,int tab)
        {
            if (tab < 0 || tab >= SpellConceptCatalog::ElementCount) return;
            s.element = SpellConceptCatalog::Elements[tab];
            s.row = 0;
            s.supportRow = 0;
        }
        static void SetCategory(State& s,int tab)
        {
            if (tab < 0 || tab > 2) return;
            s.category=static_cast<SkillCategory>(tab);
            s.row=0;
            s.supportsView = false;
        }
        static void ToggleSupportView(State& s)
        {
            if (s.category != SkillCategory::Magic) return;
            s.supportsView = !s.supportsView;
            s.supportRow = 0;
            // Supports act on the currently highlighted playable spell.
            // For a concept-only row, use the school's tier-one spell.
        }
        static SpellId ElementStarter(SpellElement e)
        {
            const auto* entry=SpellConceptCatalog::At(e,0);
            return entry ? entry->playableId : SpellId::Count;
        }
        static SpellId SelectedSupportSpell(const State& s)
        {
            const auto* entry=SpellConceptCatalog::At(s.element,s.row);
            return entry && entry->playableId != SpellId::Count
                 ? entry->playableId : ElementStarter(s.element);
        }
        static void ToggleChosenSupport(const State& s,const Spellbook& book)
        {
            const SpellId id=SelectedSupportSpell(s);
            if (!book.CanCast(id))return;
            SpellSupportLoadout::Session().Toggle(
                id,static_cast<SpellSupportId>(s.supportRow));
        }
        static void Activate(const State& s,const Spellbook& book)
        {
            if (s.category != SkillCategory::Magic) return;
            const auto* entry=SpellConceptCatalog::At(s.element,s.row);
            if (entry && entry->playableId != SpellId::Count)
                SkillSelection::Session().SelectMagic(entry->playableId,book);
        }

        static void DrawMagic(SDL_Renderer* renderer,const State& s,
                              const Spellbook& book)
        {
            constexpr std::array<const char*,3> names{{"FIRE","FROST","LIGHTNING"}};
            for (int tab=0; tab<3; ++tab)
            {
                const SDL_FRect r=ElementTabRect(tab);
                const bool active=s.element==SpellConceptCatalog::Elements[tab];
                const std::array<Uint8,3> tint= tab==0
                    ? std::array<Uint8,3>{175,86,52}
                    : tab==1 ? std::array<Uint8,3>{73,139,179}
                             : std::array<Uint8,3>{169,147,63};
                Fill(renderer,r,active?tint[0]:35,active?tint[1]:54,
                     active?tint[2]:76);
                Border(renderer,r,active?211:87,active?211:114,active?204:144);
                Label(6+tab,names[tab],12,r.x+r.w*0.5f,r.y+8);
            }

            Fill(renderer,{128,202,445,258},16,26,38);
            Border(renderer,{128,202,445,258},61,87,109);
            const int first=PageStart(s.row);
            for (int i=0;i<RowsPerPage;++i)
            {
                const auto* c=SpellConceptCatalog::At(s.element,first+i);
                if (!c) continue;
                const SDL_FRect r=RowRect(i);
                const bool highlighted=s.row==first+i;
                const bool equipped=c->playableId!=SpellId::Count &&
                    SkillSelection::Session().SelectedMagic()==c->playableId;
                Fill(renderer,r,highlighted?56:31,highlighted?87:49,
                     highlighted?117:69);
                Border(renderer,r,highlighted?163:73,highlighted?191:104,
                       highlighted?219:132);
                Label(10+i*2,"T"+TierText(c->tier)+"  "+std::string(c->name),
                      12.6f,r.x+177,r.y+7);
                Label(11+i*2,equipped?"ACTIVE":
                      (c->playableId!=SpellId::Count ?
                       (book.CanCast(c->playableId)?"READY":"UNLEARNED"):
                       "CONCEPT"),10,r.x+365,r.y+10);
            }
            Fill(renderer,PreviousPage,first==0?32:49,first==0?44:71,
                 first==0?58:95);
            Fill(renderer,NextPage,first==5?32:49,first==5?44:71,
                 first==5?58:95);
            Border(renderer,PreviousPage,70,103,127);
            Border(renderer,NextPage,70,103,127);
            Label(20,"<  TIERS 1-5",11.0f,224,435);
            Label(21,"TIERS 6-10  >",11.0f,475,435);
            Label(9,"PAGE "+std::to_string(first/5+1)+" / 2",9.5f,355,436);

            Fill(renderer,{588,164,305,296},29,43,61);
            Border(renderer,{588,164,305,296},67,96,124);
            if (s.supportsView)
            {
                DrawSupports(renderer,s,book);
                return;
            }
            const auto* c=SpellConceptCatalog::At(s.element,s.row);
            if (!c) return;
            Label(22,std::string(c->name),17.0f,740,182);
            Label(23,"TIER "+TierText(c->tier)+" / 10  -  "+
                  (c->playableId!=SpellId::Count ?
                   (book.CanCast(c->playableId)?"PLAYABLE":"UNLEARNED"):
                   "CONCEPT ONLY"),10.5f,740,209);
            Label(24,std::string(c->description),10.4f,740,235);
            Label(25,"FORM: "+std::string(c->form),10.4f,740,254);
            Label(26,"RELATIVE POWER: "+std::to_string(c->powerIndex)+" / 100",
                  10.5f,740,282);
            Fill(renderer,{610,305,261,9},17,28,39);
            const float portion=261.0f*static_cast<float>(c->powerIndex)/100.0f;
            if (s.element==SpellElement::Fire)
                Fill(renderer,{610,305,portion,9},235,121,58);
            else if (s.element==SpellElement::Frost)
                Fill(renderer,{610,305,portion,9},87,183,227);
            else
                Fill(renderer,{610,305,portion,9},229,197,73);
            Label(27,"REACH: "+std::to_string(c->reachUnits)+" units",
                  12,740,324);
            Label(28,"AOE: ~"+std::to_string(c->areaRadiusUnits)+" units",
                  12,740,345);
            Label(29,"DURATION: "+Seconds(c->effectSeconds)+" s",
                  12,740,366);
            Label(30,"MANA: "+std::to_string(c->manaCost)+" MP",
                  12,740,387);
            Label(31,std::string(c->signature),10.3f,740,412);
            // Supports are edited for the starter skill in each school.
            Fill(renderer,SupportButton,44,72,100);
            Border(renderer,SupportButton,98,151,192);
            const auto id=SelectedSupportSpell(s);
            const int used=SpellSupportLoadout::Session().UsedSlots(id);
            Label(32,"S: SUPPORTS ["+std::to_string(used)+" / 2]",
                  11.2f,739,432);
        }

        static void DrawSupports(SDL_Renderer* renderer,const State& s,
                                 const Spellbook& book)
        {
            const SpellId id=SelectedSupportSpell(s);
            const auto* spell=SpellRegistry::Find(id);
            const auto& loadout=SpellSupportLoadout::Session();
            const auto resolved=loadout.Resolve(id);
            Label(22,"SPELL SUPPORTS",17,740,182);
            Label(23,spell?std::string(spell->name):"NONE",12.5f,740,209);
            Label(24,"SLOTS "+std::to_string(loadout.UsedSlots(id))+" / 2   MP: "+
                std::to_string(resolved.stats.manaCost),11,740,227);
            for(int i=0;i<3;++i)
            {
                const auto& support=SpellSupportRegistry::Catalog[i];
                const bool compatible=book.CanCast(id)&&
                    SpellSupportRegistry::Compatible(id,support.id);
                const bool equipped=loadout.Equipped(id,support.id);
                const SDL_FRect r=SupportRowRect(i);
                Fill(renderer,r,s.supportRow==i?55:31,
                     s.supportRow==i?85:49,s.supportRow==i?115:69);
                Border(renderer,r,equipped?111:70,equipped?207:104,
                       equipped?169:131);
                Label(36+i*2,std::string(support.name)+
                    (equipped?" [ON]":compatible?" [OFF]":" [N/A]"),
                    10.6f,739,r.y+4);
                Label(37+i*2,std::string(support.description),9.4f,739,r.y+23);
            }
            Label(42,"Enter / click: toggle selected support",10.2f,740,400);
            Fill(renderer,SupportButton,44,72,100);
            Border(renderer,SupportButton,98,151,192);
            Label(32,"S: BACK TO SPELL",11.2f,739,432);
        }

        static void DrawOther(SDL_Renderer* renderer,const State& s)
        {
            Fill(renderer,{128,164,445,296},16,26,38);
            Border(renderer,{128,164,445,296},61,87,109);
            const int count=SkillRegistry::Count(s.category);
            for (int i=0;i<count && i<RowsPerPage;++i)
            {
                const auto* skill=SkillRegistry::At(s.category,i);
                if (!skill) continue;
                const SDL_FRect r=RowRect(i);
                Fill(renderer,r,s.row==i?56:31,s.row==i?87:49,
                     s.row==i?117:69);
                Border(renderer,r,s.row==i?163:73,s.row==i?191:104,
                       s.row==i?219:132);
                Label(10+i*2,std::string(skill->name),13,r.x+200,r.y+7);
                Label(11+i*2,skill->implemented?"READY":"COMING LATER",
                      10,r.x+365,r.y+10);
            }
            Fill(renderer,{588,164,305,296},29,43,61);
            Border(renderer,{588,164,305,296},67,96,124);
            const auto* skill=SkillRegistry::At(s.category,s.row);
            if (!skill) return;
            Label(22,std::string(skill->name),17,740,186);
            Label(24,std::string(skill->description),11,740,229);
            Label(27,s.category==SkillCategory::Melee?
                  "SPACE: SWORD ATTACK":"BOW SHOT: FUTURE",12,740,312);
            Label(28,s.category==SkillCategory::Melee?
                  "More melee skills will be added":"Ranged skills will be added",11,740,353);
        }

        static std::string TierText(int tier)
        { return tier < 10 ? "0"+std::to_string(tier) : std::to_string(tier); }
        static std::string Seconds(float seconds)
        {
            const int hundredths=static_cast<int>(seconds*100.0f+0.5f);
            const int whole=hundredths/100;
            const int fraction=hundredths%100;
            return std::to_string(whole)+"."+
                   (fraction<10?"0":"")+std::to_string(fraction);
        }
        static void Fill(SDL_Renderer* r,SDL_FRect b,
                         Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha=255)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,alpha);
            SDL_RenderFillRect(r,&b);
        }
        static void Border(SDL_Renderer* r,SDL_FRect b,
                           Uint8 red,Uint8 green,Uint8 blue)
        {
            SDL_SetRenderDrawColor(r,red,green,blue,255);
            SDL_RenderRect(r,&b);
        }
        static void Label(std::size_t index,const std::string& content,
                          float size,float centerX,float topY)
        {
            State& s=Get();
            if (!s.renderer || s.font.empty() || index>=s.labels.size()) return;
            LabelEntry& item=s.labels[index];
            if (!item.text || item.content!=content || item.size!=size)
            {
                item.content=content;
                item.size=size;
                item.text=std::make_unique<Text>(s.renderer,s.font,size,content);
            }
            item.text->RenderCentered(s.renderer,centerX,topY);
        }
    };
}
