#include "scenes/TitleState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/CombatGuide.hpp"
#include "scenes/FlashbackState.hpp"
#include "scenes/GameplayState.hpp"
#include "scenes/SceneManager.hpp"
#include "world/ChapterData.hpp"
#include <cmath>

namespace kurokiri {

void TitleState::onEnter(Engine& engine) {
    bg_.loadTheme(engine.resources(), ChapterTheme::Sanctum);
    kenjiTex_ = engine.resources().loadTexture("assets/sprites/player_samurai.png");
    cam_.setBounds({0.0f, 0.0f, 960.0f, 270.0f});
    cam_.snapTo({240.0f, 135.0f});
    particles_.clear();
    screen_ = SubScreen::Main;
    mainIndex_ = 0;
    animTimer_ = 0.0f;

    engine.audio().stopAmbient();
    engine.audio().playMusic("assets/audio/bgm_title.wav");
}

void TitleState::onExit(Engine& /*engine*/) {}

void TitleState::handleInput(Engine& engine) {
    auto& in = engine.input();

    if (screen_ == SubScreen::Main) {
        if (in.justPressed(GameAction::MenuUp)) {
            mainIndex_ = (mainIndex_ - 1 + static_cast<int>(mainItems_.size())) % static_cast<int>(mainItems_.size());
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::MenuDown)) {
            mainIndex_ = (mainIndex_ + 1) % static_cast<int>(mainItems_.size());
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::Confirm)) {
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            if (mainIndex_ == 0) {
                engine.resetStats();
                engine.scenes().changeState(std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json"));
            } else if (mainIndex_ == 1) {
                screen_ = SubScreen::ChapterSelect;
            } else if (mainIndex_ == 2) {
                screen_ = SubScreen::Controls;
            } else if (mainIndex_ == 3) {
                settingsMenu_.reset();
                screen_ = SubScreen::AudioSettings;
            } else if (mainIndex_ == 4) {
                engine.requestQuit();
            }
        }
    } else if (screen_ == SubScreen::ChapterSelect) {
        int count = static_cast<int>(chapterLabels_.size());
        if (in.justPressed(GameAction::MenuUp)) {
            chapterIndex_ = (chapterIndex_ - 1 + count) % count;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::MenuDown)) {
            chapterIndex_ = (chapterIndex_ + 1) % count;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::Main;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (in.justPressed(GameAction::Confirm)) {
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            engine.resetStats();
            const auto& paths = ChapterData::campaignChapterPaths();
            if (chapterIndex_ == 0) {
                engine.scenes().changeState(std::make_unique<FlashbackState>(paths[0]));
            } else if (chapterIndex_ < static_cast<int>(paths.size())) {
                engine.scenes().changeState(std::make_unique<GameplayState>(paths[chapterIndex_]));
            }
        }
    } else if (screen_ == SubScreen::Controls) {
        if (in.justPressed(GameAction::Confirm) || in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::Main;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
    } else if (screen_ == SubScreen::AudioSettings) {
        if (settingsMenu_.handleInput(engine)) {
            screen_ = SubScreen::Main;
        }
    }
}

void TitleState::update(Engine& /*engine*/, float dt) {
    animTimer_ += dt;
    cam_.snapTo({240.0f + animTimer_ * 12.0f, 135.0f});
    particles_.emitWeather(cam_.visibleWorldRect(), 0.35f, 0.75f, 0.2f, dt);
    particles_.update(dt);
}

void TitleState::render(Engine& engine, SDL_Renderer* renderer) {
    bg_.render(renderer, cam_);
    particles_.render(renderer, cam_);

    // Bridge floor silhouette & Kenji standing ready under the crimson moon
    SDL_SetRenderDrawColor(renderer, 16, 12, 20, 255);
    SDL_Rect bridge{0, 224, VIRTUAL_WIDTH, 46};
    SDL_RenderFillRect(renderer, &bridge);
    SDL_SetRenderDrawColor(renderer, 125, 30, 42, 255);
    SDL_RenderDrawLine(renderer, 0, 224, VIRTUAL_WIDTH, 224);

    if (kenjiTex_) {
        int frame = static_cast<int>(animTimer_ * 6.0f) % 4;
        SDL_Rect src{frame * 64, 0, 64, 48};
        SDL_Rect dst{322, 179, 64, 48};
        SDL_RenderCopyEx(renderer, kenjiTex_.get(), &src, &dst, 0.0, nullptr, SDL_FLIP_HORIZONTAL);
    }

    auto& font = engine.font();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    if (screen_ == SubScreen::Main) {
        font.drawText(renderer, "KUROKIRI", 42, 36, {245, 240, 238, 255}, 3);
        font.drawText(renderer, "BLADE OF VENGEANCE", 44, 68, {225, 65, 80, 255}, 1);
        SDL_SetRenderDrawColor(renderer, 210, 50, 65, 220);
        SDL_RenderDrawLine(renderer, 44, 80, 210, 80);

        int y = 104;
        for (int i = 0; i < static_cast<int>(mainItems_.size()); ++i) {
            bool sel = (i == mainIndex_);
            Color col = sel ? Color{255, 220, 120, 255} : Color{210, 214, 226, 230};
            std::string label = sel ? ("> " + mainItems_[i]) : ("  " + mainItems_[i]);
            font.drawText(renderer, label, 44, y, col, 1);
            y += 18;
        }
        font.drawText(renderer, "W/S or Arrows: Navigate  |  Enter/Space: Select",
                      14, VIRTUAL_HEIGHT - 14, {175, 180, 200, 195}, 1);
    } else if (screen_ == SubScreen::ChapterSelect) {
        SDL_Rect panel{28, 18, VIRTUAL_WIDTH - 56, VIRTUAL_HEIGHT - 36};
        SDL_SetRenderDrawColor(renderer, 12, 10, 18, 234);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 200, 165, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);

        font.drawText(renderer, "SELECT CHAPTER", VIRTUAL_WIDTH / 2, 26, {255, 215, 120, 255}, 2, TextAlign::Center);
        int y = 52;
        for (int i = 0; i < static_cast<int>(chapterLabels_.size()); ++i) {
            bool sel = (i == chapterIndex_);
            Color col = sel ? Color{255, 220, 120, 255} : Color{210, 215, 228, 230};
            std::string label = sel ? ("> " + chapterLabels_[i]) : ("  " + chapterLabels_[i]);
            font.drawText(renderer, label, 44, y, col, 1);
            y += 17;
        }
        font.drawText(renderer, "[ENTER] Begin Chapter   [ESC] Back",
                      VIRTUAL_WIDTH / 2, VIRTUAL_HEIGHT - 32, {185, 190, 210, 220}, 1, TextAlign::Center);
    } else if (screen_ == SubScreen::Controls) {
        CombatGuide::render(engine, renderer, "[ESC / ENTER] Return");
    } else if (screen_ == SubScreen::AudioSettings) {
        settingsMenu_.render(engine, renderer);
    }
}

} // namespace kurokiri
