#pragma once
#include <SDL3/SDL.h>
#include "DreamBox/Input.h"
#include "Player.h"
#include "DreamBox/Wall.h"
#include "DreamBox/Collision.h"
#include <vector>
#include <memory>
#include "DreamBox/Scene.h"
#include "DreamBox/Scenes/GameScene.h"
#include "DreamBox/EngineSettings.h"

namespace DreamBox
{
    class Engine
    {
    public:
        Engine() = default;
        ~Engine();

        // Prevent accidentally copying the engine.
        Engine(const Engine&) = delete;
        Engine& operator=(const Engine&) = delete;

        bool Initialize();
        bool HandleEvent(const SDL_Event& event);
        bool Update();
        void Render();
        void Shutdown();

        void ChangeScene(std::unique_ptr<Scene> scene);

    private:
        SDL_Window* m_window = nullptr;
        SDL_Renderer* m_renderer = nullptr;
        Input m_input;
        std::unique_ptr<Scene> m_currentScene;

        // Keep the exact editor instance alive while running a play test.
        std::unique_ptr<Scene> m_parkedEditorScene;

        Uint64 m_lastFrameTime = 0;
        float m_deltaTime = 0.0f;

        EngineSettings m_settings;

        void ToggleFullscreen();
        void ToggleVSync();
        void OpenSettings(int selectedIndex = 0);
    };
}
