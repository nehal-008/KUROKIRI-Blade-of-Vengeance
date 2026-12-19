#pragma once

#include "scenes/GameState.hpp"
#include "scenes/SettingsMenu.hpp"
#include <vector>
#include <string>

namespace kurokiri {

class PauseState : public GameState {
public:
    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

    bool isTransparent() const override { return true; }

    int selectedIndex() const { return selected_; }
    bool inOptions() const { return screen_ == SubScreen::Options; }
    bool inDifficulty() const { return screen_ == SubScreen::Difficulty; }
    bool inControls() const { return screen_ == SubScreen::Controls; }
    const SettingsMenu& settingsMenu() const { return settingsMenu_; }

private:
    enum class SubScreen {
        Main,
        Options,
        Difficulty,
        Controls
    };

    int selected_ = 0;
    int difficultyIndex_ = 1;
    SubScreen screen_ = SubScreen::Main;
    SettingsMenu settingsMenu_;
    std::vector<std::string> items_ = {
        "RESUME",
        "BLACKSMITH & ARMORY",
        "AUDIO & VIDEO",
        "RETRY CHECKPOINT",
        "RESTART CHAPTER",
        "CONTROLS GUIDE",
        "DIFFICULTY",
        "RETURN TO TITLE"
    };
};

} // namespace kurokiri
