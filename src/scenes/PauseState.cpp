#include "scenes/PauseState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/CombatGuide.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/ShopState.hpp"
#include "scenes/TitleState.hpp"

namespace kurokiri {

void PauseState::onEnter(Engine& engine) {
    selected_ = 0;
    screen_ = SubScreen::Main;
    settingsMenu_.reset();
    engine.audio().playSound("assets/audio/sfx_ui_confirm.wav", 0.6f);
}

void PauseState::onExit(Engine& /*engine*/) {}

void PauseState::handleInput(Engine& engine) {
    auto& in = engine.input();
    if (screen_ == SubScreen::Options) {
        if (settingsMenu_.handleInput(engine)) {
            screen_ = SubScreen::Main;
        }
        return;
    }

    if (screen_ == SubScreen::Controls) {
        if (in.justPressed(GameAction::Confirm) || in.justPressed(GameAction::Cancel) ||
            in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::Main;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        return;
    }

    if (in.justPressed(GameAction::Pause) || in.justPressed(GameAction::Cancel)) {
        engine.scenes().popState();
        return;
    }
    if (in.justPressed(GameAction::MenuUp)) {
        selected_ = (selected_ - 1 + static_cast<int>(items_.size())) % static_cast<int>(items_.size());
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::MenuDown)) {
        selected_ = (selected_ + 1) % static_cast<int>(items_.size());
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::Confirm)) {
        engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
        if (selected_ == 0) {
            engine.scenes().popState();
        } else if (selected_ == 1) {
            engine.scenes().pushState(std::make_unique<ShopState>());
        } else if (selected_ == 2) {
            settingsMenu_.reset();
            screen_ = SubScreen::Options;
        } else if (selected_ == 3) {
            engine.scenes().setPendingRestartMode(1);
            engine.scenes().popState();
        } else if (selected_ == 4) {
            engine.scenes().setPendingRestartMode(2);
            engine.scenes().popState();
        } else if (selected_ == 5) {
            screen_ = SubScreen::Controls;
        } else if (selected_ == 6) {
            engine.scenes().clearAndSet(std::make_unique<TitleState>());
        }
    }
}

void PauseState::update(Engine& /*engine*/, float /*dt*/) {}

void PauseState::render(Engine& engine, SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 8, 7, 14, 185);
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    auto& font = engine.font();
    if (screen_ == SubScreen::Options) {
        settingsMenu_.render(engine, renderer);
        return;
    }

    if (screen_ == SubScreen::Controls) {
        CombatGuide::render(engine, renderer, "[PRESS ENTER OR ESC TO BACK]");
        return;
    }

    SDL_Rect box{VIRTUAL_WIDTH / 2 - 106, 36, 212, 196};
    SDL_SetRenderDrawColor(renderer, 16, 14, 24, 238);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 185, 55, 70, 255);
    SDL_RenderDrawRect(renderer, &box);

    font.drawText(renderer, "PAUSED", VIRTUAL_WIDTH / 2, 48, {255, 215, 130, 255}, 2, TextAlign::Center);

    int y = 80;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        bool sel = (i == selected_);
        Color c = sel ? Color{255, 220, 115, 255} : Color{205, 208, 220, 255};
        std::string label = sel ? ("> " + items_[i] + " <") : items_[i];
        font.drawText(renderer, label, VIRTUAL_WIDTH / 2, y, c, 1, TextAlign::Center);
        y += 17;
    }
    font.drawText(renderer, "[Enter] Select   [Esc] Resume", VIRTUAL_WIDTH / 2, 212,
                  {180, 175, 165, 210}, 1, TextAlign::Center);
}

} // namespace kurokiri
