
#pragma once
#include <cstddef>
#include <optional>
#include <memory>
#include <vector>
#include <string>
#include "DreamBox/Interactable.h"
#include "DreamBox/Texture.h"
#include "DreamBox/Renderers/ChestRenderer.h"
#include "DreamBox/Renderers/DoorRenderer.h"

namespace DreamBox
{
    class Inventory;
    class InteractionSystem
    {
    public:
        void Initialize(
            const std::vector<SDL_FRect>& chestBounds,
            const std::vector<SDL_FRect>& doorBounds
        );

        void Update(
            bool interactPressed,
            const SDL_FRect& playerHitbox
        );

        void Render(
            SDL_Renderer* renderer,
            const SDL_FRect& playerHitbox,
            const std::optional<SDL_FPoint>& mousePosition
        ) const;

        bool CollidesWithSolid(
            const SDL_FRect& playerHitbox
        ) const;

        bool HandlePointerPress(
            const SDL_FPoint& point,
            const SDL_FRect& playerHitbox
        );

        void ClearSelection()
        {
            m_selectedIndex.reset();
        }

        std::optional<SDL_FRect> GetSelectedBounds() const;

        bool TryInteractSelected(
            const SDL_FRect& playerHitbox
        );

        int CollectChestLoot(Inventory& inventory);

        void LoadChestRenderer(
            SDL_Renderer* renderer,
            const std::string& texturePath
        );

        void LoadDoorRenderer(
            SDL_Renderer* renderer,
            const std::string& texturePath
        );
        
    private:
        std::vector<std::unique_ptr<Interactable>>
            m_objects;

        bool m_wasInteractPressed = false;

        static float DistanceSquared(
            const SDL_FRect& first,
            const SDL_FRect& second
        );

        static bool IsNearby(
            const SDL_FRect& player,
            const SDL_FRect& object
        );

        std::optional<std::size_t> m_selectedIndex;

        std::unique_ptr<ChestRenderer> m_chestRenderer;
        std::unique_ptr<DoorRenderer> m_doorRenderer;
        
    };
}
