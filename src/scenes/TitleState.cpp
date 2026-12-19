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
#include <cstdio>

namespace kurokiri {

void TitleState::refreshSlotSummaries(Engine& engine) {
    for (int i = 0; i < SaveManager::kSlotCount; ++i) {
        slotSummaries_[i] = engine.saves().inspectSlot(i);
    }
}

void TitleState::onEnter(Engine& engine) {
    bg_.loadTheme(engine.resources(), ChapterTheme::Sanctum);
    kenjiTex_ = engine.resources().loadTexture("assets/sprites/player_samurai.png");
    cam_.setBounds({0.0f, 0.0f, 960.0f, 270.0f});
    cam_.snapTo({240.0f, 135.0f});
    particles_.clear();
    screen_ = SubScreen::Main;
    mainIndex_ = 0;
    slotIndex_ = 0;
    deleteConfirmSlot_ = -1;
    difficultyIndex_ = 1;
    draftName_.clear();
    pendingName_ = "Kenji";
    animTimer_ = 0.0f;
    refreshSlotSummaries(engine);
    engine.input().endTextInput();

    engine.audio().stopAmbient();
    engine.audio().playMusic("assets/audio/bgm_title.wav");
}

void TitleState::onExit(Engine& engine) {
    engine.input().endTextInput();
}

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
                refreshSlotSummaries(engine);
                deleteConfirmSlot_ = -1;
                screen_ = SubScreen::SlotSelect;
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
    } else if (screen_ == SubScreen::SlotSelect) {
        if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            if (deleteConfirmSlot_ >= 0) {
                deleteConfirmSlot_ = -1;
            } else {
                screen_ = SubScreen::Main;
            }
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            return;
        }
        if (in.justPressed(GameAction::MenuUp)) {
            slotIndex_ = (slotIndex_ - 1 + SaveManager::kSlotCount) % SaveManager::kSlotCount;
            deleteConfirmSlot_ = -1;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
        if (in.justPressed(GameAction::MenuDown)) {
            slotIndex_ = (slotIndex_ + 1) % SaveManager::kSlotCount;
            deleteConfirmSlot_ = -1;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }

        bool delPressed = in.justPressed(GameAction::HeavyAttack);
        if (delPressed && slotSummaries_[slotIndex_].exists) {
            if (deleteConfirmSlot_ == slotIndex_) {
                engine.saves().deleteSlot(slotIndex_);
                deleteConfirmSlot_ = -1;
                refreshSlotSummaries(engine);
                engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            } else {
                deleteConfirmSlot_ = slotIndex_;
                engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            }
            return;
        }

        if (in.justPressed(GameAction::Confirm)) {
            const auto& sum = slotSummaries_[slotIndex_];
            if (deleteConfirmSlot_ == slotIndex_) {
                engine.saves().deleteSlot(slotIndex_);
                deleteConfirmSlot_ = -1;
                refreshSlotSummaries(engine);
                engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
                return;
            }
            if (!sum.exists) {
                draftName_.clear();
                in.beginTextInput();
                in.clearBuffers();
                screen_ = SubScreen::NameEntry;
                engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            } else if (!sum.corrupt) {
                SaveData loaded;
                if (engine.saves().loadSlot(slotIndex_, loaded)) {
                    engine.setActiveSaveSlot(slotIndex_);
                    engine.progression() = loaded.progression;
                    engine.stats() = loaded.stats;
                    engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
                    if (loaded.chapterIndex == 0) {
                        auto fb = std::make_unique<FlashbackState>(loaded.chapterPath);
                        fb->applyLoadedSave(loaded);
                        engine.scenes().changeState(std::move(fb));
                    } else {
                        auto gp = std::make_unique<GameplayState>(loaded.chapterPath);
                        gp->applyLoadedSave(loaded);
                        engine.scenes().changeState(std::move(gp));
                    }
                } else {
                    refreshSlotSummaries(engine);
                }
            } else {
                deleteConfirmSlot_ = slotIndex_;
                engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            }
        }
    } else if (screen_ == SubScreen::NameEntry) {
        std::string typed = in.consumeTextInput();
        for (char ch : typed) {
            if (ch == '\b') {
                if (!draftName_.empty()) {
                    draftName_.pop_back();
                    engine.audio().playSound("assets/audio/sfx_ui_move.wav");
                }
                continue;
            }
            if (draftName_.size() >= kMaxPlayerNameLen) continue;
            if (ch == ' ' && (draftName_.empty() || draftName_.back() == ' ')) continue;
            draftName_.push_back(ch);
        }

        if (in.consumeTextCancel()) {
            in.endTextInput();
            in.clearBuffers();
            screen_ = SubScreen::SlotSelect;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (in.consumeTextSubmit()) {
            while (!draftName_.empty() && draftName_.back() == ' ') {
                draftName_.pop_back();
            }
            pendingName_ = draftName_.empty() ? "Kenji" : draftName_;
            in.endTextInput();
            in.clearBuffers();
            difficultyIndex_ = 1; // Default highlight: Ronin
            screen_ = SubScreen::DifficultySelect;
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
        }
    } else if (screen_ == SubScreen::DifficultySelect) {
        if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
            screen_ = SubScreen::SlotSelect;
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
            Difficulty chosenDiff = static_cast<Difficulty>(difficultyIndex_);
            engine.startNewCampaign(slotIndex_, pendingName_, chosenDiff);
            SaveData initSave;
            initSave.version = SaveManager::kSaveVersion;
            initSave.valid = true;
            initSave.playerName = pendingName_;
            initSave.difficulty = chosenDiff;
            initSave.lowestDifficultyPlayed = chosenDiff;
            initSave.chapterPath = "data/chapters/prologue_flashback.json";
            initSave.chapterIndex = 0;
            initSave.hasCheckpoint = false;
            initSave.progression = engine.progression();
            initSave.stats = engine.stats();
            engine.saves().saveSlot(slotIndex_, initSave);
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
            engine.scenes().changeState(std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json"));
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
    } else if (screen_ == SubScreen::SlotSelect) {
        SDL_Rect panel{38, 26, VIRTUAL_WIDTH - 76, VIRTUAL_HEIGHT - 52};
        SDL_SetRenderDrawColor(renderer, 12, 10, 18, 238);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 205, 170, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);

        font.drawText(renderer, "SELECT SAVE SLOT", VIRTUAL_WIDTH / 2, 36,
                      {255, 220, 125, 255}, 2, TextAlign::Center);

        int cy = 68;
        for (int i = 0; i < SaveManager::kSlotCount; ++i) {
            bool sel = (i == slotIndex_);
            const auto& sum = slotSummaries_[i];
            SDL_Rect card{56, cy, VIRTUAL_WIDTH - 112, 42};
            SDL_SetRenderDrawColor(renderer, sel ? 38 : 20, sel ? 30 : 18, sel ? 52 : 30, 240);
            SDL_RenderFillRect(renderer, &card);
            Color bCol = (deleteConfirmSlot_ == i) ? Color{255, 85, 95, 255}
                : (sel ? Color{255, 215, 115, 255} : Color{95, 86, 112, 255});
            SDL_SetRenderDrawColor(renderer, bCol.r, bCol.g, bCol.b, bCol.a);
            SDL_RenderDrawRect(renderer, &card);

            std::string header = (sel ? "> SLOT " : "  SLOT ") + std::to_string(i + 1);
            font.drawText(renderer, header, card.x + 8, card.y + 7, bCol, 1);

            if (deleteConfirmSlot_ == i) {
                font.drawText(renderer, "Press [X / ENTER] again to DELETE this save!",
                              card.x + 8, card.y + 22, {255, 125, 125, 255}, 1);
            } else if (!sum.exists) {
                font.drawText(renderer, "EMPTY SLOT  -  [ENTER] New Game",
                              card.x + 8, card.y + 22, {175, 185, 205, 220}, 1);
            } else if (sum.corrupt) {
                font.drawText(renderer, "CORRUPT DATA  -  [X] Clear Slot",
                              card.x + 8, card.y + 22, {255, 105, 115, 255}, 1);
            } else {
                int mins = static_cast<int>(sum.totalTimeSec) / 60;
                int secs = static_cast<int>(sum.totalTimeSec) % 60;
                char info[128];
                std::snprintf(info, sizeof(info), "%s | Ch %d | %s | %02d:%02d",
                              sum.playerName.c_str(), sum.chapterIndex,
                              getDifficultyConfig(sum.difficulty).label, mins, secs);
                font.drawText(renderer, info, card.x + 8, card.y + 22, {230, 235, 245, 255}, 1);
            }
            cy += 50;
        }
        font.drawText(renderer, "[ENTER] Play/New   [X] Delete Slot   [ESC] Back",
                      VIRTUAL_WIDTH / 2, panel.y + panel.h - 16, {210, 195, 145, 230}, 1, TextAlign::Center);
    } else if (screen_ == SubScreen::DifficultySelect) {
        SDL_Rect panel{72, 42, VIRTUAL_WIDTH - 144, 184};
        SDL_SetRenderDrawColor(renderer, 12, 10, 18, 240);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 205, 170, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);

        font.drawText(renderer, "SELECT DIFFICULTY", VIRTUAL_WIDTH / 2, panel.y + 16,
                      {255, 220, 125, 255}, 2, TextAlign::Center);
        const char* labels[] = {"BEGINNER", "RONIN (RECOMMENDED)", "IMPOSSIBLE"};
        const char* descs[] = {
            "0.70x foe dmg, 0.21s parry, 1.40x Focus, +46 HP heal",
            "Intended challenge, 0.165s parry, 1.00x Focus, +38 HP",
            "1.25x foe dmg, 0.125s parry, 0.80x Focus, +30 HP heal"
        };
        int y = panel.y + 52;
        for (int i = 0; i < 3; ++i) {
            bool sel = (i == difficultyIndex_);
            Color col = sel ? Color{255, 220, 115, 255} : Color{210, 215, 228, 230};
            std::string label = sel ? ("> " + std::string(labels[i])) : ("  " + std::string(labels[i]));
            font.drawText(renderer, label, VIRTUAL_WIDTH / 2, y, col, 1, TextAlign::Center);
            if (sel) {
                font.drawText(renderer, descs[i], VIRTUAL_WIDTH / 2, y + 12,
                              {175, 210, 240, 235}, 1, TextAlign::Center);
            }
            y += 30;
        }
        font.drawText(renderer, "[ENTER] Begin Campaign   [ESC] Back",
                      VIRTUAL_WIDTH / 2, panel.y + panel.h - 20, {225, 195, 125, 240}, 1, TextAlign::Center);
    } else if (screen_ == SubScreen::NameEntry) {
        SDL_Rect panel{82, 58, VIRTUAL_WIDTH - 164, 154};
        SDL_SetRenderDrawColor(renderer, 12, 10, 18, 240);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 205, 170, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 180, 48, 62, 220);
        SDL_RenderDrawLine(renderer, panel.x + 24, panel.y + 38, panel.x + panel.w - 24, panel.y + 38);

        font.drawText(renderer, "ENTER YOUR NAME", VIRTUAL_WIDTH / 2, panel.y + 18,
                      {255, 220, 125, 255}, 2, TextAlign::Center);

        SDL_Rect inputBox{VIRTUAL_WIDTH / 2 - 110, panel.y + 62, 220, 30};
        SDL_SetRenderDrawColor(renderer, 24, 20, 34, 255);
        SDL_RenderFillRect(renderer, &inputBox);
        SDL_SetRenderDrawColor(renderer, 235, 195, 110, 255);
        SDL_RenderDrawRect(renderer, &inputBox);

        bool showCursor = (static_cast<int>(animTimer_ * 2.5f) % 2) == 0;
        std::string display = draftName_;
        Color nameColor{245, 242, 235, 255};
        if (display.empty()) {
            display = showCursor ? "_" : "";
        } else if (showCursor && display.size() < kMaxPlayerNameLen) {
            display.push_back('_');
        }
        font.drawText(renderer, display, VIRTUAL_WIDTH / 2, inputBox.y + 8,
                      nameColor, 2, TextAlign::Center);

        font.drawText(renderer, "Leave blank for Kenji (max 14 chars)",
                      VIRTUAL_WIDTH / 2, panel.y + 106, {180, 185, 205, 220}, 1, TextAlign::Center);
        font.drawText(renderer, "[ENTER] Choose Difficulty   [ESC] Back",
                      VIRTUAL_WIDTH / 2, panel.y + 130, {225, 195, 125, 240}, 1, TextAlign::Center);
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
