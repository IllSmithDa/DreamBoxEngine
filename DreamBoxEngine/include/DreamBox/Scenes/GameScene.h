#pragma once

#include <vector>
#include <memory>
#include <optional>
#include <cstddef>
#include "DreamBox/Scene.h"
#include "DreamBox/Player.h"
#include "DreamBox/Wall.h"
#include "DreamBox/Texture.h"
#include "DreamBox/SpriteAnimator.h"
#include "DreamBox/Tilemap.h"
#include "DreamBox/InteractionSystem.h"
#include "DreamBox/NavigationController.h"
#include "DreamBox/Inventory.h"
#include "DreamBox/InventoryPanel.h"
#include "DreamBox/PauseMenu.h"
#include "DreamBox/PickupSystem.h"
#include "DreamBox/Renderers/GoldCoinRenderer.h"

namespace DreamBox
{
    class GameScene : public Scene
    {
    public:
        explicit GameScene(
            SDL_Renderer* renderer,
            std::optional<Tilemap::Grid> playtestMap = std::nullopt
        );

        bool IsMapReady() const { return m_levelLoaded; }

        SceneRequest Update(
            const Input& input,
            float deltaTime
        ) override;

        void Render(
            SDL_Renderer* renderer
        ) const override;

    private:
        bool PlayerCollidesWithWall() const;
        SDL_Window* m_window = nullptr;
        SDL_Renderer* m_renderer = nullptr;
        Input m_input;
        std::unique_ptr<Scene> m_currentScene;
        Uint64 m_lastFrameTime = 0;
        float m_deltaTime = 0.0f;

        Player m_player;
        std::vector<Wall> m_walls;
        std::unique_ptr<Texture> m_playerTexture;

        SpriteAnimator m_playerAnimator{
            16.0f,
            16.0f,
            4,
            0.15f
        };

        bool m_showCollisionBounds = false;
        Tilemap m_tilemap;
        int m_currentLevel = 1;
        bool m_wasOnExit = false;

        bool LoadLevel(int level);
        bool ApplyLoadedMap(int level);
        bool m_isPlaytest = false;
        bool m_levelLoaded = false;

        InteractionSystem m_interactions;
        std::optional<SDL_FPoint> m_hoverPoint;
        bool TrySetMovePath(const SDL_FPoint& destination);
        void CancelMovePath();
        bool TryNavigateToSelectedObject();

        enum class PendingAction
        {
            None,
            ObjectInteraction,
            LevelExit
        };

        PendingAction m_pendingAction = PendingAction::None;
        void CancelAutomaticAction();
        void HandlePointerNavigation(const SDL_FPoint& point);
        NavigationController m_navigation;
        Inventory m_inventory;

        enum class OverlayMode
        {
            None,
            Pause,
            Inventory
        };

        OverlayMode m_overlayMode = OverlayMode::None;
        std::unique_ptr<InventoryPanel> m_inventoryPanel;
        std::unique_ptr<PauseMenu> m_pauseMenu;
        PickupSystem m_pickups;

        // Existing gold renderer remains unchanged.
        std::unique_ptr<Texture> m_goldTexture;
        float m_goldAnimationTime = 0.0f;
        std::unique_ptr<GoldCoinRenderer> m_goldRenderer;
    };
}
