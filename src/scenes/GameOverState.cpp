#include "scenes/GameOverState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/TitleState.hpp"

namespace kurokiri {

void GameOverState::onEnter(Engine& engine) {
    selected_ = 0;
    timer_ = 0.0f;
    engine.audio().playSound("assets/audio/sfx_execution.wav", 0.7f);
}

void GameOverState::onExit(Engine& /*engine*/) {}

void GameOverState::handleInput(Engine& engine) {
    if (timer_ < 0.45f) return;
    auto& in = engine.input();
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
            engine.scenes().addPendingRestartFlags(PendingRestartFlag::RespawnCheckpoint);
            engine.scenes().popState();
        } else if (selected_ == 1) {
            engine.scenes().addPendingRestartFlags(PendingRestartFlag::RestartChapter);
            engine.scenes().popState();
        } else {
            engine.scenes().clearAndSet(std::make_unique<TitleState>());
        }
    }
}

void GameOverState::update(Engine& /*engine*/, float dt) {
    timer_ += dt;
}

void GameOverState::render(Engine& engine, SDL_Renderer* renderer) {
    float fade = math::clamp(timer_ / 0.6f, 0.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 20, 4, 8, static_cast<uint8_t>(205 * fade));
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    auto& font = engine.font();
    uint8_t a = static_cast<uint8_t>(255 * fade);
    font.drawText(renderer, "DISHONORED", VIRTUAL_WIDTH / 2, 66, {225, 45, 60, a}, 3, TextAlign::Center);
    font.drawText(renderer, "Your blade faltered in the mist...", VIRTUAL_WIDTH / 2, 102,
                  {210, 195, 200, a}, 1, TextAlign::Center);

    if (timer_ >= 0.45f) {
        int y = 142;
        for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
            bool sel = (i == selected_);
            Color c = sel ? Color{255, 215, 115, 255} : Color{195, 195, 210, 255};
            std::string label = sel ? ("> " + items_[i] + " <") : items_[i];
            font.drawText(renderer, label, VIRTUAL_WIDTH / 2, y, c, 1, TextAlign::Center);
            y += 20;
        }
    }
}

} // namespace kurokiri
