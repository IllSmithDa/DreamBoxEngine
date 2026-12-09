#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace DreamBox
{
    // Dialogue state is deliberately independent from SDL, the game scene and
    // save files. That makes conversations testable and safe to expand later.
    class NpcConversationModel final
    {
    public:
        enum class QuestState { NotStarted, Gathering, Completed };
        enum class Page { Greeting, Quest, Village, QuestFinished,
                          MerchantStock, MerchantAdvice };
        enum class Action { Quest, Village, Browse, Advice, Accept,
                            ShowCoins, Back, Close };

        struct Choice
        {
            std::string label;
            Action action;
        };

        struct View
        {
            std::string title;
            std::string first;
            std::string second;
            std::vector<Choice> choices;
        };

        static constexpr int RequiredGold = 10;

        void Reset()
        {
            m_npcId = 0;
            m_kind.clear();
            m_gold = 0;
            m_page = Page::Greeting;
            m_isOpen = false;
            m_quests.clear();
        }

        bool Open(std::string_view type, std::uint64_t id, int goldCount)
        {
            if (type != "villager" && type != "shopkeeper") return false;
            m_kind = std::string(type);
            m_npcId = id;
            m_gold = std::max(0, goldCount);
            m_page = Page::Greeting;
            m_isOpen = true;
            return true;
        }

        bool IsOpen() const { return m_isOpen; }
        // Expose the active page for UI selection restoration.
        Page CurrentPage() const { return m_page; }
        void Close() { m_isOpen = false; }
        void SetGold(int count) { m_gold = std::max(0, count); }
        int Gold() const { return m_gold; }
        std::uint64_t NpcId() const { return m_npcId; }

        QuestState QuestFor(std::uint64_t id) const
        {
            const auto found = m_quests.find(id);
            return found == m_quests.end()
                ? QuestState::NotStarted : found->second;
        }

        View CurrentView() const
        {
            if (!m_isOpen) return {};
            if (m_kind == "shopkeeper") return MerchantView();
            return VillagerView();
        }

        // Returns true if a valid choice was activated. A close choice
        // sets IsOpen() to false, so callers can consume the same input frame.
        bool Choose(std::size_t index)
        {
            if (!m_isOpen) return false;
            const auto options = CurrentView().choices;
            if (index >= options.size()) return false;
            switch (options[index].action)
            {
            case Action::Quest: m_page = Page::Quest; break;
            case Action::Village: m_page = Page::Village; break;
            case Action::Browse: m_page = Page::MerchantStock; break;
            case Action::Advice: m_page = Page::MerchantAdvice; break;
            case Action::Accept:
                if (QuestFor(m_npcId) == QuestState::NotStarted)
                    m_quests[m_npcId] = QuestState::Gathering;
                m_page = Page::Quest;
                break;
            case Action::ShowCoins:
                if (QuestFor(m_npcId) == QuestState::Gathering &&
                    m_gold >= RequiredGold)
                {
                    m_quests[m_npcId] = QuestState::Completed;
                    m_page = Page::QuestFinished;
                }
                break;
            case Action::Back: m_page = Page::Greeting; break;
            case Action::Close: Close(); break;
            }
            return true;
        }

    private:
        View VillagerView() const
        {
            const QuestState quest = QuestFor(m_npcId);
            switch (m_page)
            {
            case Page::Quest:
                if (quest == QuestState::NotStarted)
                    return {"VILLAGER - A SMALL FAVOR",
                        "Could you gather 10 gold coins from the world?",
                        "Show them to me; you can keep every coin.",
                        {{"ACCEPT THE TASK", Action::Accept},
                         {"BACK", Action::Back},
                         {"GOODBYE", Action::Close}}};
                if (quest == QuestState::Completed)
                    return {"VILLAGER - THANK YOU",
                        "You helped our village by proving your courage!",
                        "Your work is complete. Keep those gold coins.",
                        {{"BACK", Action::Back},
                         {"GOODBYE", Action::Close}}};
                if (m_gold >= RequiredGold)
                    return {"VILLAGER - TASK READY",
                        "You have " + std::to_string(m_gold) + " gold coins. Wonderful!",
                        "Show me your collection to finish the task.",
                        {{"SHOW THE COINS", Action::ShowCoins},
                         {"BACK", Action::Back},
                         {"GOODBYE", Action::Close}}};
                return {"VILLAGER - GATHERING GOLD",
                    "Progress: " + std::to_string(m_gold) + " / " +
                        std::to_string(RequiredGold) + " gold coins.",
                    "Find more gold piles, then come talk to me.",
                    {{"BACK", Action::Back},
                     {"GOODBYE", Action::Close}}};
            case Page::QuestFinished:
                return {"VILLAGER - THANK YOU",
                    "That's plenty of gold. The task is complete!",
                    "Thank you, traveler. The coins are still yours.",
                    {{"BACK", Action::Back},
                     {"GOODBYE", Action::Close}}};
            case Page::Village:
                return {"VILLAGER - OUR HOME",
                    "Our village is small, but adventurers help it thrive.",
                    "Shopkeepers trade here, and gold lies beyond the paths.",
                    {{"BACK", Action::Back},
                     {"GOODBYE", Action::Close}}};
            default:
                return {"VILLAGER",
                    "Hello there! Welcome to our village.",
                    quest == QuestState::Completed
                        ? "Thanks again for helping us!"
                        : "Is there anything I can help you with?",
                    {{quest == QuestState::Completed
                          ? "ABOUT YOUR TASK" : "DO YOU NEED HELP?", Action::Quest},
                     {"ASK ABOUT THE VILLAGE", Action::Village},
                     {"GOODBYE", Action::Close}}};
            }
        }

        View MerchantView() const
        {
            switch (m_page)
            {
            case Page::MerchantStock:
                return {"SHOPKEEPER - SUPPLIES",
                    "I plan to stock potions and useful adventuring gear.",
                    "Buying and selling are not enabled in this phase.",
                    {{"BACK", Action::Back},
                     {"GOODBYE", Action::Close}}};
            case Page::MerchantAdvice:
                return {"SHOPKEEPER - ADVICE",
                    "Gold piles can be found around the dungeon floor.",
                    "You currently carry " + std::to_string(m_gold) +
                        " gold coins.",
                    {{"BACK", Action::Back},
                     {"GOODBYE", Action::Close}}};
            default:
                return {"SHOPKEEPER",
                    "Welcome to my shop, traveler!",
                    "You have " + std::to_string(m_gold) + " gold coins. How can I help?",
                    {{"BROWSE SUPPLIES", Action::Browse},
                     {"ASK ABOUT GOLD", Action::Advice},
                     {"GOODBYE", Action::Close}}};
            }
        }

        std::unordered_map<std::uint64_t, QuestState> m_quests;
        std::uint64_t m_npcId = 0;
        std::string m_kind;
        int m_gold = 0;
        Page m_page = Page::Greeting;
        bool m_isOpen = false;
    };
}
