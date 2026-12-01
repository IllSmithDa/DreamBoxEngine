#include "DreamBox/EditorScene.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_scancode.h>

#include <string>

namespace DreamBox
{
    EditorScene::EditorScene(SDL_Renderer* renderer)
    {
        if (!renderer)
        {
            return;
        }

        const char* basePath = SDL_GetBasePath();
        if (!basePath)
        {
            SDL_Log("EditorScene: SDL_GetBasePath failed: %s", SDL_GetError());
            return;
        }

        const std::string regularFont = std::string(basePath) +
            "assets/fonts/Montserrat/Montserrat-Regular.ttf";
        const std::string boldFont = std::string(basePath) +
            "assets/fonts/Montserrat/Montserrat-Bold.ttf";

        m_titleText = std::make_unique<Text>(
            renderer, boldFont, 32.0f, "LEVEL EDITOR");
        m_helpText = std::make_unique<Text>(
            renderer, regularFont, 17.0f,
            "LEFT-CLICK: SELECT CELL    ESC: MAIN MENU");
        m_sidebarTitle = std::make_unique<Text>(
            renderer, boldFont, 20.0f, "EDITOR TOOLS");
        m_sidebarHint = std::make_unique<Text>(
            renderer, regularFont, 15.0f, "PALETTE COMING NEXT");

        m_backButton = std::make_unique<Button>(
            renderer,
            SDL_FRect{1000.0f, 566.0f, 204.0f, 55.0f},
            regularFont, 22.0f, "BACK");
    }

    bool EditorScene::CellAt(float x, float y, SDL_Point& outCell) const
    {
        if (x < OriginX || y < OriginY ||
            x >= OriginX + Columns * CellSize ||
            y >= OriginY + Rows * CellSize)
        {
            return false;
        }

        outCell.x = static_cast<int>((x - OriginX) / CellSize);
        outCell.y = static_cast<int>((y - OriginY) / CellSize);
        return true;
    }

    SceneRequest EditorScene::Update(const Input& input, float)
    {
        if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
        {
            return SceneRequest::MainMenu;
        }

        if (input.WasMouseMoved())
        {
            const float mouseX = input.GetMouseX();
            const float mouseY = input.GetMouseY();

            m_backHovered = m_backButton &&
                m_backButton->Contains(mouseX, mouseY);

            SDL_Point cell{};
            if (CellAt(mouseX, mouseY, cell))
            {
                m_hoveredCell = cell;
            }
            else
            {
                m_hoveredCell.reset();
            }
        }

        if (input.WasLeftMousePressed())
        {
            const float clickX = input.GetClickX();
            const float clickY = input.GetClickY();

            if (m_backButton && m_backButton->Contains(clickX, clickY))
            {
                return SceneRequest::MainMenu;
            }

            SDL_Point cell{};
            if (CellAt(clickX, clickY, cell))
            {
                m_selectedCell = cell;
                SDL_Log(
                    "EditorScene: selected cell (column=%d, row=%d)",
                    cell.x, cell.y);
            }
        }

        return SceneRequest::None;
    }

    void EditorScene::Render(SDL_Renderer* renderer) const
    {
        if (!renderer)
        {
            return;
        }

        // A separate editor background, independent of GameScene.
        SDL_SetRenderDrawColor(renderer, 29, 36, 47, 255);
        const SDL_FRect background{0.0f, 0.0f, 1280.0f, 720.0f};
        SDL_RenderFillRect(renderer, &background);

        if (m_titleText)
        {
            m_titleText->RenderCentered(renderer, 640.0f, 40.0f);
        }
        if (m_helpText)
        {
            m_helpText->RenderCentered(renderer, 640.0f, 92.0f);
        }

        // Preview grid: 32 columns x 18 rows. A map model will replace
        // the checkerboard in the next phase; no file is modified here.
        for (int row = 0; row < Rows; ++row)
        {
            for (int col = 0; col < Columns; ++col)
            {
                const SDL_FRect cell{
                    OriginX + col * CellSize,
                    OriginY + row * CellSize,
                    CellSize,
                    CellSize
                };

                if ((row + col) % 2 == 0)
                {
                    SDL_SetRenderDrawColor(renderer, 50, 67, 81, 255);
                }
                else
                {
                    SDL_SetRenderDrawColor(renderer, 54, 73, 88, 255);
                }
                SDL_RenderFillRect(renderer, &cell);
            }
        }

        SDL_SetRenderDrawColor(renderer, 26, 38, 49, 255);
        for (int col = 0; col <= Columns; ++col)
        {
            const float x = OriginX + col * CellSize;
            SDL_RenderLine(renderer, x, OriginY,
                x, OriginY + Rows * CellSize);
        }
        for (int row = 0; row <= Rows; ++row)
        {
            const float y = OriginY + row * CellSize;
            SDL_RenderLine(renderer, OriginX, y,
                OriginX + Columns * CellSize, y);
        }

        // A selected cell stays highlighted when the mouse moves away.
        if (m_selectedCell)
        {
            const SDL_FRect selection{
                OriginX + m_selectedCell->x * CellSize + 1.0f,
                OriginY + m_selectedCell->y * CellSize + 1.0f,
                CellSize - 2.0f,
                CellSize - 2.0f
            };
            SDL_SetRenderDrawColor(renderer, 255, 211, 96, 255);
            SDL_RenderRect(renderer, &selection);
        }

        if (m_hoveredCell)
        {
            const SDL_FRect hover{
                OriginX + m_hoveredCell->x * CellSize + 2.0f,
                OriginY + m_hoveredCell->y * CellSize + 2.0f,
                CellSize - 4.0f,
                CellSize - 4.0f
            };
            SDL_SetRenderDrawColor(renderer, 60, 215, 165, 255);
            SDL_RenderRect(renderer, &hover);
        }

        const SDL_FRect sidebar{982.0f, 132.0f, 242.0f, 504.0f};
        SDL_SetRenderDrawColor(renderer, 41, 53, 68, 255);
        SDL_RenderFillRect(renderer, &sidebar);
        SDL_SetRenderDrawColor(renderer, 76, 96, 119, 255);
        SDL_RenderRect(renderer, &sidebar);

        if (m_sidebarTitle)
        {
            m_sidebarTitle->RenderCentered(renderer, 1103.0f, 175.0f);
        }
        if (m_sidebarHint)
        {
            m_sidebarHint->RenderCentered(renderer, 1103.0f, 254.0f);
        }
        if (m_backButton)
        {
            m_backButton->Render(renderer, false, m_backHovered);
        }
    }
}
