#include "DreamBox/Combat/CombatFeedback.h"
#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/PlayerVitals.h"
#include "DreamBox/Items/ItemBag.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

using namespace DreamBox;

namespace
{
    int checks = 0;
    void Check(bool condition, const char* description)
    {
        ++checks;
        if (!condition)
        {
            std::cerr << "FAIL: " << description << '\n';
            std::exit(EXIT_FAILURE);
        }
    }
}

int main()
{
    auto& notice = CombatFeedback::Session();
    notice.Reset();
    Check(!notice.Visible(), "No notice initially");
    Check(notice.Message().empty(), "Message reset");
    Check(CombatFeedback::FillFraction(50,100)==0.5f,"Half resource bar");
    Check(CombatFeedback::FillFraction(-30,100)==0.0f,"Negative resource clamps");
    Check(CombatFeedback::FillFraction(150,100)==1.0f,"Above maximum clamps");
    Check(CombatFeedback::FillFraction(25,0)==0.0f,"Zero maximum safe");
    Check(CombatFeedback::FillFraction(25,-1)==0.0f,"Negative maximum safe");
    Check(CombatFeedback::LowHealth(25,100),"Critical HP threshold inclusive");
    Check(!CombatFeedback::LowHealth(26,100),"Over threshold not low");
    Check(!CombatFeedback::LowHealth(0,100),"Zero HP is distinct condition");
    Check(CombatFeedback::CannotAffordSpell(19,20),"Spell cost exceeds mana");
    Check(!CombatFeedback::CannotAffordSpell(20,20),"Exact cost is affordable");
    Check(!CombatFeedback::CannotAffordSpell(0,0),"Free cast affordable");

    notice.Post("NOT ENOUGH MANA",CombatNoticeTone::Warning,1.25f);
    Check(notice.Visible(),"Notification visible after posting");
    Check(notice.Tone()==CombatNoticeTone::Warning,"Notification severity");
    Check(notice.Message()=="NOT ENOUGH MANA","Message text");
    notice.Update(0.50f);
    Check(notice.Visible(),"Notice persists under TTL");
    Check(std::fabs(notice.TimeRemaining()-0.75f)<0.0001f,"Notice countdown");
    notice.Update(std::numeric_limits<float>::quiet_NaN());
    Check(notice.Visible(),"NaN time ignored");
    notice.Update(-1.0f);
    Check(notice.Visible(),"Negative time ignored");
    notice.Update(0.75f);
    Check(!notice.Visible(),"Notice expires");
    Check(notice.Message().empty(),"Expired text cleared");
    notice.Post("HEALED",CombatNoticeTone::Success,50.0f);
    Check(notice.TimeRemaining()==5.0f,"TTL upper bounded");
    notice.Post("",CombatNoticeTone::Info);
    Check(notice.Message()=="HEALED","Empty message ignored");
    notice.Reset();
    Check(!notice.Visible(),"New scene clears alerts");

    ItemBag bag(10);
    auto& hp=PlayerVitals::Session();
    auto& mp=FireballSpellController::Session();
    hp.Reset();
    mp.Reset();
    Check(hp.Health()==PlayerVitals::MaxHealth,"HP initially full");
    Check(mp.Mana()==FireballSpellController::MaxMana,"MP initially full");
    Check(!hp.UseHealthPotion(bag),"No HP potion spent at full HP");
    Check(!mp.UseManaPotion(bag),"No MP potion spent at full MP");
    Check(bag.Add(CatalogItemId::HealthPotion,2),"Add health potions");
    Check(bag.Add(CatalogItemId::ManaPotion,2),"Add mana potions");
    Check(hp.Damage(60),"Enemy deals damage");
    Check(hp.Health()==40,"HP decreases");
    Check(hp.UseHealthPotion(bag),"Quick health potion uses same bag");
    Check(hp.Health()==75,"Quick HP restores 35");
    Check(bag.Count(CatalogItemId::HealthPotion)==1,"Quick HP consumed one potion");
    Check(hp.UseHealthPotion(bag),"Second HP potion works");
    Check(hp.Health()==100,"HP healing clamped at max");
    Check(bag.Count(CatalogItemId::HealthPotion)==0,"HP potions depleted");
    Check(!hp.UseHealthPotion(bag),"HP potion cannot consume at full HP");
    Check(mp.TrySpendMana(60,0.0f),"Spend mana for spells");
    Check(mp.Mana()==40,"Mana decreases by cost");
    Check(mp.UseManaPotion(bag),"Quick mana potion restores");
    Check(mp.Mana()==85,"Mana potion restores 45");
    Check(bag.Count(CatalogItemId::ManaPotion)==1,"One mana potion consumed");
    Check(mp.UseManaPotion(bag),"Mana potion clamps at 100");
    Check(mp.Mana()==100,"Mana never overfills");
    Check(bag.Count(CatalogItemId::ManaPotion)==0,"Second mana potion consumed");
    Check(!mp.UseManaPotion(bag),"Full mana does not consume an item");
    Check(mp.TrySpendMana(20,0.0f),"Mana spend after potion");
    mp.Update(1.0f,[](const FireballSpellController::Rect&){return false;});
    Check(mp.Mana()>=80,"Regeneration still enabled");
    Check(mp.Mana()<=100,"Regeneration does not overfill");

    std::cout << "Phase 17C combat feedback & shared potion model: "
              << checks << " checks passed\n";
}
