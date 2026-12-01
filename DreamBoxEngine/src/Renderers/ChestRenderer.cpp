
#include "DreamBox/Renderers/ChestRenderer.h"

#include <SDL3/SDL_log.h>

namespace DreamBox
{
    ChestRenderer::ChestRenderer(
        SDL_Renderer* renderer,
        const std::string& texturePath
    )
    {
        if (!renderer)
        {
            SDL_Log(
                "ChestRenderer: renderer unavailable"
            );
            return;
        }

        auto texture = std::make_unique<Texture>(
            renderer,
            texturePath
        );

        if (!texture->IsLoaded())
        {
            SDL_Log(
                "ChestRenderer: failed to load texture"
            );
            return;
        }

        // The chest sprite sheet contains two
        // 32x32 frames arranged horizontally.
        if (texture->GetWidth() != 64.0f ||
            texture->GetHeight() != 32.0f)
        {
            SDL_Log(
                "ChestRenderer: unexpected sprite dimensions. "
                "Expected 64x32, got %.0fx%.0f",
                texture->GetWidth(),
                texture->GetHeight()
            );

            return;
        }

        m_texture = std::move(texture);

        SDL_Log(
            "ChestRenderer: texture loaded successfully"
        );
    }

    void ChestRenderer::Render(
        SDL_Renderer* renderer,
        const SDL_FRect& bounds,
        bool opened
    ) const
    {
        if (!renderer)
        {
            return;
        }

        // Use the PNG when successfully loaded.
        if (m_texture && m_texture->IsLoaded())
        {
            const SDL_FRect source{
                opened ? FrameSize : 0.0f,
                0.0f,
                FrameSize,
                FrameSize
            };

            m_texture->Render(
                renderer,
                source,
                bounds
            );

            return;
        }

        // ----------------------------------
        // Fallback: original chest rectangle
        // ----------------------------------

        SDL_FRect visual = bounds;

        visual.x += 5.0f;
        visual.y += 8.0f;
        visual.w -= 10.0f;
        visual.h -= 12.0f;

        if (opened)
        {
            SDL_SetRenderDrawColor(
                renderer,
                95, 65, 40, 255
            );
        }
        else
        {
            SDL_SetRenderDrawColor(
                renderer,
                165, 100, 45, 255
            );
        }

        SDL_RenderFillRect(
            renderer,
            &visual
        );

        SDL_SetRenderDrawColor(
            renderer,
            40, 25, 15, 255
        );

        SDL_RenderRect(
            renderer,
            &visual
        );
    }
}
