#include "DreamBox/Spells/SpellSupports.h"
#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Combat/ElementalProjectileController.h"
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace DreamBox;
static int checks=0;
static void Check(bool yes,const char* msg)
{
    ++checks;
    if(!yes){std::cerr<<"FAIL "<<msg<<"\n";std::exit(1);}
}
static bool Near(float a,float b,float eps=0.08f){return std::fabs(a-b)<eps;}
static_assert(SpellSupportRegistry::Compatible(SpellId::Fireball,SpellSupportId::GreaterBlast));
static_assert(!SpellSupportRegistry::Compatible(SpellId::IceShard,SpellSupportId::GreaterBlast));
static_assert(SpellSupportRegistry::Compatible(SpellId::LightningBolt,SpellSupportId::MultipleProjectiles));
int main()
{
    auto& mods=SpellSupportLoadout::Session();
    mods.Reset();
    for(const SpellId id:{SpellId::Fireball,SpellId::IceShard,SpellId::LightningBolt})
    {
        const auto base=SpellRegistry::Find(id)->stats;
        const auto original=mods.Resolve(id);
        Check(original.projectileCount==1,"Single shot default");
        Check(original.stats.manaCost==base.manaCost,"No mana change without supports");
        Check(Near(original.stats.travelSpeed,base.travelSpeed),"No speed change default");
        Check(mods.Toggle(id,SpellSupportId::FasterProjectiles),"Fast support equip");
        Check(mods.Equipped(id,SpellSupportId::FasterProjectiles),"Equipped support visible");
        Check(mods.UsedSlots(id)==1,"One slot consumed");
        Check(Near(mods.Resolve(id).stats.travelSpeed,base.travelSpeed*1.35f),"Live speed modifier");
        Check(mods.Resolve(id).stats.manaCost>base.manaCost,"Mana cost multiplier");
        Check(mods.Toggle(id,SpellSupportId::MultipleProjectiles),"Multi support equip");
        const auto multi=mods.Resolve(id);
        Check(multi.projectileCount==3 && multi.spreadRadians>0.0f,"Three shot fan");
        Check(mods.UsedSlots(id)==2,"Two slots filled");
        Check(multi.stats.manaCost>base.manaCost,"Combo costs more mana");
        if(id==SpellId::Fireball)
            Check(!mods.Toggle(id,SpellSupportId::GreaterBlast),"Third support forbidden");
        else
            Check(!mods.Toggle(id,SpellSupportId::GreaterBlast),"Blast incompatible");
        Check(mods.Toggle(id,SpellSupportId::FasterProjectiles),"Remove support");
        Check(!mods.Equipped(id,SpellSupportId::FasterProjectiles),"Removal state");
        Check(Near(mods.Resolve(id).stats.travelSpeed,base.travelSpeed),"Removal restores speed");
        Check(mods.Toggle(id,SpellSupportId::MultipleProjectiles),"Remove other support");
        Check(mods.UsedSlots(id)==0,"Slots empty");
    }
    Check(!mods.Toggle(SpellId::HealingLight,SpellSupportId::FasterProjectiles),"No prototype supports");
    Check(!mods.Toggle(SpellId::Count,SpellSupportId::FasterProjectiles),"No invalid spell ID");
    Check(!mods.Toggle(SpellId::Fireball,SpellSupportId::Count),"No invalid support ID");

    // AOE works only for Fireball's currently Area-tagged definition.
    Check(mods.Toggle(SpellId::Fireball,SpellSupportId::GreaterBlast),"Fire blast support");
    auto boosted=mods.Resolve(SpellId::Fireball);
    Check(Near(boosted.stats.blastRadius,56.0f*1.45f),"Blast grows 45 percent");
    Check(boosted.stats.manaCost==26,"Blast costs 26 MP");
    auto& fire=FireballSpellController::Session();
    const auto clear=[](const FireballSpellController::Rect&){return false;};
    fire.Reset();
    Check(fire.Cast({250,250},FireballSpellController::Direction::Right,true,boosted),"Cast boosted Fireball");
    Check(fire.Mana()==74,"Enhanced cost spent once");
    for(int i=0;i<50 && fire.CurrentPhase()==FireballSpellController::Phase::Traveling;++i)
        fire.Update(0.08f,clear);
    Check(fire.CurrentPhase()==FireballSpellController::Phase::Exploding,"Enhanced Fireball explodes");
    fire.Update(0.25f,clear);
    Check(fire.BlastRadius()>56.0f,"Expanded blast visible");

    // Three independent Fireballs; center path blocked, outer two survive.
    mods.Reset();
    Check(mods.Toggle(SpellId::Fireball,SpellSupportId::MultipleProjectiles),"Fire multi enabled");
    fire.Reset();
    Check(fire.Cast({100,100},FireballSpellController::Direction::Right,true,
                    mods.Resolve(SpellId::Fireball)),"Triple fire cast");
    Check(fire.ProjectileCount()==3,"Fire controller owns three projectiles");
    Check(fire.Mana()==70,"Triple Fire costs 30 MP once");
    Check(fire.Heading(0).y < fire.Heading(1).y &&
          fire.Heading(1).y < fire.Heading(2).y,"Left-center-right fan orientations");
    const auto narrowWall=[](const FireballSpellController::Rect& r)
    {return r.x>=180.0f && r.y<104.0f && r.y+r.h>96.0f;};
    for(int i=0;i<12;++i)fire.Update(0.025f,narrowWall);
    Check(fire.CurrentPhase(1)==FireballSpellController::Phase::Exploding,
          "Center projectile strikes narrow obstruction");
    Check(fire.CurrentPhase(0)==FireballSpellController::Phase::Traveling &&
          fire.CurrentPhase(2)==FireballSpellController::Phase::Traveling,
          "Side projectiles continue independently");
    Check(fire.Active(),"Spell remains active while sides travel");
    for(int i=0;i<100 && fire.Active();++i)fire.Update(0.1f,clear);
    Check(!fire.Active(),"All three projectiles expire independently");

    // Frost and lightning resolve the same supports from independent loadouts.
    auto& elem=ElementalProjectileController::Session();
    for(SpellId id:{SpellId::IceShard,SpellId::LightningBolt})
    {
        fire.Reset();elem.Reset();mods.Reset();
        Check(mods.Toggle(id,SpellSupportId::FasterProjectiles),"Elemental speed selected");
        Check(mods.Toggle(id,SpellSupportId::MultipleProjectiles),"Elemental fan selected");
        const auto r=mods.Resolve(id);
        Check(elem.Cast(id,{100,100},FireballSpellController::Direction::Up,true,fire,r),
              "Elemental triple cast");
        Check(elem.ProjectileCount()==3,"Elemental controller has three");
        Check(fire.Mana()==100-r.stats.manaCost,"Elemental spends MP once");
        elem.Update(0.1f,clear);
        Check(Near(elem.DistanceTraveled(1),r.stats.travelSpeed*0.1f),
              "Elemental travel actually boosted");
        Check(elem.Position(0).x!=elem.Position(1).x,"Elemental visual separation");
        for(int i=0;i<100 && elem.Active();++i)elem.Update(0.1f,clear);
        Check(!elem.Active(),"All elemental bullets eventually expire");
    }
    // Live spell edits do not rewrite an in-flight cast.
    fire.Reset();mods.Reset();
    Check(mods.Toggle(SpellId::Fireball,SpellSupportId::FasterProjectiles),"Set fast for snapshot");
    auto fast=mods.Resolve(SpellId::Fireball);
    Check(fire.Cast({100,100},FireballSpellController::Direction::Down,true,fast),"Snapshot cast");
    Check(mods.Toggle(SpellId::Fireball,SpellSupportId::FasterProjectiles),"Remove fast mid-flight");
    fire.Update(0.1f,clear);
    Check(Near(fire.DistanceTraveled(),fast.stats.travelSpeed*0.1f),"Flight uses cast-time snapshot");
    std::cout<<"Phase16DSupportTests: "<<checks<<" checks passed\n";
}
