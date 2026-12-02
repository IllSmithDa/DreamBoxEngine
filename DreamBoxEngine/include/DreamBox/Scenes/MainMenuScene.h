#pragma once

#include "DreamBox/Scene.h"
#include "DreamBox/Button.h"
#include "DreamBox/Text.h"

#include <memory>
#include <optional>

namespace DreamBox
{
    class MainMenuScene : public Scene
    {
    public:
        explicit MainMenuScene(SDL_Renderer* renderer);
        ~MainMenuScene() override = default;

        SceneRequest Update(
            const Input& input,
            float deltaTime
        ) override;

        void Render(SDL_Renderer* renderer) const override;

    private:
        enum class MenuOption
        {
            Play,
            Editor,
            Settings,
            Quit,
            Count
        };

        MenuOption m_selectedOption = MenuOption::Play;
        std::optional<MenuOption> m_hoveredOption;
        bool m_keyboardSelectionActive = false;

        std::unique_ptr<Text> m_titleText;
        std::unique_ptr<Text> m_footerText;

        std::unique_ptr<Button> m_playButton;
        std::unique_ptr<Button> m_editorButton;
        std::unique_ptr<Button> m_settingsButton;
        std::unique_ptr<Button> m_quitButton;
    };
}
