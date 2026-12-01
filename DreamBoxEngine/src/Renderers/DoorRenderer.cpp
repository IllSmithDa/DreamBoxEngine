#include "DreamBox/Renderers/DoorRenderer.h"

#include <SDL3/SDL_log.h>
#include <utility>

namespace DreamBox
{
    DoorRenderer::DoorRenderer(
        SDL_Renderer* renderer,
        const std::string& texturePath
    )
    {
        if (!renderer)
        {
            SDL_Log("DoorRenderer: renderer unavailable");
            return;
        }

        auto texture = std::make_unique<Texture>(
            renderer,
            texturePath
        );

        if (!texture->IsLoaded())
        {
            SDL_Log("DoorRenderer: failed to load %s", texturePath.c_str());
            return;
        }

        // Exactly two 32x32 frames, closed first and open second.
        if (texture->GetWidth() != 64.0f ||
            texture->GetHeight() != 32.0f)
        {
            SDL_Log(
                "DoorRenderer: invalid sprite dimensions. Expected 64x32; got %.0fx%.0f",
                static_cast<double>(texture->GetWidth()),
                static_cast<double>(texture->GetHeight())
            );
            return;
        }

        m_texture = std::move(texture);
        SDL_Log("DoorRenderer: sprite sheet loaded: %s (64x32)", texturePath.c_str());
    }

    void DoorRenderer::Render(
        SDL_Renderer* renderer,
        const SDL_FRect& bounds,
        bool open
    ) const
    {
        if (!renderer)
        {
            return;
        }

        if (m_texture && m_texture->IsLoaded())
        {
            const SDL_FRect source{
                open ? FrameSize : 0.0f,
                0.0f,
                FrameSize,
                FrameSize
            };

            m_texture->Render(renderer, source, bounds);
            return;
        }

        // Safe fallback: keep the original simple door silhouette.
        SDL_FRect visual = bounds;
        visual.x += 6.0f;
        visual.y += 2.0f;
        visual.w -= 12.0f;
        visual.h -= 4.0f;

        if (open)
        {
            visual.x += 12.0f;
            visual.w -= 12.0f;
            SDL_SetRenderDrawColor(renderer, 90, 60, 35, 255);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer, 145, 90, 45, 255);
        }

        SDL_RenderFillRect(renderer, &visual);
        SDL_SetRenderDrawColor(renderer, 40, 25, 15, 255);
        SDL_RenderRect(renderer, &visual);
    }
}
