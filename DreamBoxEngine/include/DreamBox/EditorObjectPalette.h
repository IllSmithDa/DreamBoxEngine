#pragma once

#include "DreamBox/Text.h"

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_pixels.h>

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace DreamBox
{
    class Input;

    // Reusable editor-only catalog and browser. The catalog is separate from
    // the tilemap; additional entity types need their own world-data support
    // before they can be painted into the existing character grid.
    class EditorObjectPalette final
    {
    public:
        struct Entry
        {
            std::string id;           // Stable identifier for future catalog data
            std::string name;
            std::string category = "TERRAIN";
            char tileMarker = '\0'; // '\0' = not supported by text tilemaps
            SDL_Color swatch{110, 130, 160, 255};
            std::string keywords;
            int hotkey = 0;          // 1..8 for legacy shortcut compatibility
        };

        using Preview = std::function<void(SDL_Renderer*, const Entry&, const SDL_FRect&)>;

        EditorObjectPalette(SDL_Renderer* renderer,
            const std::string& regularFont,
            const std::string& boldFont);
        ~EditorObjectPalette();

        // Replaces the catalog without requiring new buttons or layout code.
        // Pass hundreds/thousands of entries; only the visible page is rendered.
        // NPC entries use category "NPCS" and can include "friendly" or
        // "hostile" in keywords. NPC IDs remain disabled until implemented;
        // six initial prop IDs now use the independent .objects layer.
        void SetEntries(std::vector<Entry> entries);
        const Entry* Get(int index) const;
        int ShortcutIndex(int number) const;
        void SetActive(int index);
        int Active() const { return m_activeIndex; }
        const Entry* Current() const { return Get(m_activeIndex); }

        bool IsOpen() const { return m_open; }
        // Both the browse button and current-object preview open the browser.
        bool SidebarButtonContains(float x, float y) const;
        void Open();
        void Close();
        // When open, this owns all input. A selected catalog index is returned.
        std::optional<int> Update(const Input& input);
        void RenderSidebar(SDL_Renderer* renderer, const Preview& preview) const;
        void RenderBrowser(SDL_Renderer* renderer, const Preview& preview) const;

        std::size_t MatchingCount() const { return m_matches.size(); }
        std::size_t PageCount() const;
        std::size_t PageIndex() const { return m_page; }

    private:
        static constexpr std::size_t PageSize = 12;
        static constexpr int CardColumns = 4;
        static constexpr int CardRows = 3;

        void RefreshMatches();
        void RefreshVisibleLabels();
        void SetFilter(const std::string& category);
        void ChangeCategoryPage(int offset);
        SDL_FRect CategoryTabRect(std::size_t index) const;
        void MoveKeyboardFocus(int step);
        std::string CategoryForTab(std::size_t index) const;
        std::size_t CategoryPageCount() const;
        void ChangePage(int offset);
        void HandleSearchKeys(const Input& input);
        std::optional<int> HandleClick(float x, float y);
        std::optional<int> ChooseCard(std::size_t slot);
        SDL_FRect CardRect(std::size_t slot) const;
        static bool Contains(const SDL_FRect& bounds, float x, float y);
        static void Fill(SDL_Renderer* renderer, const SDL_FRect& bounds,
            Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255);
        static void Outline(SDL_Renderer* renderer, const SDL_FRect& bounds,
            Uint8 r, Uint8 g, Uint8 b);
        std::unique_ptr<Text> MakeText(const std::string& value, float size,
            bool bold = false) const;

        SDL_Renderer* m_renderer = nullptr;
        std::string m_regularFont;
        std::string m_boldFont;
        std::vector<Entry> m_entries;
        std::vector<std::size_t> m_matches;
        int m_activeIndex = 0;
        bool m_open = false;
        std::vector<std::string> m_categories;
        std::string m_filterCategory = "ALL";
        std::size_t m_categoryPage = 0;
        std::string m_search;
        std::size_t m_page = 0;
        std::size_t m_keyboardSlot = 0;
        float m_mouseX = -1000.0f;
        float m_mouseY = -1000.0f;

        std::unique_ptr<Text> m_sidebarName;
        std::unique_ptr<Text> m_sidebarCategory;
        std::unique_ptr<Text> m_sidebarHint;
        std::unique_ptr<Text> m_sidebarButton;
        std::unique_ptr<Text> m_dialogTitle;
        std::unique_ptr<Text> m_searchLabel;
        std::unique_ptr<Text> m_countLabel;
        std::unique_ptr<Text> m_footerHint;
        std::unique_ptr<Text> m_emptyLabel;
        std::unique_ptr<Text> m_npcDetailLabel;
        std::array<std::unique_ptr<Text>, 5> m_filterLabels;
        std::array<std::unique_ptr<Text>, PageSize> m_cardLabels;
        std::array<std::unique_ptr<Text>, PageSize> m_cardCategoryLabels;
        std::unique_ptr<Text> m_prevLabel;
        std::unique_ptr<Text> m_nextLabel;
        std::unique_ptr<Text> m_closeLabel;
        std::unique_ptr<Text> m_categoryPrevLabel;
        std::unique_ptr<Text> m_categoryNextLabel;
    };
}
