#include "scenes/PauseState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "core/ResourceManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/CombatGuide.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/ShopState.hpp"
#include "scenes/TitleState.hpp"
#include <algorithm>

namespace kurokiri {

namespace {
constexpr int kArmoryVisibleCards = 6;
constexpr int kArmoryCardWidth = 204;
constexpr int kArmoryCardHeight = 28;
constexpr int kArmoryCardStride = 31;
constexpr int kArmoryListX = 23;
constexpr int kArmoryListStartY = 49;
} // namespace

void PauseState::ensureArmoryScrollVisible() {
    int total = ShopState::swordCount();
    if (armorySelected_ < armoryScrollTop_) {
        armoryScrollTop_ = armorySelected_;
    } else if (armorySelected_ >= armoryScrollTop_ + kArmoryVisibleCards) {
        armoryScrollTop_ = armorySelected_ - kArmoryVisibleCards + 1;
    }
    int maxScroll = std::max(0, total - kArmoryVisibleCards);
    armoryScrollTop_ = std::max(0, std::min(armoryScrollTop_, maxScroll));
}

void PauseState::onEnter(Engine& engine) {
    selected_ = 0;
    screen_ = SubScreen::Main;
    armorySelected_ = static_cast<int>(engine.progression().equippedSword);
    armoryScrollTop_ = 0;
    ensureArmoryScrollVisible();
    armoryFeedbackTimer_ = 0.0f;
    armoryFeedbackMsg_.clear();
    if (auto tex = engine.resources().loadTexture("assets/sprites/swords_ui.png")) {
        swordsTex_ = tex.get();
    } else {
        swordsTex_ = nullptr;
    }
    settingsMenu_.reset();
    engine.audio().playSound("assets/audio/sfx_ui_confirm.wav", 0.6f);
}

void PauseState::onExit(Engine& /*engine*/) {}

void PauseState::handleInput(Engine& engine) {
    auto& in = engine.input();
    if (screen_ == SubScreen::Armory) {
        int totalSwords = ShopState::swordCount();
        if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::Main;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            return;
        }
        if (in.justPressed(GameAction::MenuUp)) {
            armorySelected_ = (armorySelected_ - 1 + totalSwords) % totalSwords;
            ensureArmoryScrollVisible();
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::MenuDown)) {
            armorySelected_ = (armorySelected_ + 1) % totalSwords;
            ensureArmoryScrollVisible();
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::Confirm)) {
            auto& prog = engine.progression();
            ForgeItemView view = ShopState::resolveItem(armorySelected_, prog);
            if (!view.unlocked) {
                armoryFeedbackMsg_ = "LOCKED: " + view.lockHint;
                armoryFeedbackCol_ = {235, 115, 120, 255};
                engine.audio().playSound("assets/audio/sfx_block.wav", 0.7f);
            } else if (!view.owned) {
                armoryFeedbackMsg_ = "VISIT A SHRINE TO FORGE";
                armoryFeedbackCol_ = {255, 200, 115, 255};
                engine.audio().playSound("assets/audio/sfx_block.wav", 0.7f);
            } else if (ShopState::equipOwnedSword(armorySelected_, prog)) {
                engine.scenes().addPendingRestartFlags(
                    PendingRestartFlag::SyncProgression | PendingRestartFlag::AutoSave);
                armoryFeedbackMsg_ = "EQUIPPED " + std::string(prog.activeSword().name);
                armoryFeedbackCol_ = {125, 245, 195, 255};
                engine.audio().playSound("assets/audio/sfx_unsheathe.wav");
            }
            armoryFeedbackTimer_ = 1.6f;
        }
        return;
    }

    if (screen_ == SubScreen::Options) {
        if (settingsMenu_.handleInput(engine)) {
            screen_ = SubScreen::Main;
        }
        return;
    }

    if (screen_ == SubScreen::Difficulty) {
        if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::Main;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            return;
        }
        if (in.justPressed(GameAction::MenuUp) || in.justPressed(GameAction::MoveLeft)) {
            difficultyIndex_ = (difficultyIndex_ + 2) % 3;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::MenuDown) || in.justPressed(GameAction::MoveRight)) {
            difficultyIndex_ = (difficultyIndex_ + 1) % 3;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::Confirm)) {
            Difficulty chosen = static_cast<Difficulty>(difficultyIndex_);
            engine.progression().setDifficulty(chosen);
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            // Do NOT auto-save; reset boss & return to last attuned shrine immediately
            engine.scenes().addPendingRestartFlags(PendingRestartFlag::ResetToShrine);
            engine.scenes().popState();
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
            armorySelected_ = static_cast<int>(engine.progression().equippedSword);
            armoryScrollTop_ = 0;
            ensureArmoryScrollVisible();
            armoryFeedbackTimer_ = 0.0f;
            armoryFeedbackMsg_.clear();
            if (!swordsTex_) {
                if (auto tex = engine.resources().loadTexture("assets/sprites/swords_ui.png")) {
                    swordsTex_ = tex.get();
                }
            }
            screen_ = SubScreen::Armory;
            engine.audio().playSound("assets/audio/sfx_unsheathe.wav", 0.6f);
        } else if (selected_ == 2) {
            settingsMenu_.reset();
            screen_ = SubScreen::Options;
        } else if (selected_ == 3) {
            engine.scenes().addPendingRestartFlags(PendingRestartFlag::RespawnCheckpoint);
            engine.scenes().popState();
        } else if (selected_ == 4) {
            engine.scenes().addPendingRestartFlags(PendingRestartFlag::RestartChapter);
            engine.scenes().popState();
        } else if (selected_ == 5) {
            screen_ = SubScreen::Controls;
        } else if (selected_ == 6) {
            difficultyIndex_ = static_cast<int>(engine.progression().difficulty);
            screen_ = SubScreen::Difficulty;
        } else if (selected_ == 7) {
            engine.scenes().clearAndSet(std::make_unique<TitleState>());
        }
    }
}

void PauseState::update(Engine& /*engine*/, float dt) {
    if (armoryFeedbackTimer_ > 0.0f) {
        armoryFeedbackTimer_ = std::max(0.0f, armoryFeedbackTimer_ - dt);
    }
}

void PauseState::render(Engine& engine, SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 8, 7, 14, screen_ == SubScreen::Armory ? 215 : 185);
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    auto& font = engine.font();
    if (screen_ == SubScreen::Armory) {
        const auto& prog = engine.progression();
        int totalSwords = ShopState::swordCount();

        SDL_Rect panel{14, 10, 452, 250};
        SDL_SetRenderDrawColor(renderer, 15, 13, 22, 245);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 205, 165, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);

        font.drawText(renderer, "ARMORY - EQUIP BLADE", 24, 21, {255, 215, 120, 255}, 1);
        font.drawText(renderer, "FORGE AT SHRINES", 456, 21, {178, 198, 225, 235}, 1, TextAlign::Right);
        SDL_SetRenderDrawColor(renderer, 85, 72, 95, 220);
        SDL_RenderDrawLine(renderer, 20, 41, 460, 41);

        SDL_Rect leftPane{20, 45, 210, 193};
        SDL_SetRenderDrawColor(renderer, 12, 10, 20, 235);
        SDL_RenderFillRect(renderer, &leftPane);
        SDL_SetRenderDrawColor(renderer, 74, 64, 92, 220);
        SDL_RenderDrawRect(renderer, &leftPane);

        int endIdx = std::min(totalSwords, armoryScrollTop_ + kArmoryVisibleCards);
        for (int i = armoryScrollTop_; i < endIdx; ++i) {
            int slot = i - armoryScrollTop_;
            SDL_Rect card{kArmoryListX, kArmoryListStartY + slot * kArmoryCardStride,
                          kArmoryCardWidth, kArmoryCardHeight};
            ForgeItemView view = ShopState::resolveItem(i, prog);
            ShopState::drawBladeCard(renderer, font, swordsTex_, card, view, prog,
                                     i == armorySelected_, true);
        }

        if (armoryScrollTop_ > 0) {
            font.drawText(renderer, "^", leftPane.x + leftPane.w / 2, leftPane.y - 1,
                          {215, 190, 130, 230}, 1, TextAlign::Center);
        }
        if (endIdx < totalSwords) {
            font.drawText(renderer, "v", leftPane.x + leftPane.w / 2, leftPane.y + leftPane.h - 8,
                          {215, 190, 130, 230}, 1, TextAlign::Center);
        }

        SDL_Rect detail{236, 45, 224, 193};
        ForgeItemView selView = ShopState::resolveItem(armorySelected_, prog);
        ShopState::drawBladeDetail(renderer, font, swordsTex_, selView, prog, detail, true);

        if (armoryFeedbackTimer_ > 0.0f) {
            font.drawText(renderer, armoryFeedbackMsg_, VIRTUAL_WIDTH / 2, 244,
                          armoryFeedbackCol_, 1, TextAlign::Center);
        } else {
            std::string prompt;
            if (!selView.unlocked) {
                prompt = "[LOCKED] " + selView.lockHint + "   [ESC] Back";
            } else if (!selView.owned) {
                prompt = "[FORGE AT SHRINE]   [ESC] Back";
            } else if (selView.equipped) {
                prompt = "[EQUIPPED]   [ESC] Back";
            } else {
                prompt = "[ENTER] Equip   [ESC] Back";
            }
            font.drawText(renderer, prompt, VIRTUAL_WIDTH / 2, 244,
                          {195, 200, 218, 230}, 1, TextAlign::Center);
        }
        return;
    }

    if (screen_ == SubScreen::Options) {
        settingsMenu_.render(engine, renderer);
        return;
    }

    if (screen_ == SubScreen::Difficulty) {
        SDL_Rect box{VIRTUAL_WIDTH / 2 - 148, 42, 296, 184};
        SDL_SetRenderDrawColor(renderer, 16, 14, 24, 242);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 205, 165, 95, 255);
        SDL_RenderDrawRect(renderer, &box);

        font.drawText(renderer, "DIFFICULTY", VIRTUAL_WIDTH / 2, 54,
                      {255, 215, 130, 255}, 2, TextAlign::Center);
        const char* labels[] = {"BEGINNER", "RONIN", "IMPOSSIBLE"};
        const char* descs[] = {
            "Forgiving parry, +40% Focus, softer foes (+46 HP)",
            "Intended challenge, balanced parry & Focus (+38 HP)",
            "Tight parry, -20% Focus, fierce foes (+30 HP)"
        };
        int y = 88;
        for (int i = 0; i < 3; ++i) {
            bool sel = (i == difficultyIndex_);
            Color c = sel ? Color{255, 220, 115, 255} : Color{205, 208, 220, 255};
            std::string tag = (static_cast<int>(engine.progression().difficulty) == i) ? " [CURRENT]" : "";
            std::string line = (sel ? "> " : "  ") + std::string(labels[i]) + tag;
            font.drawText(renderer, line, VIRTUAL_WIDTH / 2, y, c, 1, TextAlign::Center);
            if (sel) {
                font.drawText(renderer, descs[i], VIRTUAL_WIDTH / 2, y + 12,
                              {175, 205, 235, 235}, 1, TextAlign::Center);
            }
            y += 28;
        }
        font.drawWrapped(renderer, "Switching resets boss & returns to last shrine (not auto-saved).",
                         box.x + 14, 178, box.w - 28, {255, 135, 115, 240}, 1);
        font.drawText(renderer, "[ENTER] Apply   [ESC] Cancel", VIRTUAL_WIDTH / 2, 208,
                      {210, 195, 145, 230}, 1, TextAlign::Center);
        return;
    }

    if (screen_ == SubScreen::Controls) {
        CombatGuide::render(engine, renderer, "[PRESS ENTER OR ESC TO BACK]");
        return;
    }

    SDL_Rect box{VIRTUAL_WIDTH / 2 - 110, 30, 220, 212};
    SDL_SetRenderDrawColor(renderer, 16, 14, 24, 238);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 185, 55, 70, 255);
    SDL_RenderDrawRect(renderer, &box);

    font.drawText(renderer, "PAUSED", VIRTUAL_WIDTH / 2, 40, {255, 215, 130, 255}, 2, TextAlign::Center);
    std::string diffBadge = std::string(getDifficultyConfig(engine.progression().difficulty).label);
    font.drawText(renderer, diffBadge, box.x + box.w - 8, 36, {185, 210, 240, 210}, 1, TextAlign::Right);

    int y = 68;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        bool sel = (i == selected_);
        Color c = sel ? Color{255, 220, 115, 255} : Color{205, 208, 220, 255};
        std::string label = sel ? ("> " + items_[i] + " <") : items_[i];
        font.drawText(renderer, label, VIRTUAL_WIDTH / 2, y, c, 1, TextAlign::Center);
        y += 17;
    }
    font.drawText(renderer, "[Enter] Select   [Esc] Resume", VIRTUAL_WIDTH / 2, 224,
                  {180, 175, 165, 210}, 1, TextAlign::Center);
}

} // namespace kurokiri
