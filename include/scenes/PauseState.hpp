#pragma once

#include "core/Types.hpp"
#include "scenes/GameState.hpp"
#include "scenes/SettingsMenu.hpp"
#include <vector>
#include <string>

struct SDL_Texture;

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
    bool inArmory() const { return screen_ == SubScreen::Armory; }
    bool inOptions() const { return screen_ == SubScreen::Options; }
    bool inDifficulty() const { return screen_ == SubScreen::Difficulty; }
    bool inControls() const { return screen_ == SubScreen::Controls; }
    const SettingsMenu& settingsMenu() const { return settingsMenu_; }

private:
    enum class SubScreen {
        Main,
        Armory,
        Options,
        Difficulty,
        Controls
    };

    void ensureArmoryScrollVisible();

    int selected_ = 0;
    int difficultyIndex_ = 1;
    int armorySelected_ = 0;
    int armoryScrollTop_ = 0;
    float armoryFeedbackTimer_ = 0.0f;
    std::string armoryFeedbackMsg_;
    Color armoryFeedbackCol_{255, 215, 115, 255};
    SDL_Texture* swordsTex_ = nullptr;
    SubScreen screen_ = SubScreen::Main;
    SettingsMenu settingsMenu_;
    std::vector<std::string> items_ = {
        "RESUME",
        "ARMORY",
        "AUDIO & VIDEO",
        "RETRY CHECKPOINT",
        "RESTART CHAPTER",
        "CONTROLS GUIDE",
        "DIFFICULTY",
        "RETURN TO TITLE"
    };
};

} // namespace kurokiri
