#include "DreamBox/Scenes/EditorScene.h"
#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/EditorObjectPalette.h"

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_dialog.h>

#include <array>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <SDL3/SDL_timer.h>
#include <filesystem>
#include <string>
#include <utility>

namespace DreamBox
{
    namespace
    {
        // Texture layout mirrors Tilemap and the existing game renderers.
        constexpr float TerrainFrameSize = 16.0f;
        constexpr float ObjectFrameSize = 32.0f;

        // Load a sprite sheet only when its dimensions match the source
        // rectangles the editor will sample. Otherwise use visible fallbacks.
        std::unique_ptr<Texture> LoadPreviewTexture(
            SDL_Renderer* renderer,
            const std::string& filename,
            float expectedWidth,
            float expectedHeight,
            const char* label)
        {
            auto texture = std::make_unique<Texture>(renderer, filename);
            if (!texture->IsLoaded())
            {
                SDL_Log("EditorScene: %s preview missing: %s",
                    label, filename.c_str());
                return nullptr;
            }

            if (texture->GetWidth() != expectedWidth ||
                texture->GetHeight() != expectedHeight)
            {
                SDL_Log("EditorScene: %s preview dimensions mismatch "
                    "(expected %.0fx%.0f, got %.0fx%.0f): %s",
                    label, expectedWidth, expectedHeight,
                    texture->GetWidth(), texture->GetHeight(),
                    filename.c_str());
                return nullptr;
            }

            SDL_Log("EditorScene: %s preview loaded (%.0fx%.0f)",
                label, expectedWidth, expectedHeight);
            return texture;
        }

        // Filters have static storage: SDL dialogs can finish asynchronously.
        const SDL_DialogFileFilter MapFilters[] = {{"DreamBox map files", "txt"}};

        constexpr SDL_FRect ManagerWindow{218.0f, 60.0f, 844.0f, 603.0f};
        constexpr float ManagerRowX = 245.0f;
        constexpr float ManagerRowY = 260.0f;
        constexpr float ManagerRowW = 790.0f;
        constexpr float ManagerRowH = 34.0f;
        constexpr float ManagerRowStep = 38.0f;

        // One centered confirmation dialog and buttons shared by drawing
        // and hit-testing, so their positions cannot drift apart.
        constexpr SDL_FRect ConfirmWindow{326.0f, 257.0f, 628.0f, 216.0f};
        constexpr SDL_FRect ConfirmAccept{466.0f, 408.0f, 160.0f, 42.0f};
        constexpr SDL_FRect ConfirmCancel{654.0f, 408.0f, 160.0f, 42.0f};

        bool InRect(float x, float y, const SDL_FRect& rect)
        {
            const SDL_FPoint pt{x, y};
            return SDL_PointInRectFloat(&pt, &rect);
        }

        std::string Lowercase(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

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
        : m_map(EditorMapIO::Blank()), m_renderer(renderer)
    {
        m_history.Reset(m_map);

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

        m_bundledDir = std::filesystem::path(basePath) / "assets" / "maps";
        m_userDir = std::filesystem::path(basePath) / "user_maps";

        const std::string assetsBase = std::string(basePath) + "assets/";
        m_terrainTexture = LoadPreviewTexture(
            renderer, assetsBase + "tiles/dreambox_terrain_tiles.png",
            32.0f, 16.0f, "terrain");
        m_chestTexture = LoadPreviewTexture(
            renderer, assetsBase + "sprites/items/gold_chest.png",
            64.0f, 32.0f, "chest");
        m_doorTexture = LoadPreviewTexture(
            renderer, assetsBase + "sprites/items/wooden_door.png",
            64.0f, 32.0f, "door");
        m_goldTexture = LoadPreviewTexture(
            renderer, assetsBase + "sprites/items/gold_pile_sparkle.png",
            128.0f, 32.0f, "gold");

        // Composite the selected room onto a transparent target. Its alpha
        // modulation produces a true ghost preview over the existing map,
        // rather than obscuring the map with an opaque block.
        m_pastePreviewTarget = SDL_CreateTexture(
            renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
            static_cast<int>(Columns * CellSize),
            static_cast<int>(Rows * CellSize));
        if (m_pastePreviewTarget)
        {
            // Alpha modulation is needed for a genuine translucent preview.
            if (!SDL_SetTextureBlendMode(m_pastePreviewTarget, SDL_BLENDMODE_BLEND) ||
                !SDL_SetTextureAlphaMod(m_pastePreviewTarget, 170))
            {
                SDL_Log("EditorScene: transparent preview unsupported: %s",
                    SDL_GetError());
                SDL_DestroyTexture(m_pastePreviewTarget);
                m_pastePreviewTarget = nullptr;
            }
            else
            {
                SDL_SetTextureScaleMode(m_pastePreviewTarget,
                    SDL_SCALEMODE_NEAREST);
            }
        }
        if (!m_pastePreviewTarget)
            SDL_Log("EditorScene: using paste outline fallback.");

        const std::string regularFont = std::string(basePath) +
            "assets/fonts/Montserrat/Montserrat-Regular.ttf";
        m_regularFontPath = regularFont;
        const std::string boldFont = std::string(basePath) +
            "assets/fonts/Montserrat/Montserrat-Bold.ttf";

        m_titleText = std::make_unique<Text>(
            renderer, boldFont, 32.0f, "LEVEL EDITOR");
        RefreshModeHint();
        m_sidebarTitle = std::make_unique<Text>(
            renderer, boldFont, 20.0f, "OBJECT LIBRARY");
        m_objectPalette = std::make_unique<EditorObjectPalette>(
            renderer, regularFont, boldFont);

        m_undoButton = std::make_unique<Button>(
            renderer,
            SDL_FRect{60.0f, 75.0f, 100.0f, 37.0f},
            regularFont, 15.0f, "UNDO");
        m_redoButton = std::make_unique<Button>(
            renderer,
            SDL_FRect{170.0f, 75.0f, 100.0f, 37.0f},
            regularFont, 15.0f, "REDO");

        // A unified row: file controls, three mutually exclusive modes,
        // then context-sensitive selection commands.
        m_paintButton = std::make_unique<Button>(
            renderer, SDL_FRect{360.0f, 647.0f, 82.0f, 36.0f},
            regularFont, 13.0f, "PAINT");
        m_selectButton = std::make_unique<Button>(
            renderer, SDL_FRect{450.0f, 647.0f, 82.0f, 36.0f},
            regularFont, 13.0f, "SELECT");
        m_pasteButton = std::make_unique<Button>(
            renderer, SDL_FRect{540.0f, 647.0f, 82.0f, 36.0f},
            regularFont, 13.0f, "PASTE");
        struct SelectionButtonDef { const char* name; SDL_FRect bounds; };
        const std::array<SelectionButtonDef, SelectionActionCount> selectionDefs{{
            {"COPY",  {638.0f, 647.0f, 76.0f, 36.0f}},
            {"CUT",   {722.0f, 647.0f, 70.0f, 36.0f}},
            {"CLEAR", {800.0f, 647.0f, 85.0f, 36.0f}}
        }};
        for (int i = 0; i < SelectionActionCount; ++i)
            m_selectionButtons[i] = std::make_unique<Button>(
                renderer, selectionDefs[i].bounds, regularFont,
                12.0f, selectionDefs[i].name);

        // Keep the scene exit in the top-right toolbar, where players
        // naturally expect a navigation/back action.
        m_backButton = std::make_unique<Button>(
            renderer,
            SDL_FRect{1038.0f, 72.0f, 182.0f, 42.0f},
            regularFont, 16.0f, "EXIT EDITOR");

        // Play Test belongs with the object library's editing tools.
        // It keeps the editor in memory and never saves the draft to disk.
        m_playtestButton = std::make_unique<Button>(
            renderer,
            SDL_FRect{1000.0f, 566.0f, 204.0f, 55.0f},
            regularFont, 19.0f, "PLAY TEST");

        // "Load Maps" describes what this toolbar button does.  It still
        // opens Map Manager, which also offers import/rename/delete tools.
        // Adjust spacing to fit the longer label without moving PAINT.
        struct FileButtonDef { const char* title; SDL_FRect bounds; };
        const std::array<FileButtonDef, FileActionCount> fileButtons{{
            {"LOAD MAPS", {60.0f, 647.0f, 110.0f, 36.0f}},
            {"SAVE",      {178.0f, 647.0f, 66.0f, 36.0f}},
            {"SAVE AS",   {252.0f, 647.0f, 92.0f, 36.0f}}
        }};
        for (int i = 0; i < FileActionCount; ++i)
        {
            m_fileButtons[i] = std::make_unique<Button>(
                renderer, fileButtons[i].bounds, regularFont,
                14.0f, fileButtons[i].title);
        }
        m_managerTitle = std::make_unique<Text>(
            renderer, boldFont, 27.0f, "MAP MANAGER");
        m_managerEmptyLabel = std::make_unique<Text>(
            renderer, regularFont, 17.0f,
            "No maps found in this view.");
        m_managerNameHeading = std::make_unique<Text>(
            renderer, regularFont, 13.0f, "MAP NAME");
        m_managerTypeHeading = std::make_unique<Text>(
            renderer, regularFont, 13.0f, "TYPE / ACCESS");
        struct ManagerButtonDef { const char* label; SDL_FRect bounds; };
        const std::array<ManagerButtonDef, ManagerControlCount> managerDefs{{
            {"ALL",      {245.0f, 193.0f, 119.0f, 34.0f}},
            {"BUILT-IN", {374.0f, 193.0f, 119.0f, 34.0f}},
            {"MY MAPS",  {503.0f, 193.0f, 119.0f, 34.0f}},
            {"TRASH",    {632.0f, 193.0f, 119.0f, 34.0f}},
            {"REFRESH",  {890.0f, 193.0f, 145.0f, 34.0f}},
            {"PREV",     {245.0f, 535.0f, 86.0f, 32.0f}},
            {"NEXT",     {340.0f, 535.0f, 86.0f, 32.0f}},
            {"NEW",      {245.0f, 581.0f, 90.0f, 39.0f}},
            {"IMPORT",   {343.0f, 581.0f, 102.0f, 39.0f}},
            {"OPEN",     {475.0f, 581.0f, 90.0f, 39.0f}},
            {"RENAME",   {573.0f, 581.0f, 102.0f, 39.0f}},
            {"DELETE",   {683.0f, 581.0f, 102.0f, 39.0f}},
            {"RESTORE",  {793.0f, 581.0f, 110.0f, 39.0f}},
            {"CLOSE",    {911.0f, 581.0f, 124.0f, 39.0f}}
        }};
        for (int i = 0; i < ManagerControlCount; ++i)
        {
            m_managerButtonBounds[i] = managerDefs[i].bounds;
            m_managerButtons[i] = std::make_unique<Button>(
                renderer, managerDefs[i].bounds, regularFont, 14.0f,
                managerDefs[i].label);
        }
        RefreshFiles();
        SetStatus("New map: place a spawn (P) before saving.");
    }

    EditorScene::~EditorScene()
    {
        SDL_DestroyTexture(m_pastePreviewTarget);
    }

    void EditorScene::RefreshModeHint()
    {
        if (!m_renderer || m_regularFontPath.empty()) return;
        std::string message;
        switch (m_canvasMode)
        {
        case CanvasMode::Paint:
            message = "PAINT / " + ActiveToolName() +
                "  |  CLICK/DRAG TO PLACE  |  B OBJECTS  |  V SELECT  |  ESC EXIT";
            break;
        case CanvasMode::Select:
            message = "SELECT  |  DRAG OUTSIDE: SELECT  |  DRAG INSIDE: MOVE  |  SHIFT: RESELECT  |  R ROTATE";
            break;
        case CanvasMode::Paste:
            message = "PASTE / " + std::to_string(m_clipboard.width) + "x" +
                std::to_string(m_clipboard.height) +
                " CELLS  |  GHOST PREVIEW FOLLOWS MOUSE  |  CLICK TO PLACE  |  ESC CANCELS";
            break;
        }
        m_helpText = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 12.0f, message);
    }

    void EditorScene::OpenObjectBrowser()
    {
        if (!m_objectPalette) return;
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        m_selectDragging = false;
        m_selectionAnchor.reset();
        m_objectPalette->Open();
    }

    void EditorScene::EnterPaintMode()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_canvasMode = CanvasMode::Paint;
        m_selectDragging = false;
        m_selectionRegion.reset();
        m_selectionAnchor.reset();
        m_leftPainting = false;
        m_rightErasing = false;
        RefreshModeHint();
        SetStatus("Paint: " + ActiveToolName() + ". Click or drag to place tiles.");
    }

    void EditorScene::EnterSelectMode()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_canvasMode = CanvasMode::Select;
        m_selectDragging = false;
        m_selectionRegion.reset();
        m_selectionAnchor.reset();
        m_leftPainting = false;
        m_rightErasing = false;
        RefreshModeHint();
        SetStatus("Select: drag a rectangle, then use Copy, Cut or Clear.");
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

    char EditorScene::ActiveToolMarker() const
    {
        const auto* chosen = m_objectPalette ? m_objectPalette->Get(m_activeTool) : nullptr;
        return chosen ? chosen->tileMarker : '.';
    }

    std::string EditorScene::ActiveToolName() const
    {
        const auto* chosen = m_objectPalette ? m_objectPalette->Get(m_activeTool) : nullptr;
        return chosen ? chosen->name : "Floor";
    }

    void EditorScene::PaintCell(const SDL_Point& cell, char marker)
    {
        if (cell.x < 0 || cell.x >= Columns ||
            cell.y < 0 || cell.y >= Rows) return;

        // World props are independent of both the marker and ground grids.
        if (marker == '\0')
        {
            const auto* entry = m_objectPalette ? m_objectPalette->Current() : nullptr;
            if (!entry || !WorldObjectLayer::Supports(entry->id)) return;
            if (!TerrainMap::IsWalkableFloor(m_map[cell.y][cell.x]))
            {
                SetStatus("Place world props on an empty walkable floor.");
                return;
            }
            if (const auto* old = m_worldObjects.At(cell.x, cell.y);
                old && old->type == entry->id) return;
            m_history.BeginStroke(m_map);
            m_worldObjects.Place(entry->id, cell.x, cell.y);
            m_selectedCell = cell;
            m_pendingDiscard = DiscardAction::None;
            UpdateDirtyState();
            return;
        }

        char& current = m_map[cell.y][cell.x];
        char& ground = m_ground[cell.y][cell.x];
        const bool erase = marker == 'X';
        const bool groundBrush = marker == '.' || TerrainMap::IsDecorative(marker);

        // Floors are their own layer. They never erase C/D/G/P/E sprites.
        if (groundBrush && !erase)
        {
            if (current != '#' && ground == marker)
            {
                m_selectedCell = cell;
                return;
            }
            m_history.BeginStroke(m_map);
            TerrainMap::PaintGround(m_map, m_ground, cell.x, cell.y, marker);
            m_pendingDiscard = DiscardAction::None;
            m_selectedCell = cell;
            UpdateDirtyState();
            return;
        }

        if (erase) marker = '.';
        const bool containsObject = m_worldObjects.At(cell.x, cell.y) != nullptr;
        const bool removeObject = containsObject && (erase || marker == '#' ||
            (marker != '.' && !TerrainMap::IsWalkableFloor(marker)));
        const bool clearGround = erase || marker == '#';
        if (current == marker && (!clearGround || ground == '.') && !removeObject)
        {
            m_selectedCell = cell;
            return;
        }

        m_history.BeginStroke(m_map);
        if (removeObject) m_worldObjects.Erase(cell.x, cell.y);
        if (clearGround) ground = '.';

        // Keep the unique spawn marker without clearing terrain at its old spot.
        if (marker == 'P')
        {
            for (int y = 0; y < Rows; ++y)
                for (int x = 0; x < Columns; ++x)
                    if (m_map[y][x] == 'P') m_map[y][x] = '.';
        }

        current = marker;
        m_selectedCell = cell;
        m_pendingDiscard = DiscardAction::None;
        UpdateDirtyState();
        SDL_Log("EditorScene: painted '%c' at (%d,%d)", marker, cell.x, cell.y);
    }

    void EditorScene::UpdateDirtyState()
    {
        const bool nowDirty = m_history.IsDirty(m_map);
        if (nowDirty != m_dirty)
        {
            m_dirty = nowDirty;
            UpdateFileLabels();
        }
    }

    void EditorScene::EndPaintStroke()
    {
        if (m_history.EndStroke(m_map))
        {
            SDL_Log("EditorScene: edit recorded (undo=%zu, redo=%zu)",
                m_history.UndoCount(), m_history.RedoCount());
        }
    }

    void EditorScene::BeginSelection(const SDL_Point& cell)
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        m_selectionAnchor = cell;
        m_selectionRegion = EditorSelection::FromCorners(
            cell.x, cell.y, cell.x, cell.y);
        m_selectDragging = true;
        m_selectedCell = cell;
    }


    bool EditorScene::CellInSelection(const SDL_Point& cell) const
    {
        if (!m_selectionRegion) return false;
        const auto& r = *m_selectionRegion;
        return cell.x >= r.x && cell.x < r.x + r.width &&
               cell.y >= r.y && cell.y < r.y + r.height;
    }

    void EditorScene::CancelMoveSelection()
    {
        m_moveDragging = false;
        m_moveValid = false;
        m_moveSourceRegion.reset();
        m_moveTargetRegion.reset();
        m_moveClipboard = EditorSelection::Clipboard{};
        m_moveGroundClipboard = EditorSelection::Clipboard{};
        m_moveObjectClipboard.clear();
    }

    void EditorScene::BeginMoveSelection(const SDL_Point& cell)
    {
        if (!CellInSelection(cell)) return;
        EndPaintStroke();
        m_selectDragging = false;
        m_selectionAnchor.reset();
        m_moveSourceRegion = m_selectionRegion;
        m_moveTargetRegion = m_selectionRegion;
        m_moveStartCell = cell;
        m_moveClipboard = EditorSelection::Copy(m_map, *m_selectionRegion);
        m_moveGroundClipboard = EditorSelection::Copy(m_ground, *m_selectionRegion);
        m_moveObjectClipboard = m_worldObjects.CopyRect(
            m_selectionRegion->x, m_selectionRegion->y,
            m_selectionRegion->width, m_selectionRegion->height);
        if (m_moveClipboard.Empty())
        {
            CancelMoveSelection();
            return;
        }
        m_moveDragging = true;
        m_moveValid = true;
    }

    void EditorScene::UpdateMoveSelection(const SDL_Point& cell)
    {
        if (!m_moveDragging || !m_moveSourceRegion) return;

        auto target = *m_moveSourceRegion;
        target.x += cell.x - m_moveStartCell.x;
        target.y += cell.y - m_moveStartCell.y;
        m_moveTargetRegion = target;
        m_moveValid = target.x >= 0 && target.y >= 0 &&
            target.x + target.width <= Columns &&
            target.y + target.height <= Rows;
    }

    void EditorScene::CommitMoveSelection()
    {
        if (!m_moveDragging || !m_moveSourceRegion || !m_moveTargetRegion)
        {
            CancelMoveSelection();
            return;
        }
        const auto source = *m_moveSourceRegion;
        const auto target = *m_moveTargetRegion;
        const auto clipboard = m_moveClipboard;
        const auto groundClipboard = m_moveGroundClipboard;
        const bool valid = m_moveValid;
        CancelMoveSelection();

        if (!valid)
        {
            SetStatus("Move canceled: selection would extend outside the map.");
            return;
        }
        if (source.x == target.x && source.y == target.y)
        {
            // A click without a drag preserves the selection.
            return;
        }

        // Work in a temporary map first: overlaps are safe and all cells
        // move in one transaction instead of being erased one at a time.
        Map moved = m_map;
        Map movedGround = m_ground;
        EditorSelection::Clear(moved, source);
        EditorSelection::Clear(movedGround, source);
        EditorSelection::Paste(moved, clipboard, target.x, target.y);
        EditorSelection::Paste(movedGround, groundClipboard,
                               target.x, target.y);
        EndPaintStroke();
        m_history.BeginStroke(m_map);
        m_map = std::move(moved);
        m_ground = std::move(movedGround);
        m_worldObjects.MoveRect(source.x, source.y, source.width,
            source.height, target.x, target.y);
        EndPaintStroke();

        m_selectionRegion = target;
        m_selectedCell = SDL_Point{target.x, target.y};
        m_pendingDiscard = DiscardAction::None;
        UpdateDirtyState();
        SetStatus("Selection moved. Ctrl+Z undoes the move; drag inside to move again.");
    }

    void EditorScene::CopySelection(bool cut)
    {
        CancelMoveSelection();
        EndPaintStroke();
        if (!m_selectionRegion)
        {
            SetStatus("Select a rectangle first (SELECT or V, then drag).");
            return;
        }

        m_clipboard = EditorSelection::Copy(m_map, *m_selectionRegion);
        m_groundClipboard = EditorSelection::Copy(m_ground, *m_selectionRegion);
        m_objectClipboard = m_worldObjects.CopyRect(
            m_selectionRegion->x, m_selectionRegion->y,
            m_selectionRegion->width, m_selectionRegion->height);
        if (m_clipboard.Empty())
        {
            SetStatus("Selection is empty.");
            return;
        }

        if (cut)
        {
            m_history.BeginStroke(m_map);
            const bool changedTiles = EditorSelection::Clear(m_map, *m_selectionRegion);
            const bool changedGround = EditorSelection::Clear(m_ground, *m_selectionRegion);
            const bool changedObjects = m_worldObjects.ClearRect(
                m_selectionRegion->x, m_selectionRegion->y,
                m_selectionRegion->width, m_selectionRegion->height);
            EndPaintStroke();
            if (changedTiles || changedGround || changedObjects)
            {
                UpdateDirtyState();
                m_pendingDiscard = DiscardAction::None;
            }
        }

        RefreshModeHint();
        SetStatus(std::string(cut ? "Cut " : "Copied ") +
            std::to_string(m_clipboard.width) + "x" +
            std::to_string(m_clipboard.height) +
            " cells. Ctrl+V to paste.");
    }

    void EditorScene::EraseSelection()
    {
        CancelMoveSelection();
        if (!m_selectionRegion) return;
        EndPaintStroke();
        m_history.BeginStroke(m_map);
        const bool changedTiles = EditorSelection::Clear(m_map, *m_selectionRegion);
        const bool changedGround = EditorSelection::Clear(m_ground, *m_selectionRegion);
        const bool changedObjects = m_worldObjects.ClearRect(
            m_selectionRegion->x, m_selectionRegion->y,
            m_selectionRegion->width, m_selectionRegion->height);
        EndPaintStroke();
        const bool changed = changedTiles || changedGround || changedObjects;
        if (changed)
        {
            UpdateDirtyState();
            m_pendingDiscard = DiscardAction::None;
        }
        SetStatus(changed ? "Selection cleared. Ctrl+Z to undo."
                          : "Selection is already empty.");
    }

    void EditorScene::RotateSelection(bool clockwise)
    {
        if (m_canvasMode != CanvasMode::Select || !m_selectionRegion)
        {
            SetStatus("Select a region first (V, then drag). ");
            return;
        }

        // Do not change a region while the user is still dragging it.
        if (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)
        {
            SetStatus("Release the mouse before rotating the selection.");
            return;
        }

        EndPaintStroke();
        const EditorSelection::Region selected = *m_selectionRegion;
        const auto original = EditorSelection::Copy(m_map, selected);
        const auto originalGround = EditorSelection::Copy(m_ground, selected);
        if (original.Empty())
        {
            SetStatus("Nothing to rotate in the selected region.");
            return;
        }

        // The current editor is tile-based. A quarter-turn transposes the
        // selected cell arrangement; it does not change sprite facing.
        auto rotated = original;
        rotated.width = original.height;
        rotated.height = original.width;
        rotated.rows.assign(rotated.height,
            std::string(static_cast<std::size_t>(rotated.width), '.'));
        auto rotatedGround = rotated;

        for (int y = 0; y < original.height; ++y)
        {
            for (int x = 0; x < original.width; ++x)
            {
                const int newX = clockwise ? original.height - 1 - y : y;
                const int newY = clockwise ? x : original.width - 1 - x;
                rotated.rows[newY][newX] = original.rows[y][x];
                rotatedGround.rows[newY][newX] = originalGround.rows[y][x];
            }
        }

        // Keep the selection's upper-left corner fixed. Never crop the
        // rotation against the map edge, since that would destroy tiles.
        if (selected.x + rotated.width > Columns ||
            selected.y + rotated.height > Rows)
        {
            SetStatus("Rotation canceled: rotated region exceeds map bounds.");
            return;
        }

        m_history.BeginStroke(m_map);
        EditorSelection::Clear(m_map, selected);
        EditorSelection::Clear(m_ground, selected);
        EditorSelection::Paste(m_map, rotated, selected.x, selected.y);
        EditorSelection::Paste(m_ground, rotatedGround, selected.x, selected.y);
        m_worldObjects.RotateRect(selected.x, selected.y,
            selected.width, selected.height, clockwise);
        EndPaintStroke(); // Tiles and props share ONE undoable operation.

        m_selectionRegion = EditorSelection::FromCorners(
            selected.x, selected.y,
            selected.x + rotated.width - 1,
            selected.y + rotated.height - 1);
        m_selectionAnchor.reset();
        m_selectDragging = false;
        m_selectedCell = SDL_Point{selected.x, selected.y};
        m_pendingDiscard = DiscardAction::None;
        UpdateDirtyState();
        SetStatus(std::string("Rotated tiles and props 90 degrees ") +
            (clockwise ? "clockwise." : "counterclockwise.") +
            " Ctrl+Z to undo.");
    }

    void EditorScene::ActivatePaste()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        m_selectDragging = false;
        m_selectionAnchor.reset();
        if (m_clipboard.Empty())
        {
            SetStatus("Nothing copied. Select a rectangle and press Ctrl+C.");
            return;
        }
        m_canvasMode = CanvasMode::Paste;
        RefreshModeHint();
        SetStatus("Paste preview active. Click the grid to place; Esc cancels.");
    }

    void EditorScene::PasteAt(const SDL_Point& cell)
    {
        if (m_clipboard.Empty()) return;
        EndPaintStroke();
        m_history.BeginStroke(m_map);
        const bool changedTiles = EditorSelection::Paste(
            m_map, m_clipboard, cell.x, cell.y);
        const bool changedGround = EditorSelection::Paste(
            m_ground, m_groundClipboard, cell.x, cell.y);
        const bool changedObjects = m_worldObjects.PasteRect(
            m_objectClipboard, cell.x, cell.y,
            m_clipboard.width, m_clipboard.height);
        EndPaintStroke();
        if (changedTiles || changedGround || changedObjects)
        {
            UpdateDirtyState();
            m_pendingDiscard = DiscardAction::None;
            SetStatus("Region pasted. Ctrl+Z undoes this paste; click to paste again.");
        }
        else
        {
            SetStatus("Paste made no changes to this region.");
        }
        m_selectedCell = cell;
    }

    void EditorScene::CancelCanvasMode()
    {
        CancelMoveSelection();
        m_canvasMode = CanvasMode::Paint;
        m_selectDragging = false;
        m_selectionAnchor.reset();
        m_selectionRegion.reset();
        m_leftPainting = false;
        m_rightErasing = false;
        RefreshModeHint();
        SetStatus("Selection/paste canceled; painting tools active.");
    }

    void EditorScene::UndoEdit()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        if (!m_history.Undo(m_map))
        {
            SetStatus("Nothing to undo.");
            return;
        }
        m_pendingDiscard = DiscardAction::None;
        UpdateDirtyState();
        SetStatus("Undo complete. Ctrl+Y to redo.");
    }

    void EditorScene::RedoEdit()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        if (!m_history.Redo(m_map))
        {
            SetStatus("Nothing to redo.");
            return;
        }
        m_pendingDiscard = DiscardAction::None;
        UpdateDirtyState();
        SetStatus("Redo complete. Ctrl+Z to undo.");
    }

    bool EditorScene::CanLaunchPlaytest()
    {
        int spawnCount = 0;
        for (const auto& row : m_map)
        {
            for (char marker : row)
            {
                if (marker == 'P') ++spawnCount;
                else if (marker != '.' && marker != '#' &&
                         marker != 'C' && marker != 'D' &&
                         marker != 'G' && marker != 'E' &&
                         !TerrainMap::IsDecorative(marker))
                {
                    SetStatus("PLAY TEST: unexpected map marker");
                    return false;
                }
            }
        }
        if (spawnCount != 1)
        {
            SetStatus("PLAY TEST: place exactly one player spawn (P)");
            return false;
        }
        m_pendingDiscard = DiscardAction::None;
        // Keep unsaved props together with the in-memory tilemap.
        // Both the Play Test button and F5 pass through this method.
        WorldObjectGameplayBridge::QueueEditorPlaytest(
            m_worldObjects.Objects(), m_ground);
        SDL_Log("EditorScene: launching Play Test with %zu world prop(s)",
                m_worldObjects.Objects().size());
        return true;
    }

    SceneRequest EditorScene::Update(const Input& input, float)
    {
        if (m_dialogMode != FileDialogMode::None)
        {
            // SDL file dialogs are asynchronous. Ignore scene inputs until
            // the callback has handed a result back to the main thread.
            CheckDialogResult();
            return SceneRequest::None;
        }
        if (m_managerOpen)
        {
            // The modal owns all editor input: no painting, F5, or undo
            // shortcuts reach the canvas while file management is open.
            if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
            {
                if (m_managerConfirm != ManagerConfirm::None)
                {
                    m_managerConfirm = ManagerConfirm::None;
                }
                else
                {
                    CloseMapManager();
                }
                return SceneRequest::None;
            }
            if (m_managerConfirm == ManagerConfirm::None)
            {
                ManagerHandleSearch(input);
                if (input.IsKeyPressed(SDL_SCANCODE_UP)) ManagerMoveSelection(-1);
                if (input.IsKeyPressed(SDL_SCANCODE_DOWN)) ManagerMoveSelection(1);
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEUP)) ManagerPage(-1);
                if (input.IsKeyPressed(SDL_SCANCODE_PAGEDOWN)) ManagerPage(1);
                if ((input.IsKeyPressed(SDL_SCANCODE_RETURN) ||
                     input.IsKeyPressed(SDL_SCANCODE_KP_ENTER)) &&
                    ManagerControlEnabled(ManagerControl::Open))
                    ManagerOpenSelected();
            }
            if (input.WasLeftMousePressed())
                ManagerHandleClick(input.GetClickX(), input.GetClickY());
            return SceneRequest::None;
        }
        // Object Library is modal: none of the editor shortcuts or canvas
        // painting/selection actions can fire while it is open.
        if (m_objectPalette && m_objectPalette->IsOpen())
        {
            if (const auto chosen = m_objectPalette->Update(input))
            {
                m_activeTool = *chosen;
                m_pendingDiscard = DiscardAction::None;
                EnterPaintMode();
                SetStatus("Selected from Object Library: " + ActiveToolName());
            }
            return SceneRequest::None;
        }
        // Keyboard shortcuts are recognized before pointer painting.
        // Ctrl+Shift+Z is an alternative to Ctrl+Y for Redo.
        const SDL_Keymod mods = SDL_GetModState();
        const bool controlHeld = (mods & SDL_KMOD_CTRL) != 0;
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_O))
        {
            OpenMapManager();
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_S))
        {
            EndPaintStroke();
            SaveMap((mods & SDL_KMOD_SHIFT) != 0);
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_Z))
        {
            if ((mods & SDL_KMOD_SHIFT) != 0) RedoEdit();
            else UndoEdit();
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_Y))
        {
            RedoEdit();
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_C))
        {
            CopySelection();
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_X))
        {
            CopySelection(true);
            return SceneRequest::None;
        }
        if (controlHeld && input.IsKeyPressed(SDL_SCANCODE_V))
        {
            ActivatePaste();
            return SceneRequest::None;
        }
        // B opens the searchable Object Library without changing the map.
        if (!controlHeld && input.IsKeyPressed(SDL_SCANCODE_B))
        {
            OpenObjectBrowser();
            return SceneRequest::None;
        }
        // Rotate a SELECT-mode tile region without affecting Paint/Paste or
        // file-manager keyboard shortcuts. Shift+R rotates the other way.
        if (!controlHeld && input.IsKeyPressed(SDL_SCANCODE_R) &&
            m_canvasMode == CanvasMode::Select)
        {
            RotateSelection((mods & SDL_KMOD_SHIFT) == 0);
            return SceneRequest::None;
        }
        if (input.IsKeyPressed(SDL_SCANCODE_DELETE))
        {
            EraseSelection();
            return SceneRequest::None;
        }
        if (!controlHeld && input.IsKeyPressed(SDL_SCANCODE_V))
        {
            if (m_canvasMode == CanvasMode::Select)
                EnterPaintMode();
            else
                EnterSelectMode();
            return SceneRequest::None;
        }

        if (input.IsKeyPressed(SDL_SCANCODE_F5))
        {
            EndPaintStroke();
            return CanLaunchPlaytest()
                ? SceneRequest::StartPlaytest : SceneRequest::None;
        }

        if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
        {
            if (m_moveDragging)
            {
                CancelMoveSelection();
                SetStatus("Move canceled. Selection remains active.");
                return SceneRequest::None;
            }
            EndPaintStroke();
            if (m_canvasMode != CanvasMode::Paint || m_selectionRegion)
            {
                CancelCanvasMode();
                return SceneRequest::None;
            }
            if (AllowDiscard(DiscardAction::Back))
            {
                return SceneRequest::MainMenu;
            }
            return SceneRequest::None;
        }

        // Optional shortcuts in palette order: 1=Floor ... 8=Erase.
        constexpr std::array<SDL_Scancode, 8> shortcuts{{
            SDL_SCANCODE_1, SDL_SCANCODE_2,
            SDL_SCANCODE_3, SDL_SCANCODE_4,
            SDL_SCANCODE_5, SDL_SCANCODE_6,
            SDL_SCANCODE_7, SDL_SCANCODE_8
        }};
        for (int i = 0; i < static_cast<int>(shortcuts.size()); ++i)
        {
            if (input.IsKeyPressed(shortcuts[i]) && m_objectPalette)
            {
                const int catalogIndex = m_objectPalette->ShortcutIndex(i + 1);
                if (catalogIndex >= 0)
                {
                    m_activeTool = catalogIndex;
                    m_objectPalette->SetActive(catalogIndex);
                    EnterPaintMode();
                    SDL_Log("EditorScene: selected tool %s", ActiveToolName().c_str());
                }
            }
        }

        const float mouseX = input.GetMouseX();
        const float mouseY = input.GetMouseY();
        m_undoHovered = m_undoButton &&
            m_undoButton->Contains(mouseX, mouseY);
        m_redoHovered = m_redoButton &&
            m_redoButton->Contains(mouseX, mouseY);
        m_paintHovered = m_paintButton &&
            m_paintButton->Contains(mouseX, mouseY);
        m_selectHovered = m_selectButton &&
            m_selectButton->Contains(mouseX, mouseY);
        m_pasteHovered = m_pasteButton &&
            m_pasteButton->Contains(mouseX, mouseY);
        for (int i = 0; i < SelectionActionCount; ++i)
            m_selectionHovered[i] = m_selectionButtons[i] &&
                m_selectionButtons[i]->Contains(mouseX, mouseY);
        m_backHovered = m_backButton &&
            m_backButton->Contains(mouseX, mouseY);
        m_playtestHovered = m_playtestButton &&
            m_playtestButton->Contains(mouseX, mouseY);
        for (int i = 0; i < FileActionCount; ++i)
        {
            m_fileHovered[i] = m_fileButtons[i] &&
                m_fileButtons[i]->Contains(mouseX, mouseY);
        }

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

        if ((!leftDown && m_leftPainting) ||
            (!rightDown && m_rightErasing))
        {
            EndPaintStroke();
        }
        if (!leftDown)
        {
            m_leftPainting = false;
        }
        if (!rightDown)
        {
            m_rightErasing = false;
        }
        if (m_moveDragging)
        {
            // Raw pointer coordinates allow an out-of-bounds target to be
            // shown as invalid rather than silently clipping its tiles.
            const SDL_Point pointerCell{
                static_cast<int>(std::floor((mouseX - OriginX) / CellSize)),
                static_cast<int>(std::floor((mouseY - OriginY) / CellSize))
            };
            UpdateMoveSelection(pointerCell);
            if (!leftDown && !rightPressed)
                CommitMoveSelection();
        }
        else if (m_selectDragging)
        {
            if (leftDown && m_hoveredCell && m_selectionAnchor)
            {
                m_selectionRegion = EditorSelection::FromCorners(
                    m_selectionAnchor->x, m_selectionAnchor->y,
                    m_hoveredCell->x, m_hoveredCell->y);
            }
            else if (!leftDown)
            {
                m_selectDragging = false;
                m_selectionAnchor.reset();
                if (m_selectionRegion)
                    SetStatus("Selected " +
                        std::to_string(m_selectionRegion->width) + "x" +
                        std::to_string(m_selectionRegion->height) +
                        " cells. Drag inside to move; Shift+drag starts a new selection.");
            }
        }

        if (input.WasLeftMousePressed())
        {
            const float clickX = input.GetClickX();
            const float clickY = input.GetClickY();
            if (m_undoButton && m_undoButton->Contains(clickX, clickY))
            {
                UndoEdit();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            if (m_redoButton && m_redoButton->Contains(clickX, clickY))
            {
                RedoEdit();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            if (m_paintButton && m_paintButton->Contains(clickX, clickY))
            {
                EnterPaintMode();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            if (m_selectButton && m_selectButton->Contains(clickX, clickY))
            {
                EnterSelectMode();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            if (m_pasteButton && m_pasteButton->Contains(clickX, clickY))
            {
                ActivatePaste();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            for (int i = 0; i < SelectionActionCount; ++i)
            {
                if (m_selectionButtons[i] &&
                    m_selectionButtons[i]->Contains(clickX, clickY))
                {
                    if (m_canvasMode == CanvasMode::Select && m_selectionRegion)
                    {
                        switch (static_cast<SelectionAction>(i))
                        {
                        case SelectionAction::Copy: CopySelection(); break;
                        case SelectionAction::Cut: CopySelection(true); break;
                        case SelectionAction::Clear: EraseSelection(); break;
                        case SelectionAction::Count: break;
                        }
                    }
                    m_wasRightDown = rightDown;
                    return SceneRequest::None;
                }
            }

            if (m_playtestButton &&
                m_playtestButton->Contains(clickX, clickY))
            {
                EndPaintStroke();
                m_leftPainting = false;
                m_wasRightDown = rightDown;
                return CanLaunchPlaytest()
                    ? SceneRequest::StartPlaytest : SceneRequest::None;
            }

            if (m_backButton && m_backButton->Contains(clickX, clickY))
            {
                EndPaintStroke();
                m_wasRightDown = rightDown;
                if (AllowDiscard(DiscardAction::Back))
                {
                    return SceneRequest::MainMenu;
                }
                return SceneRequest::None;
            }

            for (int i = 0; i < FileActionCount; ++i)
            {
                if (m_fileButtons[i] &&
                    m_fileButtons[i]->Contains(clickX, clickY))
                {
                    EndPaintStroke();
                    m_leftPainting = false;
                    DoFileAction(static_cast<FileAction>(i));
                    m_wasRightDown = rightDown;
                    return SceneRequest::None;
                }
            }

            if (m_objectPalette &&
                m_objectPalette->SidebarButtonContains(clickX, clickY))
            {
                OpenObjectBrowser();
                m_wasRightDown = rightDown;
                return SceneRequest::None;
            }
            else
            {
                SDL_Point cell{};
                if (CellAt(clickX, clickY, cell))
                {
                    if (m_canvasMode == CanvasMode::Select)
                    {
                        if ((mods & SDL_KMOD_SHIFT) == 0 && CellInSelection(cell))
                            BeginMoveSelection(cell);
                        else
                            BeginSelection(cell);
                    }
                    else if (m_canvasMode == CanvasMode::Paste)
                        PasteAt(cell);
                    else
                    {
                        m_leftPainting = true;
                        PaintCell(cell, ActiveToolMarker());
                    }
                }
            }
        }

        if (rightPressed && m_moveDragging)
        {
            CancelMoveSelection();
            SetStatus("Move canceled. Selection remains active.");
            m_wasRightDown = rightDown;
            return SceneRequest::None;
        }
        if (rightPressed && m_canvasMode != CanvasMode::Paint)
        {
            CancelCanvasMode();
            m_wasRightDown = rightDown;
            return SceneRequest::None;
        }
        if (rightPressed)
        {
            SDL_Point cell{};
            if (CellAt(mouseX, mouseY, cell))
            {
                m_rightErasing = true;
                PaintCell(cell, 'X');
            }
        }

        // Continue painting while dragging across the grid. PaintCell avoids
        // repeated logging for an unchanged cell.
        if (leftDown && m_canvasMode == CanvasMode::Select &&
            m_selectDragging && m_hoveredCell && m_selectionAnchor)
        {
            m_selectionRegion = EditorSelection::FromCorners(
                m_selectionAnchor->x, m_selectionAnchor->y,
                m_hoveredCell->x, m_hoveredCell->y);
        }
        if (leftDown && m_canvasMode == CanvasMode::Paint &&
            m_leftPainting && m_hoveredCell)
        {
            PaintCell(*m_hoveredCell, ActiveToolMarker());
        }
        if (rightDown && m_canvasMode == CanvasMode::Paint &&
            m_rightErasing && m_hoveredCell)
        {
            PaintCell(*m_hoveredCell, 'X');
        }

        m_wasRightDown = rightDown;
        return SceneRequest::None;
    }

    std::string EditorScene::ShortName(
        const std::string& name, std::size_t max) const
    {
        if (name.size() <= max) return name;
        return name.substr(0, max > 3 ? max - 3 : 0) + "...";
    }

    void EditorScene::SetStatus(const std::string& message)
    {
        SDL_Log("EditorScene: %s", message.c_str());
        if (m_renderer && !m_regularFontPath.empty())
        {
            m_statusLabel = std::make_unique<Text>(
                m_renderer, m_regularFontPath, 12.0f,
                ShortName(message, 108));
        }
    }

    void EditorScene::UpdateFileLabels()
    {
        if (!m_renderer || m_regularFontPath.empty()) return;

        const std::string name = m_editingPath.empty()
            ? "UNTITLED"
            : m_editingPath.filename().string();
        const std::string label =
            "EDITING: " + ShortName(name, 36) +
            (m_editingBundled ? "  [BUNDLED / READ-ONLY]" : "") +
            (m_dirty ? "  * UNSAVED" : "");
        m_workingLabel = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 13.0f, label);

        std::string browse;
        if (m_availableMaps.empty())
        {
            browse = "NO MAP FILES";
        }
        else
        {
            const auto& selected = m_availableMaps[m_browseIndex];
            browse = (selected.bundled ? "BUILT-IN: " : "USER: ") +
                ShortName(selected.name, 20) + "  (" +
                std::to_string(m_browseIndex + 1) + "/" +
                std::to_string(m_availableMaps.size()) + ")";
        }
        m_browseLabel = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 12.0f, browse);
    }

    void EditorScene::RefreshFiles(const std::filesystem::path& preferred)
    {
        const std::filesystem::path prior =
            preferred.empty() && !m_availableMaps.empty()
                ? m_availableMaps[m_browseIndex].path : preferred;
        m_availableMaps = EditorMapIO::List(m_bundledDir, m_userDir);
        m_browseIndex = 0;
        for (std::size_t i = 0; i < m_availableMaps.size(); ++i)
        {
            if (m_availableMaps[i].path == prior)
            {
                m_browseIndex = i;
                break;
            }
        }
        m_pendingDiscard = DiscardAction::None;
        m_deleteConfirmation.clear();
        UpdateFileLabels();
        if (m_managerOpen) RefreshManagerList();
    }

    void EditorScene::Browse(int direction)
    {
        if (m_availableMaps.empty())
        {
            SetStatus("No .txt maps found; create and save a new map first.");
            return;
        }
        const int count = static_cast<int>(m_availableMaps.size());
        const int selected = static_cast<int>(m_browseIndex);
        m_browseIndex = static_cast<std::size_t>(
            (selected + direction + count) % count);
        m_pendingDiscard = DiscardAction::None;
        m_deleteConfirmation.clear();
        UpdateFileLabels();
        SetStatus("Selected " + m_availableMaps[m_browseIndex].name +
                  "; click LOAD to open it.");
    }

    bool EditorScene::AllowDiscard(DiscardAction action)
    {
        if (!m_dirty)
        {
            m_pendingDiscard = DiscardAction::None;
            return true;
        }
        if (m_pendingDiscard == action)
        {
            m_pendingDiscard = DiscardAction::None;
            return true;
        }
        m_pendingDiscard = action;
        const char* label = action == DiscardAction::New ? "NEW"
            : action == DiscardAction::Load ? "LOAD" : "EXIT EDITOR / ESC";
        SetStatus(std::string("Unsaved changes: press ") + label +
                  " again to discard them.");
        return false;
    }

    void EditorScene::ClearDraft()
    {
        CancelMoveSelection();
        m_map = EditorMapIO::Blank();
        m_ground = EditorMapIO::Blank();
        m_worldObjects.Clear();
        m_history.Reset(m_map);
        m_selectedCell.reset();
        m_canvasMode = CanvasMode::Paint;
        m_selectionRegion.reset();
        m_selectionAnchor.reset();
        m_selectDragging = false;
        m_editingPath.clear();
        m_editingBundled = false;
        m_dirty = false;
        m_pendingDiscard = DiscardAction::None;
        m_deleteConfirmation.clear();
        RefreshModeHint();
        UpdateFileLabels();
        SetStatus("New blank map. Place a player spawn (P) before saving.");
    }

    bool EditorScene::SaveMap(bool saveAs)
    {
        // Save As (and the first Save of an untitled/bundled map) should let
        // the player enter a filename instead of silently generating one.
        if (saveAs || m_editingPath.empty() || m_editingBundled)
        {
            OpenSaveAsDialog();
            return false; // The asynchronous dialog will finish the save.
        }

        return SaveMapAt(m_editingPath, false);
    }

    bool EditorScene::SaveMapAt(const std::filesystem::path& destination,
                                bool createNew)
    {
        if (destination.empty())
        {
            SetStatus("SAVE FAILED: no filename was selected.");
            return false;
        }

        std::string error;
        if (!EditorMapIO::Write(destination, m_map,
                                !createNew, error))
        {
            SetStatus("SAVE FAILED: " + error);
            return false;
        }
        if (!m_worldObjects.Write(destination, error))
        {
            // Preserve the map path when the .txt file succeeds but its
            // object companion fails. The next ordinary Save can retry.
            m_editingPath = destination;
            m_editingBundled = false;
            RefreshFiles(destination);
            SetStatus("OBJECT SAVE FAILED (tiles saved): " + error);
            return false;
        }

        if (!TerrainMap::Write(destination, m_ground, error))
        {
            m_editingPath = destination;
            m_editingBundled = false;
            RefreshFiles(destination);
            SetStatus("TERRAIN SAVE FAILED (map saved): " + error);
            return false;
        }

        m_editingPath = destination;
        m_editingBundled = false;
        m_history.MarkSaved(m_map);
        m_dirty = false;
        m_pendingDiscard = DiscardAction::None;
        RefreshFiles(destination);
        SetStatus("Saved user_maps/" + destination.filename().string() +
                  (createNew ? " (new file)." : " (previous copy in .bak)."));
        return true;
    }

    void EditorScene::OpenSaveAsDialog()
    {
        if (m_dialogMode != FileDialogMode::None) return;

        std::error_code ec;
        std::filesystem::create_directories(m_userDir, ec);
        if (ec)
        {
            SetStatus("SAVE AS FAILED: cannot open user_maps directory: " +
                      ec.message());
            return;
        }

        // Windows' native Save dialog gets an editable, suggested filename.
        // All DreamBox user maps live in user_maps; their .objects companions
        // are written automatically using the same base name.
        const std::filesystem::path suggested = m_editingPath.empty()
            ? std::filesystem::path("untitled_map.txt")
            : m_editingPath.filename();
        const auto initialU8 = (m_userDir / suggested).u8string();
        const std::string initial(
            reinterpret_cast<const char*>(initialU8.data()),
            initialU8.size());

        m_fileDialog = std::make_shared<FileDialogState>();
        m_dialogMode = FileDialogMode::SaveAs;
        m_dialogTarget.clear();
        SDL_ShowSaveFileDialog(
            OnFileDialogResult,
            new std::shared_ptr<FileDialogState>(m_fileDialog),
            SDL_GetRenderWindow(m_renderer),
            MapFilters, 1, initial.c_str());
        SetStatus("SAVE AS: enter a filename in the user_maps folder.");
    }

    void EditorScene::SaveAsChosen(const std::filesystem::path& chosen)
    {
        std::filesystem::path destination = chosen;
        if (destination.empty() || !destination.has_filename())
        {
            SetStatus("SAVE AS: enter a map filename.");
            return;
        }

        // Some native dialogs apply the extension automatically; others do
        // not. Accept either form, but never create non-.txt map files.
        if (destination.extension().empty())
            destination += ".txt";
        else if (Lowercase(destination.extension().string()) != ".txt")
        {
            SetStatus("SAVE AS: filename must end in .txt.");
            return;
        }
        if (destination.stem().empty())
        {
            SetStatus("SAVE AS: enter a name before .txt.");
            return;
        }

        std::error_code ec;
        // Keep saved maps visible in Map Manager. Native dialogs can browse
        // elsewhere, so reject those paths instead of silently ignoring the
        // folder that was selected.
        if (!std::filesystem::equivalent(destination.parent_path(), m_userDir, ec)
            || ec)
        {
            SetStatus("SAVE AS: choose a filename inside user_maps.");
            return;
        }

        // Never silently overwrite a different map or orphaned .objects file.
        // Saving to the same existing map is an ordinary Save, with backup.
        bool sameAsCurrent = !m_editingBundled &&
                             !m_editingPath.empty() &&
                             destination == m_editingPath;
        if (!sameAsCurrent && !m_editingBundled &&
            !m_editingPath.empty())
        {
            std::error_code eqError;
            sameAsCurrent = std::filesystem::equivalent(
                destination, m_editingPath, eqError) && !eqError;
        }
        if (!sameAsCurrent)
        {
            std::error_code existsError;
            const bool mapExists = std::filesystem::exists(destination, existsError);
            if (existsError)
            {
                SetStatus("SAVE AS FAILED: " + existsError.message());
                return;
            }
            const bool objectsExist = std::filesystem::exists(
                WorldObjectLayer::SidecarPath(destination), existsError);
            if (existsError)
            {
                SetStatus("SAVE AS FAILED: " + existsError.message());
                return;
            }
            const bool terrainExists = std::filesystem::exists(
                TerrainMap::SidecarPath(destination), existsError);
            if (existsError)
            {
                SetStatus("SAVE AS FAILED: " + existsError.message());
                return;
            }
            if (mapExists || objectsExist || terrainExists)
            {
                SetStatus("SAVE AS: this name already exists. Choose another name.");
                return;
            }
        }

        SaveMapAt(destination, !sameAsCurrent);
    }

    bool EditorScene::LoadSelectedMap()
    {
        if (m_availableMaps.empty())
        {
            SetStatus("No maps available to load.");
            return false;
        }
        const auto entry = m_availableMaps[m_browseIndex];
        Map loaded = EditorMapIO::Blank();
        std::string error;
        if (!EditorMapIO::Read(entry.path, loaded, error))
        {
            SetStatus("LOAD FAILED: " + error);
            return false;
        }
        Map loadedGround = EditorMapIO::Blank();
        if (!TerrainMap::ReadOverlay(entry.path, loaded, loadedGround, error))
        {
            SetStatus("TERRAIN LOAD FAILED: " + error);
            return false;
        }
        WorldObjectLayer loadedObjects;
        if (!loadedObjects.Read(entry.path, error))
        {
            SetStatus("OBJECT LOAD FAILED: " + error);
            return false;
        }
        CancelMoveSelection();
        m_map = loaded;
        m_ground = loadedGround;
        m_worldObjects.Restore(loadedObjects.Objects());
        m_history.Reset(m_map);
        m_editingPath = entry.path;
        m_editingBundled = entry.bundled;
        m_dirty = false;
        m_selectedCell.reset();
        m_canvasMode = CanvasMode::Paint;
        m_selectionRegion.reset();
        m_selectionAnchor.reset();
        m_selectDragging = false;
        m_pendingDiscard = DiscardAction::None;
        RefreshModeHint();
        UpdateFileLabels();
        SetStatus("Loaded " + entry.name +
            (entry.bundled ? " (bundled, save makes a copy)." : " (user map)."));
        return true;
    }

    void EditorScene::DoFileAction(FileAction action)
    {
        EndPaintStroke();
        switch (action)
        {
        case FileAction::Maps: OpenMapManager(); break;
        case FileAction::Save: SaveMap(false); break;
        case FileAction::SaveAs: SaveMap(true); break;
        case FileAction::Count: break;
        }
    }

    // SDL may call the native file dialog callback from another thread.
    // The callback only copies the result into shared state under a mutex.
    // It never modifies EditorScene or renders anything.
    void SDLCALL EditorScene::OnFileDialogResult(
        void* userdata, const char* const* filelist, int)
    {
        using Token = std::shared_ptr<FileDialogState>;
        std::unique_ptr<Token> token(static_cast<Token*>(userdata));
        auto state = *token;
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!filelist)
        {
            state->error = "Native file dialog failed";
        }
        else if (!filelist[0])
        {
            state->canceled = true;
        }
        else
        {
            state->pathUtf8 = filelist[0];
        }
        state->done = true;
    }

    void EditorScene::OpenImportDialog()
    {
        if (m_dialogMode != FileDialogMode::None) return;
        m_fileDialog = std::make_shared<FileDialogState>();
        m_dialogMode = FileDialogMode::Import;
        m_dialogTarget.clear();
        const std::string initial = m_userDir.string() + "/";
        SDL_ShowOpenFileDialog(
            OnFileDialogResult,
            new std::shared_ptr<FileDialogState>(m_fileDialog),
            SDL_GetRenderWindow(m_renderer),
            MapFilters, 1, initial.c_str(), false);
        SetStatus("IMPORT: choose an external 32x18 .txt map with one spawn.");
    }

    void EditorScene::OpenRenameDialog()
    {
        if (m_dialogMode != FileDialogMode::None) return;
        if (m_availableMaps.empty())
        {
            SetStatus("RENAME: no map selected.");
            return;
        }
        const auto& entry = m_availableMaps[m_browseIndex];
        if (entry.bundled)
        {
            SetStatus("RENAME: bundled maps are read-only; Save As first.");
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(m_userDir, ec);
        if (ec)
        {
            SetStatus("RENAME: cannot open user_maps directory.");
            return;
        }
        m_dialogTarget = entry.path;
        m_fileDialog = std::make_shared<FileDialogState>();
        m_dialogMode = FileDialogMode::Rename;
        // Native Save As dialog provides an ordinary filename field. It
        // does NOT write anything; EditorMapIO performs the rename afterward.
        const std::string initial = entry.path.string();
        SDL_ShowSaveFileDialog(
            OnFileDialogResult,
            new std::shared_ptr<FileDialogState>(m_fileDialog),
            SDL_GetRenderWindow(m_renderer),
            MapFilters, 1, initial.c_str());
        SetStatus("RENAME: choose a NEW .txt filename inside user_maps.");
    }

    void EditorScene::CheckDialogResult()
    {
        auto state = m_fileDialog;
        if (!state) return;
        std::string chosen, failure;
        bool canceled = false;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (!state->done) return;
            chosen = std::move(state->pathUtf8);
            failure = std::move(state->error);
            canceled = state->canceled;
        }
        const FileDialogMode mode = m_dialogMode;
        m_dialogMode = FileDialogMode::None;
        m_fileDialog.reset();
        if (!failure.empty())
        {
            SetStatus("FILE DIALOG: " + failure);
            return;
        }
        if (canceled || chosen.empty())
        {
            SetStatus("File dialog canceled.");
            return;
        }
        // SDL returns UTF-8 paths, including on Windows.
        const auto chosenPath = std::filesystem::path(
            std::u8string(reinterpret_cast<const char8_t*>(chosen.data()),
                          chosen.size()));
        if (mode == FileDialogMode::Import)
        {
            std::filesystem::path imported;
            std::string error;
            if (!EditorMapIO::ImportMap(
                chosenPath, m_bundledDir, m_userDir, imported, error))
            {
                SetStatus("IMPORT FAILED: " + error);
                return;
            }
            RefreshFiles(imported); // Do not discard or load the current draft.
            if (m_managerOpen)
            {
                m_managerView = ManagerView::User;
                m_managerSearch.clear();
                m_managerPage = 0;
                m_managerSelectedPath = imported;
                RefreshManagerList();
            }
            SetStatus("Imported " + imported.filename().string() +
                "; select OPEN to edit it.");
        }
        else if (mode == FileDialogMode::Rename)
        {
            RenameSelected(chosenPath);
        }
        else if (mode == FileDialogMode::SaveAs)
        {
            SaveAsChosen(chosenPath);
        }
    }

    void EditorScene::RenameSelected(const std::filesystem::path& chosen)
    {
        std::error_code ec;
        // A save dialog may allow navigation. Renaming is restricted to the
        // existing user_maps directory, even if a different folder was chosen.
        const bool rightFolder = std::filesystem::equivalent(
            chosen.parent_path(), m_userDir, ec);
        if (ec || !rightFolder)
        {
            SetStatus("RENAME: choose a filename inside user_maps only.");
            return;
        }
        std::filesystem::path renamed;
        std::string error;
        if (!EditorMapIO::RenameUserMap(
            m_dialogTarget, m_bundledDir, m_userDir,
            chosen.filename().string(), renamed, error))
        {
            SetStatus("RENAME FAILED: " + error);
            return;
        }
        std::string objectError;
        const bool objectMoved = WorldObjectLayer::MoveSidecar(
            m_dialogTarget, renamed, objectError);
        std::string terrainError;
        const bool terrainMoved = TerrainMap::MoveSidecar(
            m_dialogTarget, renamed, terrainError);
        if (m_editingPath == m_dialogTarget)
            m_editingPath = renamed;
        m_dialogTarget.clear();
        RefreshFiles(renamed);
        if (m_managerOpen)
        {
            m_managerView = ManagerView::User;
            m_managerSearch.clear();
            m_managerPage = 0;
            m_managerSelectedPath = renamed;
            RefreshManagerList();
        }
        SetStatus(!objectMoved ? "Map renamed; object metadata move failed: " + objectError
            : !terrainMoved ? "Map renamed; terrain move failed: " + terrainError
            : "Renamed user map to " + renamed.filename().string() + ".");
    }

    void EditorScene::DeleteSelected()
    {
        if (m_availableMaps.empty())
        {
            SetStatus("DELETE: no map selected.");
            return;
        }
        const auto entry = m_availableMaps[m_browseIndex];
        if (entry.bundled)
        {
            SetStatus("DELETE: bundled maps cannot be deleted.");
            return;
        }
        if (m_deleteConfirmation != entry.path)
        {
            m_deleteConfirmation = entry.path;
            SetStatus("DELETE: click DELETE again to move " + entry.name +
                " to .trash (loaded draft resets if same map).");
            return;
        }
        m_deleteConfirmation.clear();
        std::filesystem::path moved;
        std::string error;
        if (!EditorMapIO::TrashUserMap(entry.path, m_userDir, moved, error))
        {
            SetStatus("DELETE FAILED: " + error);
            return;
        }
        std::string objectError;
        const bool objectMoved = WorldObjectLayer::MoveSidecar(
            entry.path, moved, objectError);
        std::string terrainError;
        const bool terrainMoved = TerrainMap::MoveSidecar(
            entry.path, moved, terrainError);
        const bool deletingCurrent = entry.path == m_editingPath;
        if (deletingCurrent) ClearDraft();
        RefreshFiles();
        SetStatus(!objectMoved ? "Map trashed; object metadata move failed: " + objectError
            : !terrainMoved ? "Map trashed; terrain move failed: " + terrainError
            : "Moved " + entry.name + " into user_maps/.trash.");
    }

    void EditorScene::RenderTerrain(
        SDL_Renderer* renderer,
        const SDL_FRect& destination,
        char terrain,
        int row,
        int column
    ) const
    {
        if (TerrainMap::IsDecorative(terrain))
        {
            TerrainMap::RenderTile(renderer, terrain, destination, row, column);
            return;
        }
        const bool wall = terrain == '#';
        if (m_terrainTexture && m_terrainTexture->IsLoaded())
        {
            // Match Tilemap::Render: frame 0 = floor, frame 1 = wall.
            const SDL_FRect source{
                wall ? TerrainFrameSize : 0.0f,
                0.0f, TerrainFrameSize, TerrainFrameSize
            };
            m_terrainTexture->Render(renderer, source, destination);
            return;
        }

        // Retain readable map cells if the terrain PNG is absent/invalid.
        if (wall)
        {
            Fill(renderer, destination, 104, 124, 145);
            Outline(renderer, destination, 63, 77, 94);
        }
        else if ((row + column) % 2 == 0)
        {
            Fill(renderer, destination, 50, 67, 81);
        }
        else
        {
            Fill(renderer, destination, 54, 73, 88);
        }
    }

    void EditorScene::RenderMarker(
        SDL_Renderer* renderer,
        char marker,
        const SDL_FRect& cell
    ) const
    {
        // Terrain (floor or wall) is drawn first by RenderTerrain().
        // The following markers appear on top of floor. The editor uses
        // static frame 0, not any of the runtime animation/interaction logic.
        const float x = cell.x;
        const float y = cell.y;
        const float scale = cell.w / CellSize; // also works in palette swatches
        const auto box = [=](float dx, float dy, float w, float h)
        {
            return SDL_FRect{
                x + dx * scale, y + dy * scale,
                w * scale, h * scale
            };
        };
        const SDL_FRect firstFrame{
            0.0f, 0.0f, ObjectFrameSize, ObjectFrameSize
        };

        switch (marker)
        {
        case 'C':
            if (m_chestTexture && m_chestTexture->IsLoaded())
            {
                m_chestTexture->Render(renderer, firstFrame, cell);
                return;
            }
            Fill(renderer, box(4, 8, 20, 15), 159, 92, 42);
            Fill(renderer, box(4, 8, 20, 5), 105, 56, 28);
            Fill(renderer, box(13, 12, 4, 6), 242, 193, 62);
            Outline(renderer, box(4, 8, 20, 15), 51, 31, 23);
            break;

        case 'D':
            if (m_doorTexture && m_doorTexture->IsLoaded())
            {
                m_doorTexture->Render(renderer, firstFrame, cell);
                return;
            }
            Fill(renderer, box(5, 3, 18, 23), 116, 132, 155);
            Fill(renderer, box(8, 6, 12, 18), 110, 65, 37);
            Fill(renderer, box(17, 15, 2, 2), 255, 201, 75);
            Outline(renderer, box(5, 3, 18, 23), 41, 49, 67);
            break;

        case 'G':
            if (m_goldTexture && m_goldTexture->IsLoaded())
            {
                m_goldTexture->Render(renderer, firstFrame, cell);
                return;
            }
            Fill(renderer, box(6, 15, 10, 7), 244, 175, 18);
            Fill(renderer, box(12, 11, 10, 10), 255, 208, 41);
            Fill(renderer, box(9, 17, 4, 2), 255, 235, 126);
            break;

        case 'P':
            // Keep spawn location unmistakable. It is an editor marker,
            // not an instantiated player that can move or collide.
            Fill(renderer, box(8, 5, 12, 12), 240, 182, 141);
            Fill(renderer, box(10, 17, 8, 7), 53, 58, 88);
            Outline(renderer, box(8, 5, 12, 19), 32, 33, 43);
            break;

        case 'E':
            // An exit is currently a gameplay marker, not a PNG asset.
            Outline(renderer, box(5, 5, 18, 18), 61, 207, 190);
            Outline(renderer, box(8, 8, 12, 12), 61, 207, 190);
            break;

        default:
            // '.' and '#' are handled in RenderTerrain().
            break;
        }
    }

    void EditorScene::RenderPastePreview(SDL_Renderer* renderer) const
    {
        if (m_canvasMode != CanvasMode::Paste || !m_hoveredCell ||
            m_clipboard.Empty()) return;

        const int visibleCols = std::min(m_clipboard.width,
            Columns - m_hoveredCell->x);
        const int visibleRows = std::min(m_clipboard.height,
            Rows - m_hoveredCell->y);
        if (visibleCols <= 0 || visibleRows <= 0) return;

        const SDL_FRect bounds{
            OriginX + m_hoveredCell->x * CellSize,
            OriginY + m_hoveredCell->y * CellSize,
            visibleCols * CellSize, visibleRows * CellSize
        };

        bool composited = false;
        if (m_pastePreviewTarget)
        {
            SDL_Texture* original = SDL_GetRenderTarget(renderer);
            if (SDL_SetRenderTarget(renderer, m_pastePreviewTarget))
            {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
                SDL_RenderClear(renderer);
                for (int row = 0; row < visibleRows; ++row)
                {
                    for (int col = 0; col < visibleCols; ++col)
                    {
                        const char marker = m_clipboard.rows[row][col];
                        const char ground = m_groundClipboard.rows[row][col];
                        const SDL_FRect cell{
                            col * CellSize, row * CellSize,
                            CellSize, CellSize
                        };
                        RenderTerrain(renderer, cell,
                            marker != '#' && TerrainMap::IsDecorative(ground)
                                ? ground : marker, row, col);
                        RenderMarker(renderer, marker, cell);
                    }
                }
                SDL_SetRenderTarget(renderer, original);
                const SDL_FRect src{
                    0.0f, 0.0f, visibleCols * CellSize,
                    visibleRows * CellSize
                };
                SDL_RenderTexture(renderer, m_pastePreviewTarget,
                    &src, &bounds);
                composited = true;
            }
        }

        // If render-to-texture is unsupported, retain a useful target guide.
        SDL_BlendMode previousBlend = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &previousBlend);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 255, 205, 90,
            composited ? 22 : 66);
        SDL_RenderFillRect(renderer, &bounds);
        SDL_SetRenderDrawBlendMode(renderer, previousBlend);
        for (const auto& object : m_objectClipboard)
        {
            const int col = m_hoveredCell->x + object.x;
            const int row = m_hoveredCell->y + object.y;
            if (col < 0 || row < 0 || col >= Columns || row >= Rows) continue;
            const SDL_FRect rect{OriginX + col * CellSize,
                OriginY + row * CellSize, CellSize, CellSize};
            WorldObjectLayer::DrawIcon(renderer, object.type, rect,
                object.quarterTurns, 195);
        }
        Outline(renderer, bounds, 255, 211, 96);
    }


    void EditorScene::RenderMovePreview(SDL_Renderer* renderer) const
    {
        if (!m_moveDragging || !m_moveTargetRegion ||
            m_moveClipboard.Empty()) return;

        const auto& target = *m_moveTargetRegion;
        const SDL_FRect bounds{
            OriginX + target.x * CellSize,
            OriginY + target.y * CellSize,
            target.width * CellSize,
            target.height * CellSize
        };
        if (m_moveValid && m_pastePreviewTarget && m_moveSourceRegion &&
            (target.x != m_moveSourceRegion->x ||
             target.y != m_moveSourceRegion->y))
        {
            SDL_Texture* oldTarget = SDL_GetRenderTarget(renderer);
            if (SDL_SetRenderTarget(renderer, m_pastePreviewTarget))
            {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
                SDL_RenderClear(renderer);
                for (int y = 0; y < m_moveClipboard.height; ++y)
                {
                    for (int x = 0; x < m_moveClipboard.width; ++x)
                    {
                        const char marker = m_moveClipboard.rows[y][x];
                        const char ground = m_moveGroundClipboard.rows[y][x];
                        const SDL_FRect cell{
                            x * CellSize, y * CellSize, CellSize, CellSize
                        };
                        RenderTerrain(renderer, cell,
                            marker != '#' && TerrainMap::IsDecorative(ground)
                                ? ground : marker, y, x);
                        RenderMarker(renderer, marker, cell);
                    }
                }
                SDL_SetRenderTarget(renderer, oldTarget);
                const SDL_FRect src{
                    0.0f, 0.0f,
                    m_moveClipboard.width * CellSize,
                    m_moveClipboard.height * CellSize
                };
                SDL_RenderTexture(renderer, m_pastePreviewTarget, &src, &bounds);
            }
        }

        SDL_BlendMode prior = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &prior);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, m_moveValid ? 60 : 230,
            m_moveValid ? 215 : 90, m_moveValid ? 165 : 90, 40);
        SDL_RenderFillRect(renderer, &bounds);
        SDL_SetRenderDrawBlendMode(renderer, prior);
        if (m_moveValid)
            for (const auto& object : m_moveObjectClipboard)
            {
                const int col = target.x + object.x;
                const int row = target.y + object.y;
                if (col < 0 || row < 0 || col >= Columns || row >= Rows) continue;
                const SDL_FRect rect{OriginX + col * CellSize,
                    OriginY + row * CellSize, CellSize, CellSize};
                WorldObjectLayer::DrawIcon(renderer, object.type, rect,
                    object.quarterTurns, 195);
            }
        Outline(renderer, bounds,
            m_moveValid ? 60 : 230,
            m_moveValid ? 215 : 90,
            m_moveValid ? 165 : 90);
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
            m_helpText->RenderCentered(renderer, 640.0f, 78.0f);
        }
        if (m_workingLabel)
        {
            m_workingLabel->RenderCentered(renderer, 640.0f, 108.0f);
        }

        // Draw textured terrain, then static previews on top of each cell.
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

                const char marker = m_map[row][col];
                RenderTerrain(renderer, cell,
                    TerrainMap::VisibleGround(m_map, m_ground, row, col), row, col);
                RenderMarker(renderer, marker, cell);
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

        // Props are independent of the tile grid and rendered in one pass.
        m_worldObjects.Render(renderer, OriginX, OriginY, CellSize);

        // Rectangular selection and paste target overlays. These are
        // purely visual; the grid changes only when the user pastes.
        if (m_selectionRegion && m_canvasMode != CanvasMode::Paste)
        {
            const auto& region = *m_selectionRegion;
            const SDL_FRect selectionBounds{
                OriginX + region.x * CellSize,
                OriginY + region.y * CellSize,
                region.width * CellSize,
                region.height * CellSize
            };
            SDL_BlendMode oldBlend = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &oldBlend);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 75, 178, 230, 55);
            SDL_RenderFillRect(renderer, &selectionBounds);
            SDL_SetRenderDrawBlendMode(renderer, oldBlend);
            Outline(renderer, selectionBounds, 106, 210, 255);
        }
        RenderPastePreview(renderer);
        RenderMovePreview(renderer);

        if (m_selectedCell && m_canvasMode == CanvasMode::Paint &&
            !m_selectionRegion)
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
        if (m_objectPalette)
        {
            m_objectPalette->RenderSidebar(renderer,
                [this](SDL_Renderer* target, const EditorObjectPalette::Entry& entry,
                    const SDL_FRect& swatch)
                {
                    const char marker = entry.tileMarker;
                    if (WorldObjectLayer::Supports(entry.id))
                    {
                        Fill(target, swatch, 35, 49, 59);
                        WorldObjectLayer::DrawIcon(target, entry.id, swatch);
                    }
                    else if (marker == 'X')
                    {
                        Fill(target, swatch, 113, 125, 142);
                        Outline(target, swatch, 35, 43, 55);
                    }
                    else
                    {
                        RenderTerrain(target, swatch, marker, 0, 0);
                        RenderMarker(target, marker, swatch);
                    }
                });
        }

        if (m_undoButton)
        {
            m_undoButton->Render(renderer, false, m_undoHovered);
        }
        if (m_redoButton)
        {
            m_redoButton->Render(renderer, false, m_redoHovered);
        }
        if (m_paintButton)
            m_paintButton->Render(renderer,
                m_canvasMode == CanvasMode::Paint, m_paintHovered);
        if (m_selectButton)
            m_selectButton->Render(renderer,
                m_canvasMode == CanvasMode::Select, m_selectHovered);
        if (m_pasteButton)
            m_pasteButton->Render(renderer,
                m_canvasMode == CanvasMode::Paste, m_pasteHovered);

        if (m_pasteButton && m_clipboard.Empty())
        {
            SDL_BlendMode prior = SDL_BLENDMODE_NONE;
            SDL_GetRenderDrawBlendMode(renderer, &prior);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            const SDL_FRect pasteBounds{540.0f, 647.0f, 82.0f, 36.0f};
            SDL_SetRenderDrawColor(renderer, 24, 31, 40, 145);
            SDL_RenderFillRect(renderer, &pasteBounds);
            SDL_SetRenderDrawBlendMode(renderer, prior);
        }

        // Copy/Cut/Clear are relevant only when a region exists. Keep their
        // labels visible but visually dim their disabled state.
        for (int i = 0; i < SelectionActionCount; ++i)
        {
            if (!m_selectionButtons[i]) continue;
            const bool selectionActive =
                m_canvasMode == CanvasMode::Select && m_selectionRegion.has_value();
            m_selectionButtons[i]->Render(renderer, false,
                selectionActive && m_selectionHovered[i]);
            if (!selectionActive)
            {
                SDL_BlendMode prior = SDL_BLENDMODE_NONE;
                SDL_GetRenderDrawBlendMode(renderer, &prior);
                SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                constexpr std::array<SDL_FRect, SelectionActionCount> bounds{{
                    {638.0f, 647.0f, 76.0f, 36.0f},
                    {722.0f, 647.0f, 70.0f, 36.0f},
                    {800.0f, 647.0f, 85.0f, 36.0f}
                }};
                const SDL_FRect button = bounds[i];
                SDL_SetRenderDrawColor(renderer, 24, 31, 40, 155);
                SDL_RenderFillRect(renderer, &button);
                SDL_SetRenderDrawBlendMode(renderer, prior);
            }
        }
        if (m_backButton)
        {
            m_backButton->Render(renderer, false, m_backHovered);
        }
        if (m_playtestButton)
        {
            m_playtestButton->Render(renderer, false, m_playtestHovered);
        }

        // File-management toolbar and current browser selection.
        for (int i = 0; i < FileActionCount; ++i)
        {
            if (m_fileButtons[i])
            {
                m_fileButtons[i]->Render(renderer, false, m_fileHovered[i]);
            }
        }
        if (m_browseLabel)
        {
            m_browseLabel->RenderCentered(renderer, 1102.0f, 663.0f);
        }
        if (m_statusLabel)
        {
            m_statusLabel->RenderCentered(renderer, 640.0f, 704.0f);
        }
        if (m_managerOpen)
        {
            RenderMapManager(renderer);
        }
        if (m_objectPalette && m_objectPalette->IsOpen())
        {
            m_objectPalette->RenderBrowser(renderer,
                [this](SDL_Renderer* target, const EditorObjectPalette::Entry& entry,
                    const SDL_FRect& swatch)
                {
                    const char marker = entry.tileMarker;
                    if (WorldObjectLayer::Supports(entry.id))
                    {
                        Fill(target, swatch, 35, 49, 59);
                        WorldObjectLayer::DrawIcon(target, entry.id, swatch);
                    }
                    else if (marker == 'X')
                    {
                        Fill(target, swatch, 113, 125, 142);
                        Outline(target, swatch, 35, 43, 55);
                    }
                    else
                    {
                        RenderTerrain(target, swatch, marker, 0, 0);
                        RenderMarker(target, marker, swatch);
                    }
                });
        }
    }

    void EditorScene::OpenMapManager()
    {
        CancelMoveSelection();
        EndPaintStroke();
        m_leftPainting = false;
        m_rightErasing = false;
        m_managerOpen = true;
        m_managerConfirm = ManagerConfirm::None;
        m_managerSearch.clear();
        m_managerView = ManagerView::All;
        if (!m_editingPath.empty())
            m_managerSelectedPath = m_editingPath;
        else if (!m_availableMaps.empty())
            m_managerSelectedPath = m_availableMaps[m_browseIndex].path;
        RefreshFiles();
        SetStatus("Map Manager: select a map and press OPEN (double-click also works).");
    }

    void EditorScene::CloseMapManager()
    {
        m_managerOpen = false;
        m_managerConfirm = ManagerConfirm::None;
        m_managerLastClickedPath.clear();
    }

    std::optional<EditorMapIO::FileEntry> EditorScene::ManagerSelectedEntry() const
    {
        for (const auto& entry : m_managerEntries)
        {
            if (entry.path == m_managerSelectedPath) return entry;
        }
        return std::nullopt;
    }

    void EditorScene::ManagerSyncBrowseSelection()
    {
        const auto entry = ManagerSelectedEntry();
        if (!entry || m_managerView == ManagerView::Trash) return;
        for (std::size_t i = 0; i < m_availableMaps.size(); ++i)
        {
            if (m_availableMaps[i].path == entry->path)
            {
                m_browseIndex = i;
                UpdateFileLabels();
                break;
            }
        }
    }

    void EditorScene::RefreshManagerList()
    {
        m_trashedMaps = EditorMapIO::ListTrashed(m_userDir);
        m_managerEntries.clear();
        const std::string needle = Lowercase(m_managerSearch);
        const auto addMatching = [&](const EditorMapIO::FileEntry& entry)
        {
            if (Lowercase(entry.name).find(needle) != std::string::npos)
                m_managerEntries.push_back(entry);
        };
        if (m_managerView == ManagerView::Trash)
        {
            for (const auto& entry : m_trashedMaps) addMatching(entry);
        }
        else
        {
            for (const auto& entry : m_availableMaps)
            {
                if (m_managerView == ManagerView::Bundled && !entry.bundled) continue;
                if (m_managerView == ManagerView::User && entry.bundled) continue;
                addMatching(entry);
            }
        }
        const auto selected = ManagerSelectedEntry();
        if (!selected && !m_managerEntries.empty())
            m_managerSelectedPath = m_managerEntries.front().path;
        if (m_managerEntries.empty()) m_managerSelectedPath.clear();
        // Keep the chosen file visible when filtering, sorting or refreshing.
        if (const auto chosen = ManagerSelectedEntry())
        {
            const auto iter = std::find_if(m_managerEntries.begin(),
                m_managerEntries.end(), [&](const auto& item)
                { return item.path == chosen->path; });
            const auto index = static_cast<std::size_t>(
                std::distance(m_managerEntries.begin(), iter));
            if (index / ManagerPageSize != m_managerPage)
                m_managerPage = index / ManagerPageSize;
        }
        if (m_managerEntries.empty()) m_managerPage = 0;
        else m_managerPage = std::min(m_managerPage,
            (m_managerEntries.size() - 1) / ManagerPageSize);
        UpdateManagerRows();
        ManagerSyncBrowseSelection();
    }

    void EditorScene::UpdateManagerRows()
    {
        if (!m_renderer || m_regularFontPath.empty()) return;
        const std::size_t start = m_managerPage * ManagerPageSize;
        for (std::size_t i = 0; i < ManagerPageSize; ++i)
        {
            m_managerRowLabels[i].reset();
            m_managerRowTypeLabels[i].reset();
            if (start + i >= m_managerEntries.size()) continue;
            const auto& entry = m_managerEntries[start + i];
            const char* group = m_managerView == ManagerView::Trash
                ? "IN TRASH" : (entry.bundled ? "BUILT-IN / READ ONLY" : "MY MAP");
            m_managerRowLabels[i] = std::make_unique<Text>(
                m_renderer, m_regularFontPath, 15.0f,
                ShortName(entry.name, 35));
            m_managerRowTypeLabels[i] = std::make_unique<Text>(
                m_renderer, m_regularFontPath, 13.0f, group);
        }
        const std::string filter = m_managerSearch.empty()
            ? "SEARCH MAPS  (TYPE TO FILTER; BACKSPACE TO EDIT)"
            : "SEARCH: " + ShortName(m_managerSearch, 55);
        m_managerSearchLabel = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 15.0f, filter);
        const std::size_t pages = m_managerEntries.empty()
            ? 1 : (m_managerEntries.size() + ManagerPageSize - 1) / ManagerPageSize;
        m_managerCountLabel = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 13.0f,
            std::to_string(m_managerEntries.size()) + " MAPS   PAGE " +
            std::to_string(m_managerPage + 1) + "/" + std::to_string(pages));
    }

    void EditorScene::ManagerChangeView(ManagerView view)
    {
        m_managerView = view;
        m_managerPage = 0;
        m_managerSelectedPath.clear();
        m_managerConfirm = ManagerConfirm::None;
        RefreshManagerList();
    }

    void EditorScene::ManagerChoose(const std::filesystem::path& path)
    {
        m_managerSelectedPath = path;
        ManagerSyncBrowseSelection();
    }

    void EditorScene::ManagerMoveSelection(int delta)
    {
        if (m_managerEntries.empty()) return;
        std::size_t index = 0;
        for (std::size_t i = 0; i < m_managerEntries.size(); ++i)
            if (m_managerEntries[i].path == m_managerSelectedPath) { index = i; break; }
        const auto next = std::clamp<int>(
            static_cast<int>(index) + delta, 0,
            static_cast<int>(m_managerEntries.size()) - 1);
        ManagerChoose(m_managerEntries[static_cast<std::size_t>(next)].path);
        if (static_cast<std::size_t>(next) / ManagerPageSize != m_managerPage)
        {
            m_managerPage = static_cast<std::size_t>(next) / ManagerPageSize;
            UpdateManagerRows();
        }
    }

    void EditorScene::ManagerPage(int delta)
    {
        if (m_managerEntries.empty()) return;
        const auto maxPage = static_cast<int>(
            (m_managerEntries.size() - 1) / ManagerPageSize);
        const int nextPage = std::clamp(
            static_cast<int>(m_managerPage) + delta, 0, maxPage);
        m_managerPage = static_cast<std::size_t>(nextPage);
        ManagerChoose(m_managerEntries[m_managerPage * ManagerPageSize].path);
        UpdateManagerRows();
    }

    void EditorScene::ManagerOpenSelected()
    {
        const auto selected = ManagerSelectedEntry();
        if (!selected)
        {
            SetStatus("MAPS: select a map first.");
            return;
        }
        if (m_managerView == ManagerView::Trash)
        {
            SetStatus("That map is in Trash. Choose RESTORE first.");
            return;
        }
        ManagerSyncBrowseSelection();
        if (m_dirty)
        {
            m_managerConfirm = ManagerConfirm::DiscardLoad;
            m_managerConfirmPath = selected->path;
            UpdateManagerConfirmation();
            SetStatus("Confirm discard: opening a new map will lose unsaved changes.");
            return;
        }
        if (LoadSelectedMap()) CloseMapManager();
    }

    void EditorScene::ManagerNewMap()
    {
        if (m_dirty)
        {
            m_managerConfirm = ManagerConfirm::DiscardNew;
            UpdateManagerConfirmation();
            SetStatus("Confirm discard: new map will replace your unsaved draft.");
        }
        else
        {
            ClearDraft();
            CloseMapManager();
        }
    }

    void EditorScene::ManagerDeleteSelected()
    {
        const auto selected = ManagerSelectedEntry();
        if (!selected) { SetStatus("DELETE: no map selected."); return; }
        if (m_managerView == ManagerView::Trash)
        {
            SetStatus("Trash entries can be restored, not permanently deleted here.");
            return;
        }
        if (selected->bundled)
        {
            SetStatus("DELETE: built-in maps are read-only.");
            return;
        }
        m_managerConfirm = ManagerConfirm::Delete;
        m_managerConfirmPath = selected->path;
        UpdateManagerConfirmation();
    }

    void EditorScene::ManagerRestoreSelected()
    {
        const auto selected = ManagerSelectedEntry();
        if (!selected || m_managerView != ManagerView::Trash)
        {
            SetStatus("RESTORE: open the TRASH tab and select a map.");
            return;
        }
        std::filesystem::path restored;
        std::string error;
        if (!EditorMapIO::RestoreUserMap(
            selected->path, m_bundledDir, m_userDir, restored, error))
        {
            SetStatus("RESTORE FAILED: " + error);
            return;
        }
        std::string objectError;
        const bool objectMoved = WorldObjectLayer::MoveSidecar(
            selected->path, restored, objectError);
        std::string terrainError;
        const bool terrainMoved = TerrainMap::MoveSidecar(
            selected->path, restored, terrainError);
        RefreshFiles(restored);
        m_managerSearch.clear();
        ManagerChangeView(ManagerView::User);
        ManagerChoose(restored);
        RefreshManagerList();
        SetStatus(!objectMoved ? "Map restored; object metadata move failed: " + objectError
            : !terrainMoved ? "Map restored; terrain move failed: " + terrainError
            : "Restored " + restored.filename().string() + " into user_maps.");
    }

    void EditorScene::ManagerConfirmAction()
    {
        const auto pending = m_managerConfirm;
        const auto target = m_managerConfirmPath;
        m_managerConfirm = ManagerConfirm::None;
        m_managerConfirmPath.clear();
        if (pending == ManagerConfirm::DiscardNew)
        {
            ClearDraft();
            CloseMapManager();
        }
        else if (pending == ManagerConfirm::DiscardLoad)
        {
            ManagerChoose(target);
            ManagerSyncBrowseSelection();
            if (LoadSelectedMap()) CloseMapManager();
        }
        else if (pending == ManagerConfirm::Delete)
        {
            ManagerChoose(target);
            ManagerSyncBrowseSelection();
            m_deleteConfirmation = target; // Skip former two-click confirmation.
            DeleteSelected();
            RefreshManagerList();
        }
    }

    void EditorScene::ManagerHandleSearch(const Input& input)
    {
        if ((SDL_GetModState() & SDL_KMOD_CTRL) != 0) return;
        bool changed = false;
        if (input.IsKeyPressed(SDL_SCANCODE_BACKSPACE) && !m_managerSearch.empty())
        {
            m_managerSearch.pop_back();
            changed = true;
        }
        if (input.IsKeyPressed(SDL_SCANCODE_DELETE) && !m_managerSearch.empty())
        {
            m_managerSearch.clear();
            changed = true;
        }
        const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
        constexpr std::array<SDL_Scancode, 26> letters{{
            SDL_SCANCODE_A, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D,
            SDL_SCANCODE_E, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H,
            SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L,
            SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P,
            SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T,
            SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X,
            SDL_SCANCODE_Y, SDL_SCANCODE_Z
        }};
        if (m_managerSearch.size() < 48)
        {
            for (std::size_t i = 0; i < letters.size(); ++i)
            {
                if (input.IsKeyPressed(letters[i]))
                {
                    m_managerSearch.push_back(static_cast<char>('a' + i));
                    changed = true;
                }
            }
            constexpr std::array<SDL_Scancode, 10> digits{{
                SDL_SCANCODE_0, SDL_SCANCODE_1, SDL_SCANCODE_2,
                SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
                SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9
            }};
            for (std::size_t i = 0; i < digits.size(); ++i)
            {
                if (input.IsKeyPressed(digits[i]))
                {
                    m_managerSearch.push_back(static_cast<char>('0' + i));
                    changed = true;
                }
            }
            if (input.IsKeyPressed(SDL_SCANCODE_MINUS))
            {
                m_managerSearch.push_back(shift ? '_' : '-');
                changed = true;
            }
        }
        if (changed)
        {
            m_managerPage = 0;
            m_managerSelectedPath.clear();
            RefreshManagerList();
        }
    }

    bool EditorScene::ManagerControlEnabled(ManagerControl control) const
    {
        const auto selected = ManagerSelectedEntry();
        const bool inTrash = m_managerView == ManagerView::Trash;
        switch (control)
        {
        case ManagerControl::PageUp:
            return m_managerPage > 0;
        case ManagerControl::PageDown:
            return (m_managerPage + 1) * ManagerPageSize < m_managerEntries.size();
        case ManagerControl::Open:
            return selected.has_value() && !inTrash;
        case ManagerControl::Rename:
        case ManagerControl::Delete:
            return selected.has_value() && !inTrash && !selected->bundled;
        case ManagerControl::Restore:
            return selected.has_value() && inTrash;
        case ManagerControl::All:
        case ManagerControl::Bundled:
        case ManagerControl::User:
        case ManagerControl::Trash:
        case ManagerControl::Refresh:
        case ManagerControl::New:
        case ManagerControl::Import:
        case ManagerControl::Close:
            return true;
        case ManagerControl::Count:
            return false;
        }
        return false;
    }

    void EditorScene::ManagerHandleClick(float x, float y)
    {
        if (m_managerConfirm != ManagerConfirm::None)
        {
            if (InRect(x, y, ConfirmAccept))
                ManagerConfirmAction();
            else if (InRect(x, y, ConfirmCancel))
                m_managerConfirm = ManagerConfirm::None;
            return;
        }
        for (int i = 0; i < ManagerControlCount; ++i)
        {
            if (!m_managerButtons[i] ||
                !m_managerButtons[i]->Contains(x, y)) continue;
            // Disabled actions remain visible but cannot be triggered.
            if (!ManagerControlEnabled(static_cast<ManagerControl>(i))) return;
            switch (static_cast<ManagerControl>(i))
            {
            case ManagerControl::All: ManagerChangeView(ManagerView::All); break;
            case ManagerControl::Bundled: ManagerChangeView(ManagerView::Bundled); break;
            case ManagerControl::User: ManagerChangeView(ManagerView::User); break;
            case ManagerControl::Trash: ManagerChangeView(ManagerView::Trash); break;
            case ManagerControl::Refresh:
                RefreshFiles(); SetStatus("Map Manager refreshed."); break;
            case ManagerControl::PageUp: ManagerPage(-1); break;
            case ManagerControl::PageDown: ManagerPage(1); break;
            case ManagerControl::New: ManagerNewMap(); break;
            case ManagerControl::Import: OpenImportDialog(); break;
            case ManagerControl::Open: ManagerOpenSelected(); break;
            case ManagerControl::Rename:
                if (m_managerView == ManagerView::Trash)
                    SetStatus("Restore the map before renaming it.");
                else { ManagerSyncBrowseSelection(); OpenRenameDialog(); }
                break;
            case ManagerControl::Delete: ManagerDeleteSelected(); break;
            case ManagerControl::Restore: ManagerRestoreSelected(); break;
            case ManagerControl::Close: CloseMapManager(); break;
            case ManagerControl::Count: break;
            }
            return;
        }
        for (std::size_t i = 0; i < ManagerPageSize; ++i)
        {
            const auto index = m_managerPage * ManagerPageSize + i;
            if (index >= m_managerEntries.size()) break;
            const SDL_FRect row{ManagerRowX,
                ManagerRowY + static_cast<float>(i) * ManagerRowStep,
                ManagerRowW, ManagerRowH};
            if (!InRect(x, y, row)) continue;
            const auto path = m_managerEntries[index].path;
            const Uint64 now = SDL_GetTicks();
            const bool doubleClick = path == m_managerLastClickedPath &&
                now >= m_managerLastClickMs && now - m_managerLastClickMs < 425;
            ManagerChoose(path);
            m_managerLastClickedPath = path;
            m_managerLastClickMs = now;
            if (doubleClick) ManagerOpenSelected();
            return;
        }
    }

    void EditorScene::RenderMapManager(SDL_Renderer* renderer) const
    {
        // Dim the editor behind the modal. The manager owns input while open.
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 5, 10, 17, 215);
        const SDL_FRect backdrop{0.0f, 0.0f, 1280.0f, 720.0f};
        SDL_RenderFillRect(renderer, &backdrop);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

        Fill(renderer, ManagerWindow, 34, 44, 58);
        Outline(renderer, ManagerWindow, 121, 142, 163);
        if (m_managerTitle)
            m_managerTitle->RenderCentered(renderer, 640.0f, 103.0f);

        // Search bar: keep the instructions short enough to be legible.
        const SDL_FRect searchBox{245.0f, 139.0f, 790.0f, 39.0f};
        Fill(renderer, searchBox, 25, 35, 46);
        Outline(renderer, searchBox, 77, 98, 120);
        if (m_managerSearchLabel)
            m_managerSearchLabel->RenderCentered(renderer, 640.0f, 158.5f);

        // Consistent text columns make filenames easier to scan.
        if (m_managerNameHeading)
            m_managerNameHeading->RenderCentered(renderer, 470.0f, 242.0f);
        if (m_managerTypeHeading)
            m_managerTypeHeading->RenderCentered(renderer, 905.0f, 242.0f);

        // Manager controls and tab selection.
        for (int i = 0; i < ManagerControlCount; ++i)
        {
            if (!m_managerButtons[i]) continue;
            const auto control = static_cast<ManagerControl>(i);
            const bool active =
                (control == ManagerControl::All && m_managerView == ManagerView::All) ||
                (control == ManagerControl::Bundled && m_managerView == ManagerView::Bundled) ||
                (control == ManagerControl::User && m_managerView == ManagerView::User) ||
                (control == ManagerControl::Trash && m_managerView == ManagerView::Trash);
            m_managerButtons[i]->Render(renderer, active, false);
            if (!ManagerControlEnabled(control))
            {
                // Darken unavailable actions without changing Button's API.
                SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(renderer, 18, 26, 36, 165);
                SDL_RenderFillRect(renderer, &m_managerButtonBounds[i]);
                SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
            }
        }

        for (std::size_t i = 0; i < ManagerPageSize; ++i)
        {
            const auto index = m_managerPage * ManagerPageSize + i;
            if (index >= m_managerEntries.size()) break;
            const auto& entry = m_managerEntries[index];
            const SDL_FRect row{
                ManagerRowX,
                ManagerRowY + static_cast<float>(i) * ManagerRowStep,
                ManagerRowW, ManagerRowH};
            const bool selected = entry.path == m_managerSelectedPath;
            Fill(renderer, row, selected ? 54 : 43,
                selected ? 76 : 56, selected ? 100 : 72);
            Outline(renderer, row, selected ? 242 : 73,
                selected ? 197 : 94, selected ? 105 : 113);
            if (m_managerRowLabels[i])
                m_managerRowLabels[i]->RenderCentered(renderer,
                    470.0f, row.y + row.h / 2.0f);
            if (m_managerRowTypeLabels[i])
                m_managerRowTypeLabels[i]->RenderCentered(renderer,
                    905.0f, row.y + row.h / 2.0f);
        }
        if (m_managerCountLabel)
            m_managerCountLabel->RenderCentered(renderer, 866.0f, 551.0f);
        if (m_managerEntries.empty() && m_managerEmptyLabel)
            m_managerEmptyLabel->RenderCentered(renderer, 640.0f, 382.0f);
        if (m_statusLabel)
            m_statusLabel->RenderCentered(renderer, 640.0f, 643.0f);

        if (m_managerConfirm == ManagerConfirm::None) return;

        // A dedicated dialog overlay prevents background controls from
        // competing visually with the decision the user must make.
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 6, 10, 17, 175);
        SDL_RenderFillRect(renderer, &ManagerWindow);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

        Fill(renderer, ConfirmWindow, 48, 57, 72);
        Outline(renderer, ConfirmWindow, 255, 202, 96);
        if (m_managerConfirmTitle)
            m_managerConfirmTitle->RenderCentered(renderer, 640.0f, 291.0f);
        if (m_managerConfirmLabel)
            m_managerConfirmLabel->RenderCentered(renderer, 640.0f, 333.0f);
        if (m_managerConfirmDetail)
            m_managerConfirmDetail->RenderCentered(renderer, 640.0f, 369.0f);
        Fill(renderer, ConfirmAccept, 122, 67, 54);
        Outline(renderer, ConfirmAccept, 210, 137, 112);
        Fill(renderer, ConfirmCancel, 60, 78, 98);
        Outline(renderer, ConfirmCancel, 93, 114, 139);
        // RenderCentered() centers the text texture, but Montserrat's
        // visible glyphs sit slightly low within those bounds. Apply the
        // same small optical adjustment to both modal action labels.
        constexpr float ModalButtonTextYOffset = -8.0f;
        if (m_managerYesText)
            m_managerYesText->RenderCentered(renderer,
                ConfirmAccept.x + ConfirmAccept.w / 2.0f,
                ConfirmAccept.y + ConfirmAccept.h / 2.0f + ModalButtonTextYOffset);
        if (m_managerNoText)
            m_managerNoText->RenderCentered(renderer,
                ConfirmCancel.x + ConfirmCancel.w / 2.0f,
                ConfirmCancel.y + ConfirmCancel.h / 2.0f + ModalButtonTextYOffset);
    }

    void EditorScene::UpdateManagerConfirmation()
    {
        if (!m_renderer || m_regularFontPath.empty()) return;
        std::string title;
        std::string subject;
        std::string detail;
        if (m_managerConfirm == ManagerConfirm::Delete)
        {
            title = "MOVE MAP TO TRASH?";
            subject = ShortName(m_managerConfirmPath.filename().string(), 45);
            detail = (m_managerConfirmPath == m_editingPath && m_dirty)
                ? "The unsaved draft will also be discarded."
                : "You can restore this file from Trash later.";
        }
        else if (m_managerConfirm == ManagerConfirm::DiscardNew)
        {
            title = "DISCARD UNSAVED CHANGES?";
            subject = "Create a new blank map";
            detail = "Changes to the current draft will be lost.";
        }
        else if (m_managerConfirm == ManagerConfirm::DiscardLoad)
        {
            title = "DISCARD UNSAVED CHANGES?";
            subject = ShortName(m_managerConfirmPath.filename().string(), 45);
            detail = "Open this map and replace the current draft.";
        }
        m_managerConfirmTitle = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 20.0f, title);
        m_managerConfirmLabel = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 17.0f, subject);
        m_managerConfirmDetail = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 14.0f, detail);
        m_managerYesText = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 14.0f,
            m_managerConfirm == ManagerConfirm::Delete ? "MOVE TO TRASH" : "DISCARD");
        m_managerNoText = std::make_unique<Text>(
            m_renderer, m_regularFontPath, 14.0f, "CANCEL");
    }

}
