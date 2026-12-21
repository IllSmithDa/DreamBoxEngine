#include "DreamBox/Spells/SpellConceptCatalog.h"
#include "DreamBox/Skills/SkillSelection.h"

#include <cstdlib>
#include <iostream>

using namespace DreamBox;
static int checks=0;
static void Check(bool okay,const char* what)
{
    ++checks;
    if (!okay) { std::cerr << "FAIL: " << what << '\n'; std::exit(1); }
}

static_assert(SpellConceptCatalog::Valid());
static_assert(SpellConceptCatalog::TotalConcepts == 30);
static_assert(SpellRegistry::Valid());
static_assert(SpellConceptCatalog::At(SpellElement::Fire,0)->playableId == SpellId::Fireball);
static_assert(SpellConceptCatalog::At(SpellElement::Frost,0)->playableId == SpellId::IceShard);
static_assert(SpellConceptCatalog::At(SpellElement::Lightning,0)->playableId == SpellId::LightningBolt);
static_assert(SpellConceptCatalog::At(SpellElement::Fire,9)->playableId == SpellId::Count);
static_assert(SkillRegistry::Count(SkillCategory::Magic) == 3); // existing playable skills unchanged

int main()
{
    Spellbook book;
    book.Learn(SpellId::Fireball);
    book.Learn(SpellId::IceShard);
    book.Learn(SpellId::LightningBolt);
    book.Learn(SpellId::FlameWave);
    book.Learn(SpellId::FrostNova);
    book.Learn(SpellId::ArcLash);
    book.Learn(SpellId::Cinderfall);
    book.Learn(SpellId::IceBarrage);
    book.Learn(SpellId::Thunderburst);
    book.Learn(SpellId::InfernoWall);
    book.Learn(SpellId::CrystalPrison);
    book.Learn(SpellId::ChainSurge);
    auto& selected=SkillSelection::Session();
    selected.Reset();
    Check(SpellConceptCatalog::At(SpellElement::None,0)==nullptr,"No unknown school");
    Check(SpellConceptCatalog::At(SpellElement::Fire,-1)==nullptr,"No negative tier");
    Check(SpellConceptCatalog::At(SpellElement::Fire,10)==nullptr,"No eleventh tier");
    for (auto element: SpellConceptCatalog::Elements)
    {
        for (int i=0;i<10;++i)
        {
            const auto* c=SpellConceptCatalog::At(element,i);
            Check(c!=nullptr,"Concept exists");
            Check(c->tier==i+1,"Tier position correct");
            Check(!c->name.empty() && !c->description.empty(),"Visible text present");
            Check(c->powerIndex==(i+1)*10,"Obvious power ladder");
            Check(c->reachUnits>0 && c->areaRadiusUnits>0 && c->effectSeconds>0,
                  "Every concept has reach, area and lifetime");
            if (i>0)
            {
                const auto* p=SpellConceptCatalog::At(element,i-1);
                Check(c->reachUnits>p->reachUnits,"Reach grows");
                Check(c->areaRadiusUnits>p->areaRadiusUnits,"Area grows");
                Check(c->effectSeconds>p->effectSeconds,"Duration grows");
                Check(c->manaCost>p->manaCost,"Cost grows");
                const auto expected = element==SpellElement::Fire && i==2
                     ? SpellId::FlameWave : element==SpellElement::Fire && i==3
                     ? SpellId::Cinderfall : element==SpellElement::Fire && i==4
                     ? SpellId::InfernoWall : element==SpellElement::Frost && i==3
                     ? SpellId::FrostNova : element==SpellElement::Frost && i==4
                     ? SpellId::IceBarrage : element==SpellElement::Frost && i==5
                     ? SpellId::CrystalPrison : element==SpellElement::Lightning && i==2
                     ? SpellId::ArcLash : element==SpellElement::Lightning && i==4
                     ? SpellId::Thunderburst : element==SpellElement::Lightning && i==5
                     ? SpellId::ChainSurge : SpellId::Count;
                Check(c->playableId==expected,"Only selected concept experiments are castable");
                if (expected != SpellId::Count)
                {
                    Check(book.CanCast(expected),"Implemented experimental spell is learned");
                    Check(selected.SelectMagic(expected,book),"Can bind experimental spell");
                }
            }
            else
            {
                const auto* def=SpellRegistry::Find(c->playableId);
                Check(def && def->castImplemented,"Starter spell playable");
                Check(c->reachUnits==static_cast<int>(def->stats.maxRange),
                      "Starter reach derives from live registry");
                Check(c->areaRadiusUnits==static_cast<int>(def->stats.blastRadius),
                      "Starter area derives from live registry");
                Check(c->effectSeconds==def->stats.blastDuration,
                      "Starter lifetime derives from live registry");
                Check(c->manaCost==def->stats.manaCost,"Starter mana derives from registry");
                Check(book.CanCast(c->playableId),"Starter learned and castable");
                Check(selected.SelectMagic(c->playableId,book),"Starter can bind to F");
                Check(selected.SelectedMagic()==c->playableId,"Starter selected");
            }
        }
    }
    Check(!selected.SelectMagic(SpellId::Count,book),"Preview sentinel not castable");
    std::cout << "Phase16CSpellConceptTests: " << checks << " checks passed\n";
}
