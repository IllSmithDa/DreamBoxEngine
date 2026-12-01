#pragma once

#include "DreamBox/Texture.h"

#include <SDL3/SDL_render.h>
#include <memory>
#include <string>

namespace DreamBox
{
    // Visuals only: the Door gameplay object owns its open/closed state.
    class DoorRenderer
    {
    public:
        DoorRenderer(
            SDL_Renderer* renderer,
            const std::string& texturePath
        );

        void Render(
            SDL_Renderer* renderer,
            const SDL_FRect& bounds,
            bool open
        ) const;

    private:
        std::unique_ptr<Texture> m_texture;
        static constexpr float FrameSize = 32.0f;
    };
}
