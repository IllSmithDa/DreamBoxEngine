#include "DreamBox/Combat/BattlefieldSpellController.h"
#include "DreamBox/Enemies/EnemySystem.h"
#include "DreamBox/Items/Spellbook.h"
#include "DreamBox/Spells/SpellConceptCatalog.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace DreamBox;
static int checks=0;
static void Check(bool v,const char* label)
{
    ++checks;
    if(!v){ std::cerr << "FAIL: " << label << '\n'; std::exit(1); }
}
static bool Near(float x,float y,float eps=0.015f)
{ return std::abs(x-y) < eps; }
static_assert(SpellRegistry::Valid());
static_assert(SpellConceptCatalog::Valid());
static_assert(static_cast<int>(SpellId::InfernoWall)==10);
static_assert(static_cast<int>(SpellId::CrystalPrison)==11);
static_assert(static_cast<int>(SpellId::ChainSurge)==12);
static_assert(SpellRegistry::Catalog.size()==13);
static_assert(SpellRegistry::CountFor(SpellElement::Fire)==4);
static_assert(SpellRegistry::CountFor(SpellElement::Frost)==4);
static_assert(SpellRegistry::CountFor(SpellElement::Lightning)==4);

int main()
{
    auto& ctl = BattlefieldSpellController::Session();
    auto& mana = FireballSpellController::Session();
    auto& supports = SpellSupportLoadout::Session();
    Spellbook book;
    supports.Reset();
    Check(SpellConceptCatalog::At(SpellElement::Fire,4)->playableId==SpellId::InfernoWall,
          "Inferno Wall tier 5 selectable");
    Check(SpellConceptCatalog::At(SpellElement::Frost,5)->playableId==SpellId::CrystalPrison,
          "Crystal Prison tier 6 selectable");
    Check(SpellConceptCatalog::At(SpellElement::Lightning,5)->playableId==SpellId::ChainSurge,
          "Chain Surge tier 6 selectable");
    Check(SpellConceptCatalog::At(SpellElement::Fire,9)->playableId==SpellId::Count,
          "Unimplemented tier remains preview");
    Check(!ctl.Supports(SpellId::Fireball),"Other spell cannot use battlefield controller");
    for (auto spell:{SpellId::InfernoWall,SpellId::CrystalPrison,SpellId::ChainSurge})
    {
        ctl.Reset(); mana.Reset();
        const auto resolved=supports.Resolve(spell);
        Check(!book.CanCast(spell),"Spell must be learned");
        Check(book.Learn(spell),"New spell can be learned");
        Check(book.CanCast(spell),"Learned spell is implemented");
        Check(!ctl.Cast(spell,{10,10},{0,0},{120,10},true,resolved,mana),
              "Reject zero direction");
        Check(!ctl.Cast(spell,{10,10},{1,0},{120,10},false,resolved,mana),
              "Reject unlearned");
        Check(!ctl.Cast(spell,{10,10},{1,0},{120,10},true,resolved,mana,0),
              "Reject solid-blocked target");
        Check(mana.Mana()==100,"Failed cast did not spend MP");
        Check(ctl.Cast(spell,{10,10},{3,4},{510,710},true,resolved,mana,100),
              "Aiming produces bounded target");
        Check(Near(ctl.Target().x,70) && Near(ctl.Target().y,90),
              "Target clips to LOS ray");
        Check(ctl.Active(),"Cast running");
        Check(mana.Mana()==100-resolved.stats.manaCost,"MP spent once");
        Check(!ctl.Cast(spell,{10,10},{1,0},{50,10},true,resolved,mana),
              "Cannot recast active spell");
        int emitted=0;
        BattlefieldSpellController::Pulse pulse;
        for (int f=0;f<400;++f)
        {
            ctl.Update(0.01f);
            while (ctl.PopPulse(pulse))
            {
                ++emitted;
                Check(pulse.pattern!=BattlefieldSpellController::Pattern::None,
                      "Pulse retains spell type");
                Check(pulse.index==emitted-1,"Pulse emitted in order");
                Check(pulse.damage>0 && pulse.radius>0,"Live stats drive damage/area");
            }
        }
        Check(!ctl.Active(),"Effect eventually expires");
        Check(emitted==(spell==SpellId::InfernoWall?5:1),
              "Correct pulse count; no per-frame repeated damage");
        Check(!ctl.PopPulse(pulse),"Queue drains exactly once");
    }
    // Wall is a line perpendicular to direction with a narrow damaging width.
    BattlefieldSpellController::Pulse wall{
        BattlefieldSpellController::Pattern::InfernoWall,{100,100},{1,0},80,30,0};
    Check(BattlefieldSpellController::WallHits(wall,100,150),"Vertical wall hits");
    Check(!BattlefieldSpellController::WallHits(wall,135,150),"Wall has thickness bound");
    Check(!BattlefieldSpellController::WallHits(wall,100,195),"Wall has length bound");
    Check(BattlefieldSpellController::WallHits(wall,121,150,8),"Hitbox padding");
    BattlefieldSpellController::Pulse prison{
        BattlefieldSpellController::Pattern::CrystalPrison,{200,200},{1,0},60,48,0};
    Check(BattlefieldSpellController::PrisonHits(prison,245,200),"Prison radius applies");
    Check(!BattlefieldSpellController::PrisonHits(prison,300,200),"Prison area finite");
    auto& enemies=EnemySystem::Session();
    enemies.Reset();
    Check(enemies.SpawnSlime(1,5,5,32),"Slime for prison");
    const float initial=enemies.Enemies()[0].x;
    Check(enemies.RootInArea(initial,enemies.Enemies()[0].y,40,1.2f)==1,
          "Root affects enemy in area");
    const EnemyRect player{initial+150,enemies.Enemies()[0].y-10,16,20};
    for(int i=0;i<10;++i)
        enemies.Update(0.10f,player,[](const EnemyRect&){return false;},
                       [](int){return false;});
    Check(Near(enemies.Enemies()[0].x,initial),"Rooted Slime cannot pursue");
    for(int i=0;i<10;++i)
        enemies.Update(0.10f,player,[](const EnemyRect&){return false;},
                       [](int){return false;});
    Check(enemies.Enemies()[0].x>initial,"Slime resumes pursuit after root expires");
    Check(enemies.RootInArea(900,900,30,1.2f)==0,"Distant root doesn't affect enemy");

    enemies.Reset();
    Check(enemies.SpawnSlime(11,4,4,32),"Chain Slime A");
    Check(enemies.SpawnSlime(12,7,4,32),"Chain Slime B");
    Check(enemies.SpawnSlime(13,10,4,32),"Chain Slime C");
    Check(enemies.SpawnSlime(14,13,4,32),"Chain Slime D");
    Check(enemies.SpawnSlime(15,25,4,32),"Out-of-reach Slime E");
    const auto hits=enemies.ChainDamage(144,144,40,110,4,48);
    Check(hits.count==4,"Chain finds up to four distinct adjacent enemies");
    Check(Near(hits.points[0].x,144) && Near(hits.points[3].x,432),
          "Chain visits enemies in order");
    Check(enemies.Enemies()[0].health==12,"First enemy takes full damage");
    Check(enemies.Enemies()[1].health==20,"Second enemy takes reduced damage");
    Check(enemies.Enemies()[2].health==27,"Third enemy takes reduced damage");
    Check(enemies.Enemies()[3].health==34,"Fourth enemy takes reduced damage");
    Check(enemies.Enemies()[4].health==60,"Out-of-range Slime unaffected");
    Check(enemies.ChainDamage(900,900,40,110,4,48).count==0,
          "No phantom chains if target has no enemy");
    Check(enemies.ChainDamage(144,144,40,110,4,0).count==0,
          "Zero damage rejected");
    ctl.Reset(); mana.Reset();
    auto resolved=supports.Resolve(SpellId::ChainSurge);
    Check(ctl.Cast(SpellId::ChainSurge,{10,10},{1,0},{144,10},true,resolved,mana),
          "Chain Surge cast");
    ctl.RecordChain(hits.points,hits.count);
    Check(ctl.ChainCount()==4 && Near(ctl.ChainPoint(3).x,432),
          "Visual chain path matches actual targets");
    ctl.Reset(); mana.Reset();
    supports.Reset();
    Check(supports.Toggle(SpellId::InfernoWall,SpellSupportId::GreaterBlast),
          "Wall area can be enlarged");
    Check(supports.Toggle(SpellId::CrystalPrison,SpellSupportId::GreaterBlast),
          "Prison area can be enlarged");
    Check(supports.Toggle(SpellId::ChainSurge,SpellSupportId::GreaterBlast),
          "Chain acquisition area can be enlarged");
    Check(!supports.Toggle(SpellId::ChainSurge,SpellSupportId::MultipleProjectiles),
          "Non-projectile chain cannot use spread support");
    Check(supports.Resolve(SpellId::InfernoWall).stats.blastRadius>104,
          "Greater Blast changes actual wall reach");
    std::cout << "Phase17GBattlefieldSpellTests: " << checks << " checks passed\n";
}
