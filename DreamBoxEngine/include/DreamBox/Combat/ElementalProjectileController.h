#pragma once
#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Spells/SpellSupports.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace DreamBox
{
    class ElementalProjectileController final
    {
    public:
        using Point=FireballSpellController::Point;
        using Rect=FireballSpellController::Rect;
        using Direction=FireballSpellController::Direction;
        enum class Phase {Idle,Traveling,Impact};
        static constexpr int MaxProjectiles=3;
        static ElementalProjectileController& Session()
        {static ElementalProjectileController s;return s;}
        void Reset()noexcept
        {
            m_parts={};m_count=1;m_id=SpellId::IceShard;
            m_stats=SpellRegistry::Find(m_id)->stats;
        }
        int ProjectileCount()const noexcept{return m_count;}
        Phase CurrentPhase(int i=0)const noexcept{return Valid(i)?m_parts[i].phase:Phase::Idle;}
        bool Active()const noexcept
        {
            for(int i=0;i<m_count;++i)if(m_parts[i].phase!=Phase::Idle)return true;
            return false;
        }
        SpellId CurrentSpell()const noexcept{return m_id;}
        Point Position(int i=0)const noexcept{return Valid(i)?m_parts[i].pos:Point{};}
        Point Heading(int i=0)const noexcept{return Valid(i)?m_parts[i].dir:Point{};}
        float DistanceTraveled(int i=0)const noexcept{return Valid(i)?m_parts[i].traveled:0.0f;}
        float Elapsed(int i=0)const noexcept{return Valid(i)?m_parts[i].elapsed:0.0f;}
        float ImpactRadius()const noexcept{return m_stats.blastRadius;}
        float ImpactProgress(int i=0)const noexcept
        {
            return Valid(i)&&m_stats.blastDuration>0.0f?
                std::clamp(m_parts[i].elapsed/m_stats.blastDuration,0.0f,1.0f):1.0f;
        }
        // Existing directional API remains valid for old tests and call sites.
        bool Cast(SpellId id,Point center,Direction facing,bool learned,FireballSpellController& mana)
        {
            const auto* def=SpellRegistry::Find(id);
            return def&&Cast(id,center,Unit(facing),learned,mana,{def->stats,1,0.0f});
        }
        bool Cast(SpellId id,Point center,Direction facing,bool learned,
                  FireballSpellController& mana,const ResolvedSpell& resolved)
        {
            return Cast(id,center,Unit(facing),learned,mana,resolved);
        }

        // Phase 17B: arbitrary 2D aiming direction shared with Fireball.
        bool Cast(SpellId id,Point center,Point aim,bool learned,FireballSpellController& mana)
        {
            const auto* def=SpellRegistry::Find(id);
            return def&&Cast(id,center,aim,learned,mana,{def->stats,1,0.0f});
        }
        bool Cast(SpellId id,Point center,Point aim,bool learned,
                  FireballSpellController& mana,const ResolvedSpell& resolved)
        {
            const float lengthSquared=aim.x*aim.x+aim.y*aim.y;
            if(!std::isfinite(lengthSquared)||lengthSquared<0.000001f)return false;
            const float inv=1.0f/std::sqrt(lengthSquared);
            const Point unit{aim.x*inv,aim.y*inv};
            const auto* def=SpellRegistry::Find(id);
            if(!learned||Active()||mana.Active()||!def||!def->castImplemented||
                (id!=SpellId::IceShard&&id!=SpellId::LightningBolt)||
                def->form!=SpellForm::Projectile||
                !mana.TrySpendMana(resolved.stats.manaCost,resolved.stats.cooldownSeconds))return false;
            m_id=id;m_stats=resolved.stats;
            m_count=std::clamp(resolved.projectileCount,1,MaxProjectiles);
            m_parts={};
            for(int i=0;i<m_count;++i)
            {
                const float angle=m_count==1?0.0f:
                    (static_cast<float>(i)-(static_cast<float>(m_count)-1)*0.5f)*resolved.spreadRadians;
                const float c=std::cos(angle),s=std::sin(angle);
                auto& p=m_parts[i];p.dir={unit.x*c-unit.y*s,unit.x*s+unit.y*c};
                p.pos={center.x+p.dir.x*FireballSpellController::MuzzleOffset,
                       center.y+p.dir.y*FireballSpellController::MuzzleOffset};
                p.phase=Phase::Traveling;
            }
            return true;
        }
        template<class Blocked>void Update(float deltaTime,Blocked&& blocked)
        {
            if(!(deltaTime>0.0f)||!Active())return;
            const float dt=std::min(deltaTime,0.20f);
            for(int i=0;i<m_count;++i)
            {
                auto& p=m_parts[i];
                if(p.phase==Phase::Impact)
                {
                    p.elapsed+=dt;
                    if(p.elapsed>=m_stats.blastDuration)p.phase=Phase::Idle;
                    continue;
                }
                if(p.phase!=Phase::Traveling)continue;
                p.elapsed+=dt;
                float remaining=std::min(m_stats.travelSpeed*dt,m_stats.maxRange-p.traveled);
                while(remaining>0.00001f)
                {
                    const float step=std::min(5.0f,remaining);
                    const Point next{p.pos.x+p.dir.x*step,p.pos.y+p.dir.y*step};
                    const float r=m_stats.projectileRadius;
                    const Rect hit{next.x-r,next.y-r,2.0f*r,2.0f*r};
                    if(blocked(hit)){p.phase=Phase::Impact;p.elapsed=0.0f;break;}
                    p.pos=next;p.traveled+=step;remaining-=step;
                }
                if(p.phase==Phase::Traveling && p.traveled>=m_stats.maxRange-0.0001f)
                {p.phase=Phase::Impact;p.elapsed=0.0f;}
            }
        }
    private:
        struct Part{Phase phase=Phase::Idle;Point pos{},dir{};float traveled=0.0f,elapsed=0.0f;};
        std::array<Part,MaxProjectiles> m_parts{};
        int m_count=1;
        SpellId m_id=SpellId::IceShard;
        SpellStats m_stats=SpellRegistry::Find(SpellId::IceShard)->stats;
        bool Valid(int i)const noexcept{return i>=0&&i<m_count;}
        static Point Unit(Direction d)noexcept
        {
            switch(d)
            {
            case Direction::Up:return {0,-1};
            case Direction::Left:return {-1,0};
            case Direction::Right:return {1,0};
            case Direction::Down:default:return {0,1};
            }
        }
    };
}
