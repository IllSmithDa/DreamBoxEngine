#pragma once

#include "DreamBox/Scene.h"
#include "DreamBox/Button.h"
#include "DreamBox/Text.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <memory>
#include <optional>

namespace DreamBox
{
    // Phase 11A: editor scene and selectable 32x18 grid.
    // No map mutation or disk writes yet.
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
        static constexpr float CellSize = 28.0f;
        static constexpr float OriginX = 60.0f;
        static constexpr float OriginY = 132.0f;

        bool CellAt(float x, float y, SDL_Point& outCell) const;

        std::optional<SDL_Point> m_hoveredCell;
        std::optional<SDL_Point> m_selectedCell;
        bool m_backHovered = false;

        std::unique_ptr<Text> m_titleText;
        std::unique_ptr<Text> m_helpText;
        std::unique_ptr<Text> m_sidebarTitle;
        std::unique_ptr<Text> m_sidebarHint;
        std::unique_ptr<Button> m_backButton;
    };
}
