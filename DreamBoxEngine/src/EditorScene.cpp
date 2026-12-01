#include "DreamBox/EditorScene.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <array>
#include <string>

namespace DreamBox
{
    namespace
    {
        struct PaletteEntry
        {
            const char* label;
            char marker;
            SDL_Color color;
        };

        // Palette characters match the existing Tilemap text-file format.
        // X is the editor-only eraser and writes '.' rather than 'X'.
        constexpr std::array<PaletteEntry, 8> Palette{{
            {"FLOOR", '.', {61, 83, 100, 255}},
            {"WALL",  '#', {145, 162, 179, 255}},
            {"SPAWN", 'P', {235, 174, 132, 255}},
            {"CHEST", 'C', {165, 101, 44, 255}},
            {"DOOR",  'D', {121, 142, 168, 255}},
            {"GOLD",  'G', {237, 186, 37, 255}},
            {"EXIT",  'E', {87, 200, 196, 255}},
            {"ERASE", 'X', {113, 125, 142, 255}}
        }};

        constexpr float PaletteLeft = 995.0f;
        constexpr float PaletteTop = 218.0f;
        constexpr float PaletteWidth = 100.0f;
        constexpr float PaletteHeight = 73.0f;
        constexpr float PaletteStepX = 111.0f;
        constexpr float PaletteStepY = 82.0f;

        void Fill(SDL_Renderer* renderer, const SDL_FRect& bounds,
                  Uint8 red, Uint8 green, Uint8 blue)
        {
            SDL_SetRenderDrawColor(renderer, red, green, blue, 255);
            SDL_RenderFillRect(renderer, &bounds);
        }

        void Outline(SDL_Renderer* renderer, const SDL_FRect& bounds,
                     Uint8 red, Uint8 green, Uint8 blue)
        {
            SDL_SetRenderDrawColor(renderer, red, green, blue, 255);
            SDL_RenderRect(renderer, &bounds);
        }
    }

    EditorScene::EditorScene(SDL_Renderer* renderer)
    {
        // New unsaved draft: every cell begins as ordinary floor.
        for (MapRow& row : m_map)
        {
            row.fill('.');
        }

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
            renderer, regularFont, 15.0f,
            "LEFT-CLICK/DRAG: PAINT    RIGHT-CLICK/DRAG: ERASE    ESC: MENU");
        m_sidebarTitle = std::make_unique<Text>(
            renderer, boldFont, 20.0f, "EDITOR TOOLS");
        m_sidebarHint = std::make_unique<Text>(
            renderer, regularFont, 13.0f, "SELECT AN OBJECT");

        for (int i = 0; i < PaletteCount; ++i)
        {
            m_paletteLabels[i] = std::make_unique<Text>(
                renderer, regularFont, 13.0f, Palette[i].label);
        }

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

    SDL_FRect EditorScene::PaletteBounds(int index) const
    {
        return SDL_FRect{
            PaletteLeft + (index % 2) * PaletteStepX,
            PaletteTop + (index / 2) * PaletteStepY,
            PaletteWidth,
            PaletteHeight
        };
    }

    int EditorScene::PaletteAt(float x, float y) const
    {
        const SDL_FPoint pointer{x, y};
        for (int i = 0; i < PaletteCount; ++i)
        {
            const SDL_FRect bounds = PaletteBounds(i);
            if (SDL_PointInRectFloat(&pointer, &bounds))
            {
                return i;
            }
        }
        return -1;
    }

    void EditorScene::PaintCell(const SDL_Point& cell, char marker)
    {
        if (cell.x < 0 || cell.x >= Columns ||
            cell.y < 0 || cell.y >= Rows)
        {
            return;
        }

        if (marker == 'X')
        {
            marker = '.';
        }

        char& current = m_map[cell.y][cell.x];

        // A held mouse button may call PaintCell every frame. Without this
        // early-out, holding a spawn would repeatedly erase and re-add it.
        if (current == marker)
        {
            m_selectedCell = cell;
            return;
        }

        // Only one player spawn may exist in a text-map level.
        if (marker == 'P')
        {
            for (MapRow& row : m_map)
            {
                for (char& existing : row)
                {
                    if (existing == 'P')
                    {
                        existing = '.';
                    }
                }
            }
        }

        if (current != marker)
        {
            current = marker;
            SDL_Log(
                "EditorScene: placed '%c' at (column=%d, row=%d)",
                marker, cell.x, cell.y);
        }
        m_selectedCell = cell;
    }

    SceneRequest EditorScene::Update(const Input& input, float)
    {
        if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
        {
            return SceneRequest::MainMenu;
        }

        // Optional shortcuts in palette order: 1=Floor ... 8=Erase.
        constexpr std::array<SDL_Scancode, 8> shortcuts{{
            SDL_SCANCODE_1, SDL_SCANCODE_2,
            SDL_SCANCODE_3, SDL_SCANCODE_4,
            SDL_SCANCODE_5, SDL_SCANCODE_6,
            SDL_SCANCODE_7, SDL_SCANCODE_8
        }};
        for (int i = 0; i < PaletteCount; ++i)
        {
            if (input.IsKeyPressed(shortcuts[i]))
            {
                m_activeTool = i;
                SDL_Log("EditorScene: selected tool %s", Palette[i].label);
            }
        }

        const float mouseX = input.GetMouseX();
        const float mouseY = input.GetMouseY();
        m_backHovered = m_backButton &&
            m_backButton->Contains(mouseX, mouseY);
        m_hoveredTool = PaletteAt(mouseX, mouseY);

        SDL_Point hovered{};
        if (CellAt(mouseX, mouseY, hovered))
        {
            m_hoveredCell = hovered;
        }
        else
        {
            m_hoveredCell.reset();
        }

        // Mouse button states are used only for painting/erasing while held.
        // Pointer coordinates continue to come from Input, which already
        // understands the engine's logical 1280x720 coordinate system.
        const SDL_MouseButtonFlags buttons = SDL_GetMouseState(nullptr, nullptr);
        const bool leftDown = (buttons & SDL_BUTTON_LMASK) != 0;
        const bool rightDown = (buttons & SDL_BUTTON_RMASK) != 0;
        const bool rightPressed = rightDown && !m_wasRightDown;

        if (!leftDown)
        {
            m_leftPainting = false;
        }
        if (!rightDown)
        {
            m_rightErasing = false;
        }

        if (input.WasLeftMousePressed())
        {
            const float clickX = input.GetClickX();
            const float clickY = input.GetClickY();

            if (m_backButton && m_backButton->Contains(clickX, clickY))
            {
                m_wasRightDown = rightDown;
                return SceneRequest::MainMenu;
            }

            const int paletteIndex = PaletteAt(clickX, clickY);
            if (paletteIndex >= 0)
            {
                m_activeTool = paletteIndex;
                m_leftPainting = false;  // Dragging off the palette won't paint.
                SDL_Log("EditorScene: selected tool %s", Palette[paletteIndex].label);
            }
            else
            {
                SDL_Point cell{};
                if (CellAt(clickX, clickY, cell))
                {
                    m_leftPainting = true;
                    PaintCell(cell, Palette[m_activeTool].marker);
                }
            }
        }

        if (rightPressed)
        {
            SDL_Point cell{};
            if (CellAt(mouseX, mouseY, cell))
            {
                m_rightErasing = true;
                PaintCell(cell, '.');
            }
        }

        // Continue painting while dragging across the grid. PaintCell avoids
        // repeated logging for an unchanged cell.
        if (leftDown && m_leftPainting && m_hoveredCell)
        {
            PaintCell(*m_hoveredCell, Palette[m_activeTool].marker);
        }
        if (rightDown && m_rightErasing && m_hoveredCell)
        {
            PaintCell(*m_hoveredCell, '.');
        }

        m_wasRightDown = rightDown;
        return SceneRequest::None;
    }

    void EditorScene::RenderMarker(
        SDL_Renderer* renderer,
        char marker,
        const SDL_FRect& cell
    ) const
    {
        // Simple, legible previews for this milestone. The next stage will
        // reuse the game's actual Texture/ChestRenderer/DoorRenderer sprites.
        const float x = cell.x;
        const float y = cell.y;
        switch (marker)
        {
        case '#':
            Fill(renderer, cell, 104, 124, 145);
            Fill(renderer, SDL_FRect{x + 2, y + 2, 24, 5}, 158, 173, 187);
            Outline(renderer, SDL_FRect{x + 2, y + 2, 24, 24}, 63, 77, 94);
            break;

        case 'P':
            Fill(renderer, SDL_FRect{x + 8, y + 5, 12, 12}, 240, 182, 141);
            Fill(renderer, SDL_FRect{x + 10, y + 17, 8, 7}, 53, 58, 88);
            Outline(renderer, SDL_FRect{x + 8, y + 5, 12, 19}, 32, 33, 43);
            break;

        case 'C':
            Fill(renderer, SDL_FRect{x + 4, y + 8, 20, 15}, 159, 92, 42);
            Fill(renderer, SDL_FRect{x + 4, y + 8, 20, 5}, 105, 56, 28);
            Fill(renderer, SDL_FRect{x + 13, y + 12, 4, 6}, 242, 193, 62);
            Outline(renderer, SDL_FRect{x + 4, y + 8, 20, 15}, 51, 31, 23);
            break;

        case 'D':
            Fill(renderer, SDL_FRect{x + 5, y + 3, 18, 23}, 116, 132, 155);
            Fill(renderer, SDL_FRect{x + 8, y + 6, 12, 18}, 110, 65, 37);
            Fill(renderer, SDL_FRect{x + 17, y + 15, 2, 2}, 255, 201, 75);
            Outline(renderer, SDL_FRect{x + 5, y + 3, 18, 23}, 41, 49, 67);
            break;

        case 'G':
            Fill(renderer, SDL_FRect{x + 6, y + 15, 10, 7}, 244, 175, 18);
            Fill(renderer, SDL_FRect{x + 12, y + 11, 10, 10}, 255, 208, 41);
            Fill(renderer, SDL_FRect{x + 9, y + 17, 4, 2}, 255, 235, 126);
            break;

        case 'E':
            Outline(renderer, SDL_FRect{x + 5, y + 5, 18, 18}, 61, 207, 190);
            Outline(renderer, SDL_FRect{x + 8, y + 8, 12, 12}, 61, 207, 190);
            break;

        default:
            // '.' is the plain checkerboard floor.
            break;
        }
    }

    void EditorScene::Render(SDL_Renderer* renderer) const
    {
        if (!renderer)
        {
            return;
        }

        Fill(renderer, SDL_FRect{0, 0, 1280, 720}, 29, 36, 47);
        if (m_titleText)
        {
            m_titleText->RenderCentered(renderer, 640.0f, 40.0f);
        }
        if (m_helpText)
        {
            m_helpText->RenderCentered(renderer, 640.0f, 92.0f);
        }

        // Draw map cells and their in-memory character markers.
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
                    Fill(renderer, cell, 50, 67, 81);
                }
                else
                {
                    Fill(renderer, cell, 54, 73, 88);
                }
                RenderMarker(renderer, m_map[row][col], cell);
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

        if (m_selectedCell)
        {
            const SDL_FRect selection{
                OriginX + m_selectedCell->x * CellSize + 1.0f,
                OriginY + m_selectedCell->y * CellSize + 1.0f,
                CellSize - 2.0f, CellSize - 2.0f
            };
            Outline(renderer, selection, 255, 211, 96);
        }
        if (m_hoveredCell)
        {
            const SDL_FRect hover{
                OriginX + m_hoveredCell->x * CellSize + 2.0f,
                OriginY + m_hoveredCell->y * CellSize + 2.0f,
                CellSize - 4.0f, CellSize - 4.0f
            };
            Outline(renderer, hover, 60, 215, 165);
        }

        const SDL_FRect sidebar{982.0f, 132.0f, 242.0f, 504.0f};
        Fill(renderer, sidebar, 41, 53, 68);
        Outline(renderer, sidebar, 76, 96, 119);

        if (m_sidebarTitle)
        {
            m_sidebarTitle->RenderCentered(renderer, 1103.0f, 175.0f);
        }
        if (m_sidebarHint)
        {
            m_sidebarHint->RenderCentered(renderer, 1103.0f, 200.0f);
        }

        for (int i = 0; i < PaletteCount; ++i)
        {
            const SDL_FRect button = PaletteBounds(i);
            const bool active = m_activeTool == i;
            const bool hovered = m_hoveredTool == i;

            Fill(renderer, button,
                active ? 63 : hovered ? 61 : 49,
                active ? 78 : hovered ? 73 : 63,
                active ? 97 : hovered ? 91 : 81);
            Outline(renderer, button,
                active ? 255 : hovered ? 90 : 74,
                active ? 211 : hovered ? 200 : 93,
                active ? 96 : hovered ? 167 : 114);

            const SDL_FRect swatch{
                button.x + 37.0f, button.y + 7.0f, 26.0f, 26.0f
            };
            Fill(renderer, swatch,
                Palette[i].color.r,
                Palette[i].color.g,
                Palette[i].color.b);
            Outline(renderer, swatch, 25, 33, 43);

            if (i == 7)  // Eraser symbol.
            {
                SDL_SetRenderDrawColor(renderer, 35, 43, 55, 255);
                SDL_RenderLine(renderer, swatch.x + 6, swatch.y + 6,
                    swatch.x + 20, swatch.y + 20);
                SDL_RenderLine(renderer, swatch.x + 20, swatch.y + 6,
                    swatch.x + 6, swatch.y + 20);
            }

            if (m_paletteLabels[i])
            {
                m_paletteLabels[i]->RenderCentered(
                    renderer, button.x + PaletteWidth / 2.0f,
                    button.y + 43.0f);
            }
        }

        if (m_backButton)
        {
            m_backButton->Render(renderer, false, m_backHovered);
        }
    }
}
