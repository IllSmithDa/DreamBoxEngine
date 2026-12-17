#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "DreamBox/Items/ItemBag.h"
#include "DreamBox/Spells/SpellSupports.h"

namespace DreamBox
{
    class FireballSpellController final
    {
    public:
        struct Point {float x=0.0f,y=0.0f;};
        struct Rect {float x=0.0f,y=0.0f,w=0.0f,h=0.0f;};
        enum class Direction {Down,Up,Left,Right};
        enum class Phase {Idle,Traveling,Exploding};
        static constexpr int MaxMana=100;
        static constexpr int ManaCost=SpellRegistry::Fireball().stats.manaCost;
        static constexpr int ManaPotionRestore=45;
        static constexpr float ManaRegenPerSecond=4.0f;
        static constexpr float Speed=SpellRegistry::Fireball().stats.travelSpeed;
        static constexpr float MaxDistance=SpellRegistry::Fireball().stats.maxRange;
        static constexpr float ProjectileRadius=SpellRegistry::Fireball().stats.projectileRadius;
        static constexpr float BlastDuration=SpellRegistry::Fireball().stats.blastDuration;
        static constexpr float MaxBlastRadius=SpellRegistry::Fireball().stats.blastRadius;
        static constexpr float CooldownSeconds=SpellRegistry::Fireball().stats.cooldownSeconds;
        static constexpr float MuzzleOffset=26.0f;
        static constexpr int MaxProjectiles=3;

        static FireballSpellController& Session(){static FireballSpellController s;return s;}
        void Reset()
        {
            m_parts={};m_count=1;m_stats=SpellRegistry::Fireball().stats;
            m_cooldown=0.0f;m_mana=static_cast<float>(MaxMana);
        }
        int Mana()const{return std::clamp(static_cast<int>(m_mana+0.001f),0,MaxMana);}
        int ProjectileCount()const{return m_count;}
        Phase CurrentPhase(int index=0)const{return Valid(index)?m_parts[index].phase:Phase::Idle;}
        Point Position(int index=0)const{return Valid(index)?m_parts[index].pos:Point{};}
        Point Heading(int index=0)const{return Valid(index)?m_parts[index].dir:Point{};}
        float DistanceTraveled(int index=0)const{return Valid(index)?m_parts[index].traveled:0.0f;}
        bool Active()const
        {
            for(int i=0;i<m_count;++i)if(CurrentPhase(i)!=Phase::Idle)return true;
            return false;
        }
        float Cooldown()const{return m_cooldown;}
        float BlastProgress(int index=0)const
        {
            return Valid(index)&&m_stats.blastDuration>0.0f?
                std::clamp(m_parts[index].elapsed/m_stats.blastDuration,0.0f,1.0f):0.0f;
        }
        float BlastRadius(int index=0)const
        {
            const float p=BlastProgress(index);
            return m_stats.projectileRadius+(m_stats.blastRadius-m_stats.projectileRadius)*
                (1.0f-(1.0f-p)*(1.0f-p));
        }
        bool TrySpendMana(int cost,float cooldownSeconds)
        {
            if(cost<0||Active()||m_cooldown>0.0f||m_mana<static_cast<float>(cost))return false;
            m_mana-=static_cast<float>(cost);
            m_cooldown=std::max(0.0f,cooldownSeconds);
            return true;
        }
        // Legacy cardinal-direction API is retained for existing callers/tests.
        bool Cast(Point center,Direction facing,bool learned)
        {
            return Cast(center,Unit(facing),learned,
                {SpellRegistry::Fireball().stats,1,0.0f});
        }
        bool Cast(Point center,Direction facing,bool learned,const ResolvedSpell& resolved)
        {
            return Cast(center,Unit(facing),learned,resolved);
        }

        // Phase 17B: 360-degree aim for mouse/touch/controller input adapters.
        // Aim is a VECTOR, not a world-space target. Normalized before use.
        bool Cast(Point center,Point aim,bool learned)
        {
            return Cast(center,aim,learned,
                {SpellRegistry::Fireball().stats,1,0.0f});
        }
        bool Cast(Point center,Point aim,bool learned,const ResolvedSpell& resolved)
        {
            const float lengthSquared=aim.x*aim.x+aim.y*aim.y;
            if(!std::isfinite(lengthSquared)||lengthSquared<0.000001f)
                return false; // Bad input never consumes MP.
            const float inverseLength=1.0f/std::sqrt(lengthSquared);
            const Point unit{aim.x*inverseLength,aim.y*inverseLength};
            if(!learned||!SpellRegistry::Fireball().castImplemented||
                !TrySpendMana(resolved.stats.manaCost,resolved.stats.cooldownSeconds))return false;
            m_stats=resolved.stats;
            m_count=std::clamp(resolved.projectileCount,1,MaxProjectiles);
            m_parts={};
            for(int i=0;i<m_count;++i)
            {
                const float angle=m_count==1?0.0f:
                    (static_cast<float>(i)-(static_cast<float>(m_count)-1)*0.5f)*resolved.spreadRadians;
                const float c=std::cos(angle),s=std::sin(angle);
                auto& p=m_parts[i];p.dir={unit.x*c-unit.y*s,unit.x*s+unit.y*c};
                p.pos={center.x+p.dir.x*MuzzleOffset,center.y+p.dir.y*MuzzleOffset};
                p.phase=Phase::Traveling;
            }
            return true;
        }
        template<class Blocked>void Update(float deltaTime,Blocked&& blocked)
        {
            if(!(deltaTime>0.0f))return;
            const float dt=std::min(deltaTime,0.20f);
            m_cooldown=std::max(0.0f,m_cooldown-dt);
            m_mana=std::min(static_cast<float>(MaxMana),m_mana+dt*ManaRegenPerSecond);
            for(int i=0;i<m_count;++i)
            {
                auto& p=m_parts[i];
                if(p.phase==Phase::Exploding)
                {
                    p.elapsed+=dt;
                    if(p.elapsed>=m_stats.blastDuration){p.phase=Phase::Idle;p.elapsed=0.0f;}
                    continue;
                }
                if(p.phase!=Phase::Traveling)continue;
                float remaining=std::min(m_stats.travelSpeed*dt,m_stats.maxRange-p.traveled);
                while(remaining>0.00001f)
                {
                    const float step=std::min(5.0f,remaining);
                    const Point next{p.pos.x+p.dir.x*step,p.pos.y+p.dir.y*step};
                    const float radius=m_stats.projectileRadius;
                    const Rect hit{next.x-radius,next.y-radius,2.0f*radius,2.0f*radius};
                    if(blocked(hit)){p.phase=Phase::Exploding;p.elapsed=0.0f;break;}
                    p.pos=next;p.traveled+=step;remaining-=step;
                }
                if(p.phase==Phase::Traveling && p.traveled>=m_stats.maxRange-0.0001f)
                {p.phase=Phase::Exploding;p.elapsed=0.0f;}
            }
        }
        bool UseManaPotion(ItemBag& bag)
        {
            if(m_mana>=static_cast<float>(MaxMana)-0.0001f||
                !bag.Remove(CatalogItemId::ManaPotion,1))return false;
            m_mana=std::min(static_cast<float>(MaxMana),m_mana+ManaPotionRestore);
            return true;
        }
    private:
        struct Part {Phase phase=Phase::Idle;Point pos{},dir{};float traveled=0.0f,elapsed=0.0f;};
        std::array<Part,MaxProjectiles> m_parts{};
        int m_count=1;
        SpellStats m_stats=SpellRegistry::Fireball().stats;
        float m_cooldown=0.0f,m_mana=static_cast<float>(MaxMana);
        bool Valid(int i)const{return i>=0&&i<m_count;}
        static Point Unit(Direction d)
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
