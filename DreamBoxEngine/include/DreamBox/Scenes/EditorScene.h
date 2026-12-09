#pragma once

#include "DreamBox/Scene.h"
#include "DreamBox/Button.h"
#include "DreamBox/Text.h"
#include "DreamBox/EditorMapIO.h"
#include "DreamBox/EditorCombinedHistory.h"
#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/EditorSelection.h"
#include "DreamBox/Texture.h"
#include "DreamBox/EditorObjectPalette.h"
#include "DreamBox/TerrainMap.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_dialog.h>

#include <array>
#include <memory>
#include <mutex>
#include <optional>
#include <filesystem>
#include <string>
#include <vector>

namespace DreamBox
{
    // Phase 11F: editor sprite previews, persistence, play-testing, undo/redo.
    class EditorScene final : public Scene
    {
    public:
        explicit EditorScene(SDL_Renderer* renderer);
        ~EditorScene() override;

        SceneRequest Update(
            const Input& input,
            float deltaTime
        ) override;

        void Render(SDL_Renderer* renderer) const override;

        // A snapshot: GameScene receives its own copy of the edited map.
        EditorMapIO::Grid GetMapSnapshot() const { return m_map; }

    private:
        static constexpr int Columns = 32;
        static constexpr int Rows = 18;
        static constexpr float CellSize = 28.0f;
        static constexpr float OriginX = 60.0f;
        static constexpr float OriginY = 132.0f;

        using Map = EditorMapIO::Grid;
        using MapRow = EditorMapIO::Row;

        enum class FileAction : int
        {
            Maps, Save, SaveAs, Count
        };
        static constexpr int FileActionCount =
            static_cast<int>(FileAction::Count);
        enum class ManagerView { All, Bundled, User, Trash };
        enum class ManagerConfirm { None, Delete, DiscardNew, DiscardLoad };
        enum class ManagerControl : int
        {
            All, Bundled, User, Trash, Refresh, PageUp, PageDown,
            New, Import, Open, Rename, Delete, Restore, Close, Count
        };
        static constexpr int ManagerControlCount =
            static_cast<int>(ManagerControl::Count);
        static constexpr std::size_t ManagerPageSize = 7;

        enum class DiscardAction
        {
            None, New, Load, Back
        };

        bool CellAt(float x, float y, SDL_Point& outCell) const;
        char ActiveToolMarker() const;
        std::string ActiveToolName() const;

        void PaintCell(const SDL_Point& cell, char marker);
        void EndPaintStroke();
        void UndoEdit();
        void RedoEdit();
        void BeginSelection(const SDL_Point& cell);
        bool CellInSelection(const SDL_Point& cell) const;
        void BeginMoveSelection(const SDL_Point& cell);
        void UpdateMoveSelection(const SDL_Point& cell);
        void CommitMoveSelection();
        void CancelMoveSelection();
        void RenderMovePreview(SDL_Renderer* renderer) const;
        void CopySelection(bool cut = false);
        void EraseSelection();
        void RotateSelection(bool clockwise);
        void ActivatePaste();
        void OpenObjectBrowser();
        void EnterPaintMode();
        void EnterSelectMode();
        void RefreshModeHint();
        void RenderPastePreview(SDL_Renderer* renderer) const;
        void PasteAt(const SDL_Point& cell);
        void CancelCanvasMode();
        void UpdateDirtyState();
        void DoFileAction(FileAction action);
        void RefreshFiles(const std::filesystem::path& preferred = {});
        void UpdateFileLabels();
        void SetStatus(const std::string& message);
        bool AllowDiscard(DiscardAction action);
        bool SaveMap(bool saveAs);
        bool SaveMapAt(const std::filesystem::path& destination, bool createNew);
        void OpenSaveAsDialog();
        void SaveAsChosen(const std::filesystem::path& chosen);
        bool CanLaunchPlaytest();
        void ClearDraft();
        void Browse(int direction);
        void OpenImportDialog();
        void OpenRenameDialog();
        void CheckDialogResult();
        void RenameSelected(const std::filesystem::path& chosen);
        void DeleteSelected();
        bool LoadSelectedMap();

        void OpenMapManager();
        void CloseMapManager();
        void RefreshManagerList();
        void UpdateManagerRows();
        void ManagerChangeView(ManagerView view);
        void ManagerChoose(const std::filesystem::path& path);
        void ManagerMoveSelection(int direction);
        void ManagerPage(int delta);
        void ManagerOpenSelected();
        void ManagerDeleteSelected();
        void ManagerRestoreSelected();
        void ManagerNewMap();
        void ManagerConfirmAction();
        void UpdateManagerConfirmation();
        bool ManagerControlEnabled(ManagerControl control) const;
        void ManagerHandleClick(float x, float y);
        void ManagerHandleSearch(const Input& input);
        void RenderMapManager(SDL_Renderer* renderer) const;
        std::optional<EditorMapIO::FileEntry> ManagerSelectedEntry() const;
        void ManagerSyncBrowseSelection();

        enum class FileDialogMode { None, Import, Rename, SaveAs };
        struct FileDialogState
        {
            std::mutex mutex;
            bool done = false;
            bool canceled = false;
            std::string pathUtf8;
            std::string error;
        };
        static void SDLCALL OnFileDialogResult(
            void* userdata, const char* const* filelist, int filter);
        std::string ShortName(const std::string& name, std::size_t max) const;
        void RenderTerrain(
            SDL_Renderer* renderer,
            const SDL_FRect& destination,
            char terrain,
            int row,
            int column
        ) const;
        void RenderMarker(
            SDL_Renderer* renderer,
            char marker,
            const SDL_FRect& cell
        ) const;

        // The legacy grid owns walls, spawn, chests, doors, gold and exits.
        // Floor texture is independent, allowing a sprite marker on grass.
        Map m_map{};
        TerrainMap::Grid m_ground = EditorMapIO::Blank();
        WorldObjectLayer m_worldObjects;
        EditorCombinedHistory m_history{m_worldObjects, &m_ground};

        enum class CanvasMode { Paint, Select, Paste };
        CanvasMode m_canvasMode = CanvasMode::Paint;
        std::optional<EditorSelection::Region> m_selectionRegion;
        std::optional<SDL_Point> m_selectionAnchor;
        bool m_selectDragging = false;

        // SELECT-mode drag-to-reposition. Original map contents remain
        // untouched during preview; mouse release commits one undo step.
        bool m_moveDragging = false;
        bool m_moveValid = false;
        SDL_Point m_moveStartCell{};
        std::optional<EditorSelection::Region> m_moveSourceRegion;
        std::optional<EditorSelection::Region> m_moveTargetRegion;
        EditorSelection::Clipboard m_moveClipboard;
        EditorSelection::Clipboard m_moveGroundClipboard;
        WorldObjectLayer::Clipboard m_moveObjectClipboard;

        EditorSelection::Clipboard m_clipboard;
        EditorSelection::Clipboard m_groundClipboard;
        WorldObjectLayer::Clipboard m_objectClipboard;
        std::unique_ptr<Button> m_paintButton;
        std::unique_ptr<Button> m_selectButton;
        std::unique_ptr<Button> m_pasteButton;
        bool m_paintHovered = false;
        bool m_selectHovered = false;
        bool m_pasteHovered = false;

        enum class SelectionAction : int { Copy, Cut, Clear, Count };
        static constexpr int SelectionActionCount =
            static_cast<int>(SelectionAction::Count);
        std::array<std::unique_ptr<Button>, SelectionActionCount> m_selectionButtons;
        std::array<bool, SelectionActionCount> m_selectionHovered{};

        // A reusable render-target texture for translucent clipboard previews.
        // The SDL renderer owns the underlying GPU resource until destroyed.
        SDL_Texture* m_pastePreviewTarget = nullptr;
        // Visual previews only; never creates/interacts with gameplay objects.
        std::unique_ptr<Texture> m_terrainTexture; // 32x16: floor, wall
        std::unique_ptr<Texture> m_chestTexture;   // 64x32: closed, open
        std::unique_ptr<Texture> m_doorTexture;    // 64x32: closed, open
        std::unique_ptr<Texture> m_goldTexture;    // 128x32: four frames
        SDL_Renderer* m_renderer = nullptr;
        std::string m_regularFontPath;
        std::filesystem::path m_bundledDir;
        std::filesystem::path m_userDir;
        std::filesystem::path m_editingPath;
        std::vector<EditorMapIO::FileEntry> m_availableMaps;
        std::size_t m_browseIndex = 0;
        bool m_editingBundled = false;
        FileDialogMode m_dialogMode = FileDialogMode::None;
        std::shared_ptr<FileDialogState> m_fileDialog;
        std::filesystem::path m_dialogTarget;
        std::filesystem::path m_deleteConfirmation;

        // Modal Map Manager: file operations remain in EditorMapIO, while
        // this scene owns the interface and confirmation state.
        bool m_managerOpen = false;
        ManagerView m_managerView = ManagerView::All;
        ManagerConfirm m_managerConfirm = ManagerConfirm::None;
        std::filesystem::path m_managerConfirmPath;
        std::vector<EditorMapIO::FileEntry> m_trashedMaps;
        std::vector<EditorMapIO::FileEntry> m_managerEntries;
        std::filesystem::path m_managerSelectedPath;
        std::size_t m_managerPage = 0;
        std::string m_managerSearch;
        Uint64 m_managerLastClickMs = 0;
        std::filesystem::path m_managerLastClickedPath;
        std::unique_ptr<Text> m_managerTitle;
        std::unique_ptr<Text> m_managerEmptyLabel;
        std::unique_ptr<Text> m_managerNameHeading;
        std::unique_ptr<Text> m_managerTypeHeading;
        std::unique_ptr<Text> m_managerSearchLabel;
        std::unique_ptr<Text> m_managerCountLabel;
        std::unique_ptr<Text> m_managerConfirmTitle;
        std::unique_ptr<Text> m_managerConfirmLabel;
        std::unique_ptr<Text> m_managerConfirmDetail;
        std::unique_ptr<Text> m_managerYesText;
        std::unique_ptr<Text> m_managerNoText;
        std::array<std::unique_ptr<Text>, ManagerPageSize> m_managerRowLabels;
        std::array<std::unique_ptr<Text>, ManagerPageSize> m_managerRowTypeLabels;
        std::array<std::unique_ptr<Button>, ManagerControlCount> m_managerButtons;
        std::array<SDL_FRect, ManagerControlCount> m_managerButtonBounds{};
        bool m_dirty = false;
        DiscardAction m_pendingDiscard = DiscardAction::None;
        int m_activeTool = 0;  // Floor by default.
        std::optional<SDL_Point> m_hoveredCell;
        std::optional<SDL_Point> m_selectedCell;
        bool m_backHovered = false;

        bool m_leftPainting = false;
        bool m_rightErasing = false;
        bool m_wasRightDown = false;

        std::unique_ptr<Text> m_titleText;
        std::unique_ptr<Text> m_helpText;
        std::unique_ptr<Text> m_sidebarTitle;
        std::unique_ptr<EditorObjectPalette> m_objectPalette;
        std::unique_ptr<Button> m_undoButton;
        std::unique_ptr<Button> m_redoButton;
        bool m_undoHovered = false;
        bool m_redoHovered = false;
        std::unique_ptr<Button> m_backButton;
        std::unique_ptr<Button> m_playtestButton;
        bool m_playtestHovered = false;
        std::array<std::unique_ptr<Button>, FileActionCount> m_fileButtons;
        std::array<bool, FileActionCount> m_fileHovered{};
        std::unique_ptr<Text> m_workingLabel;
        std::unique_ptr<Text> m_browseLabel;
        std::unique_ptr<Text> m_statusLabel;
    };
}
