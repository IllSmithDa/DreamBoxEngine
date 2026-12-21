#include "DreamBox/Combat/AdvancedConceptSpellController.h"
#include "DreamBox/Enemies/EnemySystem.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Spells/SpellConceptCatalog.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace DreamBox;
static int checks = 0;
static void Check(bool passed,const char* name)
{
    ++checks;
    if(!passed){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
}
static bool Near(float a,float b,float tolerance=.001f)
{ return std::abs(a-b)<tolerance; }

int main()
{
    static_assert(SpellRegistry::Valid());
    static_assert(SpellConceptCatalog::Valid());
    static_assert(SpellRegistry::CountFor(SpellElement::Fire)==3);
    static_assert(SpellRegistry::CountFor(SpellElement::Frost)==3);
    static_assert(SpellRegistry::CountFor(SpellElement::Lightning)==3);
    static_assert(static_cast<int>(SpellId::ArcLash)==6);
    static_assert(static_cast<int>(SpellId::Cinderfall)==7);
    static_assert(static_cast<int>(SpellId::IceBarrage)==8);
    static_assert(static_cast<int>(SpellId::Thunderburst)==9);
    static_assert(SpellRegistry::Catalog.size()==10);
    Check(SpellRegistry::Find(SpellId::Firebolt)==SpellRegistry::Find(SpellId::Fireball),
          "Firebolt alias survives");
    Check(SpellConceptCatalog::TotalConcepts==30,"Same 30 concepts");
    Check(SpellConceptCatalog::At(SpellElement::Fire,3)->playableId==SpellId::Cinderfall,
          "Cinderfall selectable in tier 4");
    Check(SpellConceptCatalog::At(SpellElement::Frost,4)->playableId==SpellId::IceBarrage,
          "Ice Barrage selectable in tier 5");
    Check(SpellConceptCatalog::At(SpellElement::Lightning,4)->playableId==SpellId::Thunderburst,
          "Thunderburst selectable in tier 5");
    Check(SpellConceptCatalog::At(SpellElement::Lightning,9)->playableId==SpellId::Count,
          "Tier 10 still preview only");

    Spellbook book;
    auto& mana=FireballSpellController::Session();
    auto& ctl=AdvancedConceptSpellController::Session();
    auto& mods=SpellSupportLoadout::Session();
    mods.Reset();
    for (auto id:{SpellId::Cinderfall,SpellId::IceBarrage,SpellId::Thunderburst})
    {
        mana.Reset();ctl.Reset();
        auto resolved=mods.Resolve(id);
        Check(!book.CanCast(id),"Unlearned concept not castable");
        Check(book.Learn(id),"Can learn new concept");
        Check(book.CanCast(id),"Learned and implemented");
        Check(AdvancedConceptSpellController::Supports(id),"Advanced controller supports new spell");
        Check(!ctl.Cast(id,{50,50},{0,0},{90,90},true,resolved,mana),
              "Reject zero aim");
        Check(!ctl.Cast(id,{50,50},{1,0},{90,90},false,resolved,mana),
              "Reject unlearned cast");
        Check(!ctl.Cast(id,{50,50},{1,0},{90,90},true,resolved,mana,0),
              "Reject blocked zero-range target");
        Check(mana.Mana()==100,"No mana spent for failed casts");
        Check(ctl.Cast(id,{50,50},{3,4},{800,1000},true,resolved,mana,75),
              "Targeted cast with clipping");
        Check(ctl.Active(),"New spell active");
        Check(mana.Mana()==100-resolved.stats.manaCost,"Mana charged once");
        Check(Near(ctl.Target().x,95),"Clipped target X");
        Check(Near(ctl.Target().y,110),"Clipped target Y");
        Check(!ctl.Cast(id,{50,50},{1,0},{90,90},true,resolved,mana),
              "No overlapping advanced casts");
        Check(ctl.Progress()==0.0f,"Starts at time zero");
        int count=0;
        AdvancedConceptSpellController::Pulse pulse;
        for(int frame=0;frame<300;++frame)
        {
            ctl.Update(.01f);
            while(ctl.PopPulse(pulse))
            {
                ++count;
                Check(pulse.damage>0,"Damage from registry");
                Check(pulse.outerRadius>0,"Positive blast size");
                Check(pulse.index==count-1,"Pulses in sequence");
                if (pulse.innerRadius == 0.0f)
                    Check(AdvancedConceptSpellController::PulseHits(
                        pulse,pulse.center.x,pulse.center.y),
                        "Solid impact covers its center");
            }
        }
        Check(!ctl.Active(),"Spell visuals expire");
        Check(count==(id==SpellId::Cinderfall ? 4 :
                     id==SpellId::IceBarrage ? 5 : 3),
              "Correct number of distinct impacts");
        Check(!ctl.PopPulse(pulse),"Events consumed exactly once");
    }

    mana.Reset();ctl.Reset();
    const auto c=mods.Resolve(SpellId::Cinderfall);
    Check(ctl.Cast(SpellId::Cinderfall,{0,0},{1,0},{250,0},true,c,mana),
          "Cinderfall target at mouse point");
    Check(Near(ctl.Target().x,250),"Cinderfall uses mouse distance");
    Check(!AdvancedConceptSpellController::PulseHits(
        { {250,0},20,0,10,0,AdvancedConceptSpellController::Pattern::Cinderfall },
        300,0),"Cinderfall impact range limited");
    ctl.Reset();mana.Reset();mods.Reset();
    Check(mods.Toggle(SpellId::Cinderfall,SpellSupportId::GreaterBlast),
          "Greater Blast supported for ground-area spells");
    Check(mods.Toggle(SpellId::IceBarrage,SpellSupportId::GreaterBlast),
          "Greater Blast supported for ice area");
    Check(mods.Toggle(SpellId::Thunderburst,SpellSupportId::GreaterBlast),
          "Greater Blast supported for thunder nova");
    Check(!mods.Toggle(SpellId::Thunderburst,SpellSupportId::MultipleProjectiles),
          "Don't claim projectile spread for a non-projectile controller");
    Check(mods.Resolve(SpellId::Cinderfall).stats.blastRadius>c.stats.blastRadius,
          "Support increases impact area");
    Check(mods.Resolve(SpellId::Cinderfall).stats.manaCost>c.stats.manaCost,
          "Support increases MP cost");
    Check(ctl.Cast(SpellId::Cinderfall,{100,100},{1,0},{200,100},true,
                   mods.Resolve(SpellId::Cinderfall),mana),
          "Cinderfall casts with support");
    Check(Near(ctl.Radius(),88*1.45f),"Resolved radius used by actual spell");

    // Enemy integration: a single pulse hits a slime once, while the next
    // pulse may hit it again. This is NOT continuous damage every frame.
    auto& enemy=EnemySystem::Session();
    enemy.Reset();
    Check(enemy.SpawnSlime(1,6,3,32),"Slime spawned");
    AdvancedConceptSpellController::Pulse hit{{208,112},34,0,20,0,
        AdvancedConceptSpellController::Pattern::Cinderfall};
    enemy.BeginSpellCast();
    Check(enemy.SpellShapeDamage(hit.damage,[&](float x,float y,float r){
        return AdvancedConceptSpellController::PulseHits(hit,x,y,r);})==1,
        "First impact hits slime");
    Check(enemy.SpellShapeDamage(hit.damage,[&](float x,float y,float r){
        return AdvancedConceptSpellController::PulseHits(hit,x,y,r);})==0,
        "Repeated frame doesn't hit again");
    enemy.BeginSpellCast();
    Check(enemy.SpellShapeDamage(hit.damage,[&](float x,float y,float r){
        return AdvancedConceptSpellController::PulseHits(hit,x,y,r);})==1,
        "Second pulse may damage again");
    Check(enemy.Enemies()[0].health==20,"Twice exactly twenty damage");

    // Thunderburst: annular later pulses don't repeatedly hit enemies
    // already close to the impact center.
    AdvancedConceptSpellController::Pulse ring{{100,100},60,37,45,1,
        AdvancedConceptSpellController::Pattern::Thunderburst};
    Check(!AdvancedConceptSpellController::PulseHits(ring,100,100,0),
          "Outer shock ring excludes center");
    Check(AdvancedConceptSpellController::PulseHits(ring,145,100,3),
          "Shock ring reaches enemy at correct distance");
    Check(!AdvancedConceptSpellController::PulseHits(ring,180,100,0),
          "Shock ring has finite reach");

    mana.Reset();ctl.Reset();mods.Reset();
    const auto ice=mods.Resolve(SpellId::IceBarrage);
    Check(!ctl.Cast(SpellId::IceBarrage,{0,0},{1,0},{100,0},true,ice,mana,
                    std::numeric_limits<float>::infinity()),
          "Reject invalid world ray");
    Check(mana.Mana()==100,"Invalid world ray never spends mana");
    std::cout<<"Phase17FAdvancedConceptSpellsTests: "<<checks<<" checks passed\n";
}
