#pragma once

#include "DreamBox/Scene.h"
#include "DreamBox/Button.h"
#include "DreamBox/Text.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

#include <array>
#include <memory>
#include <optional>

namespace DreamBox
{
    // Phase 11B: an editable, in-memory 32x18 character map.
    // Disk loading/saving and textured object previews are future phases.
    class EditorScene final : public Scene
    {
    public:
        explicit EditorScene(SDL_Renderer* renderer);
        ~EditorScene() override = default;

        SceneRequest Update(
            const Input& input,
            float deltaTime
        ) override;

        void Render(SDL_Renderer* renderer) const override;

    private:
        static constexpr int Columns = 32;
        static constexpr int Rows = 18;
        static constexpr int PaletteCount = 8;
        static constexpr float CellSize = 28.0f;
        static constexpr float OriginX = 60.0f;
        static constexpr float OriginY = 132.0f;

        using MapRow = std::array<char, Columns>;
        using Map = std::array<MapRow, Rows>;

        bool CellAt(float x, float y, SDL_Point& outCell) const;
        int PaletteAt(float x, float y) const;
        SDL_FRect PaletteBounds(int index) const;

        void PaintCell(const SDL_Point& cell, char marker);
        void RenderMarker(
            SDL_Renderer* renderer,
            char marker,
            const SDL_FRect& cell
        ) const;

        Map m_map{};
        int m_activeTool = 0;  // Floor by default.
        std::optional<SDL_Point> m_hoveredCell;
        std::optional<SDL_Point> m_selectedCell;
        int m_hoveredTool = -1;
        bool m_backHovered = false;

        bool m_leftPainting = false;
        bool m_rightErasing = false;
        bool m_wasRightDown = false;

        std::unique_ptr<Text> m_titleText;
        std::unique_ptr<Text> m_helpText;
        std::unique_ptr<Text> m_sidebarTitle;
        std::unique_ptr<Text> m_sidebarHint;
        std::array<std::unique_ptr<Text>, PaletteCount> m_paletteLabels;
        std::unique_ptr<Button> m_backButton;
    };
}
