#include "DreamBox/NpcConversationModel.h"
#include <cassert>
#include <string>

using DreamBox::NpcConversationModel;

static std::size_t Find(const NpcConversationModel& model,
                        const std::string& label)
{
    const auto view = model.CurrentView();
    for (std::size_t i = 0; i < view.choices.size(); ++i)
        if (view.choices[i].label == label) return i;
    assert(false && "Missing conversation option");
    return 0;
}

int main()
{
    NpcConversationModel model;
    assert(!model.Open("barrel", 99, 10));
    assert(model.Open("villager", 5, 0));
    assert(model.Choose(Find(model, "DO YOU NEED HELP?")));
    assert(model.Choose(Find(model, "ACCEPT THE TASK")));
    assert(model.QuestFor(5) == NpcConversationModel::QuestState::Gathering);
    assert(model.CurrentView().first.find("0 / 10") != std::string::npos);
    assert(!model.Choose(9));
    model.SetGold(5);
    assert(model.CurrentView().first.find("5 / 10") != std::string::npos);
    model.SetGold(10);
    assert(model.Choose(Find(model, "SHOW THE COINS")));
    assert(model.QuestFor(5) == NpcConversationModel::QuestState::Completed);
    assert(model.Gold() == 10); // The task observes, never spends, coins.
    model.Close();
    assert(model.Open("villager", 5, 0));
    assert(model.QuestFor(5) == NpcConversationModel::QuestState::Completed);
    assert(model.Open("villager", 6, 0));
    assert(model.QuestFor(6) == NpcConversationModel::QuestState::NotStarted);
    assert(model.Open("shopkeeper", 7, 25));
    assert(model.CurrentView().second.find("25 gold") != std::string::npos);
    assert(model.Choose(Find(model, "BROWSE SUPPLIES")));
    assert(model.CurrentView().second.find("not enabled") != std::string::npos);
    assert(model.Choose(Find(model, "BACK")));
    assert(model.Choose(Find(model, "ASK ABOUT GOLD")));
    assert(model.CurrentView().second.find("25 gold") != std::string::npos);
    assert(model.Choose(Find(model, "GOODBYE")));
    assert(!model.IsOpen());
    model.Reset();
    assert(model.QuestFor(5) == NpcConversationModel::QuestState::NotStarted);
}
