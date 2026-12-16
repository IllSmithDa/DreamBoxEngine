#include "DreamBox/EditorObjectPalette.h"

#include "DreamBox/Input.h"
#include "DreamBox/Text.h"
#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/TerrainMap.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <unordered_set>
#include <utility>

namespace DreamBox
{
    namespace
    {
        constexpr SDL_FRect BrowserWindow{155.0f, 83.0f, 970.0f, 570.0f};
        constexpr SDL_FRect SidebarBrowse{1005.0f, 475.0f, 200.0f, 49.0f};
        // Same bounds are shared by rendering and click hit-testing.
        constexpr SDL_FRect SidebarPreview{1063.0f, 262.0f, 80.0f, 80.0f};
        constexpr SDL_FRect SearchField{200.0f, 156.0f, 880.0f, 43.0f};
        constexpr SDL_FRect ClearSearchButton{1036.0f, 163.0f, 32.0f, 29.0f};
        constexpr SDL_FRect PrevButton{746.0f, 582.0f, 90.0f, 36.0f};
        constexpr SDL_FRect NextButton{849.0f, 582.0f, 90.0f, 36.0f};
        constexpr SDL_FRect CloseButton{972.0f, 582.0f, 120.0f, 36.0f};
        constexpr SDL_FRect CategoryPrev{874.0f, 211.0f, 96.0f, 34.0f};
        constexpr SDL_FRect CategoryNext{982.0f, 211.0f, 98.0f, 34.0f};

        // Text::RenderCentered centers horizontally but takes a TOP y value.
        // Passing a button's midpoint as y made labels render too low. Keep
        // font heights alongside their widgets to center them consistently.
        void RenderTextInBounds(const Text* text, SDL_Renderer* renderer,
            const SDL_FRect& rect, float textHeight)
        {
            if (!text || !renderer) return;
            text->RenderCentered(renderer,
                rect.x + rect.w * 0.5f,
                rect.y + (rect.h - textHeight) * 0.5f);
        }

        std::string Lowercase(std::string str)
        {
            std::transform(str.begin(), str.end(), str.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return str;
        }
        std::string Shorten(const std::string& text, std::size_t max)
        {
            if (text.size() <= max) return text;
            return text.substr(0, max - 3) + "...";
        }
        // Legacy markers remain in the text grid. The newer world prop types
        // use stable IDs in a separate .objects file instead.
        bool IsSupportedTileMarker(char marker)
        {
            switch (marker)
            {
            case '.': case '#': case 'g': case 'd': case 'r':
            case 'P': case 'C':
            case 'D': case 'G': case 'E': case 'X':
                return true;
            default:
                return false;
            }
        }
    }

    namespace
    {
        bool IsPlaceable(const EditorObjectPalette::Entry& entry)
        {
            return IsSupportedTileMarker(entry.tileMarker) ||
                WorldObjectLayer::Supports(entry.id);
        }
    }

    EditorObjectPalette::EditorObjectPalette(SDL_Renderer* renderer,
        const std::string& regularFont, const std::string& boldFont)
        : m_renderer(renderer), m_regularFont(regularFont), m_boldFont(boldFont)
    {
        SetEntries({
            {"floor", "Floor", "TERRAIN", '.', {61, 83, 100, 255}, "ground tile", 1},
            {"wall", "Wall", "TERRAIN", '#', {145, 162, 179, 255}, "solid masonry", 2},
            {"grass", "Grass", "TERRAIN", 'g', {86, 151, 72, 255}, "grass green meadow walkable outdoor", 0},
            {"dirt", "Dirt", "TERRAIN", 'd', {164, 125, 77, 255}, "dirt brown earth soil path walkable", 0},
            {"rock_floor", "Rocky Ground", "TERRAIN", 'r', {142, 151, 155, 255}, "stone rocky cave floor walkable", 0},
            {"spawn", "Player Spawn", "MARKERS", 'P', {235, 174, 132, 255}, "player start", 3},
            {"chest", "Treasure Chest", "OBJECTS", 'C', {165, 101, 44, 255}, "loot container", 4},
            {"door", "Wooden Door", "OBJECTS", 'D', {121, 142, 168, 255}, "entrance interaction", 5},
            {"gold", "Gold Pile", "OBJECTS", 'G', {237, 186, 37, 255}, "coins treasure", 6},
            {"exit", "Level Exit", "MARKERS", 'E', {87, 200, 196, 255}, "portal transition", 7},
            {"erase", "Eraser", "TERRAIN", 'X', {113, 125, 142, 255}, "remove clear", 8},
            {"tree", "Pine Tree", "OBJECTS", '\0', {55, 146, 80, 255}, "nature evergreen forest", 0},
            {"boulder", "Boulder", "OBJECTS", '\0', {112, 127, 143, 255}, "rock stone natural", 0},
            {"barrel", "Wooden Barrel", "OBJECTS", '\0', {179, 116, 55, 255}, "wood container", 0},
            {"crate", "Wooden Crate", "OBJECTS", '\0', {179, 116, 55, 255}, "box cargo", 0},
            {"bush", "Bush", "OBJECTS", '\0', {55, 146, 80, 255}, "hedge shrub nature", 0},
            {"campfire", "Campfire", "OBJECTS", '\0', {255, 180, 44, 255}, "fire campsite flame", 0},
            {"health_potion_pickup", "Health Potion", "OBJECTS", '\0', {216, 67, 81, 255}, "red health healing bottle collectible potion", 0},
            {"mana_potion_pickup", "Mana Potion", "OBJECTS", '\0', {65, 101, 224, 255}, "blue mana magic bottle collectible potion", 0},
            {"torch_pickup", "Torch (Pickup)", "OBJECTS", '\0', {255, 180, 44, 255}, "torch light collectible supply", 0},
            {"standing_torch", "Decorative Torch", "OBJECTS", '\0', {255, 180, 44, 255}, "decorative fixed standing torch flame light not collectible", 0},
            {"iron_sword_pickup", "Iron Sword", "OBJECTS", '\0', {187, 205, 223, 255}, "weapon sword blade collectible equip main hand", 0},
            {"wooden_shield_pickup", "Wooden Shield", "OBJECTS", '\0', {154, 118, 70, 255}, "shield offhand defense equipment collectible", 0},
            {"leather_cap_pickup", "Leather Cap", "OBJECTS", '\0', {154, 101, 63, 255}, "hat helmet leather head armor collectible", 0},
            {"leather_vest_pickup", "Leather Vest", "OBJECTS", '\0', {154, 101, 63, 255}, "chest armor leather vest collectible", 0},
            {"traveler_boots_pickup", "Traveler Boots", "OBJECTS", '\0', {130, 81, 48, 255}, "boots shoes feet armor collectible", 0},
            {"copper_ring_pickup", "Copper Ring", "OBJECTS", '\0', {223, 141, 77, 255}, "ring accessory copper wearable collectible", 0},
            {"iron_ore_pickup", "Iron Ore", "OBJECTS", '\0', {156, 174, 185, 255}, "crafting material iron ore mine rock collectible", 0},
            {"villager", "Villager", "NPCS", '\0', {60, 150, 170, 255}, "friendly citizen dialogue town", 0},
            {"shopkeeper", "Shopkeeper", "NPCS", '\0', {121, 81, 158, 255}, "friendly merchant trader shop dialogue", 0},
            {"slime", "Slime", "ENEMIES", '\0', {109, 223, 92, 255},
                "enemy hostile monster green slime chase melee combat spell damage", 0}
        });
        m_sidebarHint = MakeText("CLICK IMAGE OR BROWSE", 12.0f);
        m_sidebarButton = MakeText("BROWSE OBJECTS", 16.0f, true);
        m_dialogTitle = MakeText("OBJECT LIBRARY", 25.0f, true);
        m_footerHint = MakeText(
            "TYPE: SEARCH  |  ARROWS: ITEMS  |  PGUP/PGDN: PAGES  |  ENTER: SELECT  |  ESC: CLOSE", 11.5f);
        m_emptyLabel = MakeText("No matching objects", 18.0f);
        m_npcDetailLabel = MakeText(
            "No NPCs match this search. More characters will be added later.",
            12.5f);
        m_prevLabel = MakeText("PREV", 13.0f);
        m_nextLabel = MakeText("NEXT", 13.0f);
        m_closeLabel = MakeText("CLOSE", 13.0f);
        m_categoryPrevLabel = MakeText("PREV CATS", 11.5f);
        m_categoryNextLabel = MakeText("NEXT CATS", 11.5f);
        RefreshVisibleLabels();
    }

    EditorObjectPalette::~EditorObjectPalette() = default;

    std::unique_ptr<Text> EditorObjectPalette::MakeText(
        const std::string& value, float size, bool bold) const
    {
        if (!m_renderer) return nullptr;
        const std::string& font = bold ? m_boldFont : m_regularFont;
        if (font.empty()) return nullptr;
        return std::make_unique<Text>(m_renderer, font, size, value);
    }

    void EditorObjectPalette::SetEntries(std::vector<Entry> entries)
    {
        const std::string priorId = Current() ? Current()->id : "";
        m_entries = std::move(entries);
        m_activeIndex = -1;
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            if (m_entries[i].id == priorId && IsPlaceable(m_entries[i]))
            {
                m_activeIndex = static_cast<int>(i);
                break;
            }
        // Reserve core sections, including NPCS even before an NPC entity
        // can be placed in a map. New catalogs can append more categories.
        m_categories = {"TERRAIN", "MARKERS", "OBJECTS", "NPCS"};
        std::unordered_set<std::string> seenCategories(
            m_categories.begin(), m_categories.end());
        for (const Entry& e : m_entries)
            if (!e.category.empty() && seenCategories.insert(e.category).second)
                m_categories.push_back(e.category);
        m_filterCategory = "ALL";
        m_categoryPage = 0;
        m_page = 0;
        if (m_activeIndex < 0)
        {
            m_activeIndex = -1;
            for (std::size_t i = 0; i < m_entries.size(); ++i)
                if (IsPlaceable(m_entries[i]))
                {
                    m_activeIndex = static_cast<int>(i);
                    break;
                }
        }
        RefreshMatches();
    }

    const EditorObjectPalette::Entry* EditorObjectPalette::Get(int index) const
    {
        if (index < 0 || static_cast<std::size_t>(index) >= m_entries.size())
            return nullptr;
        return &m_entries[static_cast<std::size_t>(index)];
    }

    int EditorObjectPalette::ShortcutIndex(int number) const
    {
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            if (m_entries[i].hotkey == number && IsPlaceable(m_entries[i]))
                return static_cast<int>(i);
        return -1;
    }

    void EditorObjectPalette::SetActive(int index)
    {
        if (const Entry* entry = Get(index); entry && IsPlaceable(*entry))
        {
            m_activeIndex = index;
            m_sidebarName = MakeText(Shorten(entry->name, 22), 16.0f, true);
            m_sidebarCategory = MakeText(entry->category, 13.0f);
        }
    }

    bool EditorObjectPalette::Contains(const SDL_FRect& r, float x, float y)
    {
        return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
    }

    void EditorObjectPalette::Fill(SDL_Renderer* renderer,
        const SDL_FRect& bounds, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        SDL_SetRenderDrawColor(renderer, r, g, b, a);
        SDL_RenderFillRect(renderer, &bounds);
    }

    void EditorObjectPalette::Outline(SDL_Renderer* renderer,
        const SDL_FRect& bounds, Uint8 r, Uint8 g, Uint8 b)
    {
        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
        SDL_RenderRect(renderer, &bounds);
    }

    std::size_t EditorObjectPalette::CategoryPageCount() const
    {
        return std::max<std::size_t>(1, (m_categories.size() + 3) / 4);
    }

    std::string EditorObjectPalette::CategoryForTab(std::size_t index) const
    {
        if (index == 0) return "ALL";
        const std::size_t categoryIndex = m_categoryPage * 4 + index - 1;
        if (categoryIndex >= m_categories.size()) return {};
        return m_categories[categoryIndex];
    }

    SDL_FRect EditorObjectPalette::CategoryTabRect(std::size_t index) const
    {
        // Five visible tabs: All + four categories. The first page fits
        // Terrain, Markers, Objects, and the reserved NPC category at once.
        // Additional categories use PREV/NEXT without shrinking the cards.
        const std::size_t count = CategoryPageCount() > 1
            ? 5 : std::min<std::size_t>(5, m_categories.size() + 1);
        constexpr float left = 200.0f;
        const float totalWidth = CategoryPageCount() > 1 ? 660.0f : 880.0f;
        constexpr float spacing = 9.0f;
        const float tabWidth = (totalWidth - (count - 1) * spacing) /
            static_cast<float>(count);
        return SDL_FRect{
            left + static_cast<float>(index) * (tabWidth + spacing),
            211.0f, tabWidth, 34.0f
        };
    }

    void EditorObjectPalette::ChangeCategoryPage(int offset)
    {
        const int last = static_cast<int>(CategoryPageCount()) - 1;
        const std::size_t next = static_cast<std::size_t>(std::clamp(
            static_cast<int>(m_categoryPage) + offset, 0, last));
        if (next == m_categoryPage) return;
        m_categoryPage = next;
        RefreshVisibleLabels();
    }

    void EditorObjectPalette::RefreshMatches()
    {
        m_matches.clear();
        const std::string needle = Lowercase(m_search);
        for (std::size_t i = 0; i < m_entries.size(); ++i)
        {
            const Entry& entry = m_entries[i];
            if (m_filterCategory != "ALL" && entry.category != m_filterCategory)
                continue;
            if (!needle.empty())
            {
                const std::string haystack = Lowercase(entry.name + " " +
                    entry.id + " " + entry.category + " " + entry.keywords);
                if (haystack.find(needle) == std::string::npos) continue;
            }
            m_matches.push_back(i);
        }
        if (m_page >= PageCount()) m_page = PageCount() - 1;
        m_keyboardSlot = 0;
        RefreshVisibleLabels();
    }

    std::size_t EditorObjectPalette::PageCount() const
    {
        return std::max<std::size_t>(1,
            (m_matches.size() + PageSize - 1) / PageSize);
    }

    void EditorObjectPalette::RefreshVisibleLabels()
    {
        const Entry* selected = Current();
        m_sidebarName = MakeText(selected ? Shorten(selected->name, 22) : "NONE", 16.0f, true);
        m_sidebarCategory = MakeText(selected ? selected->category : "", 13.0f);
        m_searchLabel = MakeText(m_search.empty()
            ? "SEARCH OBJECTS BY NAME OR TAG" : "SEARCH: " + Shorten(m_search, 52), 15.0f);
        // An empty NPC category is intentional until world entities exist;
        // do not create fake tile markers merely to populate the UI.
        m_emptyLabel = MakeText(m_filterCategory == "NPCS" && m_search.empty()
            ? "NO NPCS FOUND" : "No matching objects", 18.0f);
        m_countLabel = MakeText(std::to_string(m_matches.size()) +
            " RESULTS  |  " + Shorten(m_filterCategory, 16) + "  |  PAGE " +
            std::to_string(m_page + 1) + " / " +
            std::to_string(PageCount()), 12.5f);
        for (std::size_t i = 0; i < m_filterLabels.size(); ++i)
            m_filterLabels[i] = MakeText(Shorten(CategoryForTab(i), 16), 11.5f);
        const std::size_t start = m_page * PageSize;
        for (std::size_t slot = 0; slot < PageSize; ++slot)
        {
            const std::size_t foundIndex = start + slot;
            m_cardLabels[slot].reset();
            m_cardCategoryLabels[slot].reset();
            if (foundIndex >= m_matches.size()) continue;
            const Entry& e = m_entries[m_matches[foundIndex]];
            m_cardLabels[slot] = MakeText(Shorten(e.name, 18), 13.0f, true);
            m_cardCategoryLabels[slot] = MakeText(
                !IsPlaceable(e) ? "NOT PLACEABLE" : Shorten(e.category, 16), 10.5f);
        }
    }

    void EditorObjectPalette::SetFilter(const std::string& category)
    {
        m_filterCategory = category;
        m_page = 0;
        RefreshMatches();
    }

    void EditorObjectPalette::MoveKeyboardFocus(int step)
    {
        if (m_matches.empty()) return;
        const auto index = static_cast<int>(m_page * PageSize + m_keyboardSlot);
        const auto last = static_cast<int>(m_matches.size()) - 1;
        const auto next = static_cast<std::size_t>(std::clamp(index + step, 0, last));
        const auto nextPage = next / PageSize;
        m_keyboardSlot = next % PageSize;
        if (m_page != nextPage)
        {
            m_page = nextPage;
            RefreshVisibleLabels();
        }
    }

    void EditorObjectPalette::ChangePage(int offset)
    {
        const int last = static_cast<int>(PageCount() - 1);
        const std::size_t newPage = static_cast<std::size_t>(std::clamp(
            static_cast<int>(m_page) + offset, 0, last));
        if (newPage == m_page) return;
        m_page = newPage;
        m_keyboardSlot = 0;
        RefreshVisibleLabels();
    }

    bool EditorObjectPalette::SidebarButtonContains(float x, float y) const
    {
        return Contains(SidebarBrowse, x, y) || Contains(SidebarPreview, x, y);
    }

    void EditorObjectPalette::Open()
    {
        m_open = true;
        m_search.clear();
        m_filterCategory = "ALL";
        m_categoryPage = 0;
        m_page = 0;
        m_mouseX = -1000.0f;
        m_mouseY = -1000.0f;
        RefreshMatches();
        if (m_activeIndex >= 0)
        {
            for (std::size_t i = 0; i < m_matches.size(); ++i)
            {
                if (m_matches[i] == static_cast<std::size_t>(m_activeIndex))
                {
                    m_page = i / PageSize;
                    m_keyboardSlot = i % PageSize;
                    RefreshVisibleLabels();
                    break;
                }
            }
        }
    }

    void EditorObjectPalette::Close()
    {
        m_open = false;
    }

    SDL_FRect EditorObjectPalette::CardRect(std::size_t slot) const
    {
        return SDL_FRect{
            200.0f + static_cast<float>(slot % CardColumns) * 222.0f,
            258.0f + static_cast<float>(slot / CardColumns) * 100.0f,
            211.0f, 91.0f
        };
    }

    std::optional<int> EditorObjectPalette::ChooseCard(std::size_t slot)
    {
        const std::size_t index = m_page * PageSize + slot;
        if (index >= m_matches.size()) return std::nullopt;
        const int chosen = static_cast<int>(m_matches[index]);
        const Entry* entry = Get(chosen);
        if (!entry || !IsPlaceable(*entry)) return std::nullopt;
        SetActive(chosen);
        Close();
        return chosen;
    }

    std::optional<int> EditorObjectPalette::HandleClick(float x, float y)
    {
        if (Contains(CloseButton, x, y)) { Close(); return std::nullopt; }
        if (!m_search.empty() && Contains(ClearSearchButton, x, y))
        {
            m_search.clear();
            m_page = 0;
            RefreshMatches();
            return std::nullopt;
        }
        if (Contains(PrevButton, x, y)) { ChangePage(-1); return std::nullopt; }
        if (Contains(NextButton, x, y)) { ChangePage(1); return std::nullopt; }
        if (CategoryPageCount() > 1)
        {
            if (Contains(CategoryPrev, x, y))
            {
                ChangeCategoryPage(-1);
                return std::nullopt;
            }
            if (Contains(CategoryNext, x, y))
            {
                ChangeCategoryPage(1);
                return std::nullopt;
            }
        }
        for (std::size_t i = 0; i < m_filterLabels.size(); ++i)
            if (Contains(CategoryTabRect(i), x, y))
            {
                const std::string category = CategoryForTab(i);
                if (!category.empty()) SetFilter(category);
                return std::nullopt;
            }
        for (std::size_t i = 0; i < PageSize; ++i)
            if (Contains(CardRect(i), x, y)) return ChooseCard(i);
        return std::nullopt;
    }

    void EditorObjectPalette::HandleSearchKeys(const Input& input)
    {
        if ((SDL_GetModState() & SDL_KMOD_CTRL) != 0)
        {
            if (input.IsKeyPressed(SDL_SCANCODE_BACKSPACE) && !m_search.empty())
            {
                m_search.clear();
                m_page = 0;
                RefreshMatches();
            }
            return;
        }
        bool changed = false;
        if (input.IsKeyPressed(SDL_SCANCODE_BACKSPACE) && !m_search.empty())
        {
            m_search.pop_back();
            changed = true;
        }
        if (input.IsKeyPressed(SDL_SCANCODE_DELETE) && !m_search.empty())
        {
            m_search.clear();
            changed = true;
        }
        // Follow Map Manager's existing keyboard-based search convention.
        constexpr std::array<SDL_Scancode, 26> letters{{
            SDL_SCANCODE_A, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D,
            SDL_SCANCODE_E, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H,
            SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L,
            SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P,
            SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T,
            SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X,
            SDL_SCANCODE_Y, SDL_SCANCODE_Z
        }};
        if (m_search.size() < 48)
        {
            for (std::size_t i = 0; i < letters.size(); ++i)
                if (input.IsKeyPressed(letters[i]))
                {
                    m_search.push_back(static_cast<char>('a' + i));
                    changed = true;
                }
            constexpr std::array<SDL_Scancode, 10> digits{{
                SDL_SCANCODE_0, SDL_SCANCODE_1, SDL_SCANCODE_2,
                SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
                SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9
            }};
            for (std::size_t i = 0; i < digits.size(); ++i)
                if (input.IsKeyPressed(digits[i]))
                {
                    m_search.push_back(static_cast<char>('0' + i));
                    changed = true;
                }
            if (input.IsKeyPressed(SDL_SCANCODE_SPACE))
            {
                m_search.push_back(' ');
                changed = true;
            }
            if (input.IsKeyPressed(SDL_SCANCODE_MINUS))
            {
                m_search.push_back('-');
                changed = true;
            }
        }
        if (changed)
        {
            m_page = 0;
            RefreshMatches();
        }
    }

    std::optional<int> EditorObjectPalette::Update(const Input& input)
    {
        if (!m_open) return std::nullopt;
        if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
        {
            Close();
            return std::nullopt;
        }
        m_mouseX = input.GetMouseX();
        m_mouseY = input.GetMouseY();
        if (input.IsKeyPressed(SDL_SCANCODE_PAGEUP)) ChangePage(-1);
        if (input.IsKeyPressed(SDL_SCANCODE_PAGEDOWN)) ChangePage(1);
        if (input.IsKeyPressed(SDL_SCANCODE_LEFT)) MoveKeyboardFocus(-1);
        if (input.IsKeyPressed(SDL_SCANCODE_RIGHT)) MoveKeyboardFocus(1);
        if (input.IsKeyPressed(SDL_SCANCODE_UP)) MoveKeyboardFocus(-CardColumns);
        if (input.IsKeyPressed(SDL_SCANCODE_DOWN)) MoveKeyboardFocus(CardColumns);
        HandleSearchKeys(input);
        if (input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
            input.IsKeyPressed(SDL_SCANCODE_KP_ENTER))
            return ChooseCard(m_keyboardSlot);
        if (input.WasLeftMousePressed())
            return HandleClick(input.GetClickX(), input.GetClickY());
        return std::nullopt;
    }

    void EditorObjectPalette::RenderSidebar(SDL_Renderer* renderer,
        const Preview& preview) const
    {
        if (!renderer) return;
        const SDL_FRect panel{1001.0f, 221.0f, 204.0f, 336.0f};
        Fill(renderer, panel, 34, 47, 61);
        Outline(renderer, panel, 82, 108, 133);
        Fill(renderer, SidebarPreview, 25, 37, 49);
        if (const Entry* chosen = Current())
        {
            const SDL_FRect previewRect{1073.0f, 272.0f, 60.0f, 60.0f};
            if (preview) preview(renderer, *chosen, previewRect);
            else Fill(renderer, previewRect,
                chosen->swatch.r, chosen->swatch.g, chosen->swatch.b);
        }
        // Accent communicates that the current-object image is clickable.
        Outline(renderer, SidebarPreview, 255, 207, 99);
        if (m_sidebarName) m_sidebarName->RenderCentered(renderer, 1103.0f, 380.0f);
        if (m_sidebarCategory) m_sidebarCategory->RenderCentered(renderer, 1103.0f, 407.0f);
        Fill(renderer, SidebarBrowse, 66, 88, 112);
        Outline(renderer, SidebarBrowse, 255, 207, 99);
        RenderTextInBounds(m_sidebarButton.get(), renderer, SidebarBrowse, 16.0f);
        if (m_sidebarHint) m_sidebarHint->RenderCentered(renderer, 1103.0f, 541.0f);
    }

    void EditorObjectPalette::RenderBrowser(SDL_Renderer* renderer,
        const Preview& preview) const
    {
        if (!renderer || !m_open) return;
        SDL_BlendMode priorBlend = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &priorBlend);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        Fill(renderer, SDL_FRect{0, 0, 1280, 720}, 9, 15, 23, 195);
        SDL_SetRenderDrawBlendMode(renderer, priorBlend);
        Fill(renderer, BrowserWindow, 32, 43, 58);
        Outline(renderer, BrowserWindow, 113, 144, 176);
        if (m_dialogTitle) m_dialogTitle->RenderCentered(renderer, 640.0f, 125.0f);
        Fill(renderer, SearchField, 24, 34, 46);
        Outline(renderer, SearchField, 93, 132, 174);
        RenderTextInBounds(m_searchLabel.get(), renderer, SearchField, 15.0f);
        if (!m_search.empty())
        {
            const bool hoverClear = Contains(ClearSearchButton, m_mouseX, m_mouseY);
            Fill(renderer, ClearSearchButton, hoverClear ? 89 : 56,
                hoverClear ? 109 : 75, hoverClear ? 132 : 98);
            Outline(renderer, ClearSearchButton, 111, 147, 180);
            SDL_SetRenderDrawColor(renderer, 230, 235, 240, 255);
            SDL_RenderLine(renderer, ClearSearchButton.x + 11.0f,
                ClearSearchButton.y + 9.0f,
                ClearSearchButton.x + 21.0f,
                ClearSearchButton.y + 19.0f);
            SDL_RenderLine(renderer, ClearSearchButton.x + 21.0f,
                ClearSearchButton.y + 9.0f,
                ClearSearchButton.x + 11.0f,
                ClearSearchButton.y + 19.0f);
        }
        for (std::size_t i = 0; i < m_filterLabels.size(); ++i)
        {
            const std::string category = CategoryForTab(i);
            if (category.empty()) continue;
            const SDL_FRect tab = CategoryTabRect(i);
            const bool active = m_filterCategory == category;
            const bool hoverTab = Contains(tab, m_mouseX, m_mouseY);
            Fill(renderer, tab, active ? 82 : (hoverTab ? 64 : 52),
                active ? 111 : (hoverTab ? 86 : 69),
                active ? 145 : (hoverTab ? 111 : 91));
            Outline(renderer, tab, active ? 249 : (hoverTab ? 153 : 83),
                active ? 209 : (hoverTab ? 189 : 111),
                active ? 114 : (hoverTab ? 218 : 138));
            RenderTextInBounds(m_filterLabels[i].get(), renderer, tab, 11.5f);
        }
        if (CategoryPageCount() > 1)
        {
            const bool hasPrev = m_categoryPage > 0;
            const bool hasNext = m_categoryPage + 1 < CategoryPageCount();
            Fill(renderer, CategoryPrev, hasPrev ? 55 : 39,
                hasPrev ? 74 : 49, hasPrev ? 96 : 61);
            Fill(renderer, CategoryNext, hasNext ? 55 : 39,
                hasNext ? 74 : 49, hasNext ? 96 : 61);
            Outline(renderer, CategoryPrev, hasPrev ? 103 : 65,
                hasPrev ? 133 : 78, hasPrev ? 169 : 94);
            Outline(renderer, CategoryNext, hasNext ? 103 : 65,
                hasNext ? 133 : 78, hasNext ? 169 : 94);
            RenderTextInBounds(m_categoryPrevLabel.get(), renderer,
                CategoryPrev, 11.5f);
            RenderTextInBounds(m_categoryNextLabel.get(), renderer,
                CategoryNext, 11.5f);
        }
        if (m_matches.empty() && m_emptyLabel)
            m_emptyLabel->RenderCentered(renderer, 640.0f, 392.0f);
        if (m_matches.empty() && m_filterCategory == "NPCS" && m_search.empty())
        {
            if (m_npcDetailLabel)
                m_npcDetailLabel->RenderCentered(renderer, 640.0f, 427.0f);
        }
        for (std::size_t slot = 0; slot < PageSize; ++slot)
        {
            const std::size_t resultIndex = m_page * PageSize + slot;
            if (resultIndex >= m_matches.size()) break;
            const Entry& entry = m_entries[m_matches[resultIndex]];
            const SDL_FRect r = CardRect(slot);
            const bool selected = static_cast<int>(m_matches[resultIndex]) == m_activeIndex;
            const bool keyboard = slot == m_keyboardSlot;
            const bool hovered = Contains(r, m_mouseX, m_mouseY);
            Fill(renderer, r, selected ? 62 : (hovered ? 69 : (keyboard ? 58 : 44)),
                selected ? 85 : (hovered ? 93 : (keyboard ? 75 : 59)),
                selected ? 110 : (hovered ? 120 : (keyboard ? 101 : 77)));
            Outline(renderer, r, selected ? 255 : (hovered ? 122 : (keyboard ? 116 : 79)),
                selected ? 208 : (hovered ? 216 : (keyboard ? 194 : 105)),
                selected ? 110 : (hovered ? 237 : (keyboard ? 224 : 134)));
            const SDL_FRect swatch{r.x + 11, r.y + 15, 52, 52};
            if (preview && IsPlaceable(entry)) preview(renderer, entry, swatch);
            else Fill(renderer, swatch, entry.swatch.r, entry.swatch.g, entry.swatch.b);
            Outline(renderer, swatch, 19, 27, 36);
            // Center the two text lines as a pair beside the 52x52 preview.
            const SDL_FRect nameArea{r.x + 70.0f, r.y + 24.0f,
                r.w - 78.0f, 24.0f};
            const SDL_FRect categoryArea{r.x + 70.0f, r.y + 46.0f,
                r.w - 78.0f, 20.0f};
            RenderTextInBounds(m_cardLabels[slot].get(), renderer,
                nameArea, 13.0f);
            RenderTextInBounds(m_cardCategoryLabels[slot].get(), renderer,
                categoryArea, 10.5f);
        }
        SDL_SetRenderDrawColor(renderer, 78, 105, 132, 255);
        SDL_RenderLine(renderer, 200.0f, 566.0f, 1080.0f, 566.0f);
        if (m_countLabel) m_countLabel->RenderCentered(renderer, 438.0f, 600.0f);
        if (m_footerHint) m_footerHint->RenderCentered(renderer, 640.0f, 636.0f);
        const std::array<SDL_FRect, 3> footer{{PrevButton, NextButton, CloseButton}};
        const std::array<const Text*, 3> labels{{m_prevLabel.get(), m_nextLabel.get(), m_closeLabel.get()}};
        for (std::size_t i = 0; i < footer.size(); ++i)
        {
            const bool enabled = i == 2 ||
                (i == 0 ? m_page > 0 : m_page + 1 < PageCount());
            const bool hovered = enabled && Contains(footer[i], m_mouseX, m_mouseY);
            Fill(renderer, footer[i], !enabled ? 38 : (hovered ? 73 : 55),
                !enabled ? 49 : (hovered ? 99 : 74),
                !enabled ? 61 : (hovered ? 127 : 96));
            Outline(renderer, footer[i], !enabled ? 65 : 103,
                !enabled ? 79 : 133, !enabled ? 96 : 169);
            RenderTextInBounds(labels[i], renderer, footer[i], 13.0f);
        }
    }
}
