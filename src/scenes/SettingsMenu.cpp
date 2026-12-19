#include "scenes/SettingsMenu.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "core/Types.hpp"
#include "graphics/BitmapFont.hpp"
#include <array>
#include <cstdio>
#include <string>

namespace kurokiri {

bool SettingsMenu::handleInput(Engine& engine) {
    auto& in = engine.input();

    if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause)) {
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        return true;
    }
    if (in.justPressed(GameAction::MenuUp)) {
        selected_ = (selected_ - 1 + kOptionCount) % kOptionCount;
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::MenuDown)) {
        selected_ = (selected_ + 1) % kOptionCount;
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }

    auto adjustSelected = [&](int dir) {
        if (selected_ == 0) {
            engine.audio().setMasterVolume(engine.audio().masterVolume() + dir * 0.1f);
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (selected_ == 1) {
            engine.audio().setMusicVolume(engine.audio().musicVolume() + dir * 0.1f);
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (selected_ == 2) {
            engine.audio().setSfxVolume(engine.audio().sfxVolume() + dir * 0.1f);
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (selected_ == 3) {
            engine.toggleFullscreen();
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
        } else if (selected_ == 4) {
            engine.cycleWindowResolution(dir);
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (selected_ == 5) {
            engine.toggleIntegerScaling();
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        } else if (selected_ == 6) {
            engine.toggleScanlines();
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        }
    };

    if (in.justPressed(GameAction::MoveLeft)) {
        adjustSelected(-1);
    } else if (in.justPressed(GameAction::MoveRight)) {
        adjustSelected(1);
    } else if (in.justPressed(GameAction::Confirm)) {
        if (selected_ == kOptionCount - 1) {
            engine.audio().playSound("assets/audio/sfx_ui_move.wav");
            return true;
        }
        if (selected_ >= 3 && selected_ <= 6) {
            adjustSelected(1);
        } else {
            engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
        }
    }
    return false;
}

void SettingsMenu::render(Engine& engine, SDL_Renderer* renderer) const {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_Rect panel{60, 22, VIRTUAL_WIDTH - 120, VIRTUAL_HEIGHT - 44};
    SDL_SetRenderDrawColor(renderer, 14, 12, 22, 242);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 200, 165, 95, 255);
    SDL_RenderDrawRect(renderer, &panel);

    auto& font = engine.font();
    font.drawText(renderer, "AUDIO & VIDEO", VIRTUAL_WIDTH / 2, 32, {255, 215, 120, 255}, 2, TextAlign::Center);

    const std::array<float, 3> audioVals = {
        engine.audio().masterVolume(),
        engine.audio().musicVolume(),
        engine.audio().sfxVolume()
    };
    const char* audioNames[3] = {"Master Volume", "Music Volume", "SFX Volume"};

    font.drawText(renderer, "- AUDIO -", 84, 56, {195, 115, 120, 220}, 1);
    int y = 69;
    for (int i = 0; i < 3; ++i) {
        bool sel = (i == selected_);
        Color col = sel ? Color{255, 220, 115, 255} : Color{215, 220, 232, 255};
        int pct = static_cast<int>(audioVals[i] * 100.0f + 0.5f);
        char label[64];
        std::snprintf(label, sizeof(label), "%s %-14s", sel ? ">" : " ", audioNames[i]);
        font.drawText(renderer, label, 82, y, col, 1);

        // Volume slider bar
        SDL_Rect barBg{228, y + 1, 86, 6};
        SDL_SetRenderDrawColor(renderer, 35, 32, 48, 255);
        SDL_RenderFillRect(renderer, &barBg);
        int fillW = static_cast<int>(86.0f * math::clamp(audioVals[i], 0.0f, 1.0f));
        SDL_Rect barFill{228, y + 1, fillW, 6};
        SDL_SetRenderDrawColor(renderer, sel ? 255 : 185, sel ? 215 : 155, sel ? 115 : 85, 255);
        SDL_RenderFillRect(renderer, &barFill);
        SDL_SetRenderDrawColor(renderer, 120, 112, 138, 220);
        SDL_RenderDrawRect(renderer, &barBg);

        char pctText[16];
        std::snprintf(pctText, sizeof(pctText), "<%3d%%>", pct);
        font.drawText(renderer, pctText, 322, y, col, 1);
        y += 17;
    }

    font.drawText(renderer, "- VIDEO -", 84, 124, {125, 195, 225, 220}, 1);
    std::string resLabel = engine.windowResolutionLabel();
    const std::array<std::pair<const char*, std::string>, 4> videoRows = {{
        {"Fullscreen",    engine.isFullscreen() ? "ON" : "OFF"},
        {"Window Size",   resLabel},
        {"Pixel Scaling", engine.isIntegerScaling() ? "INTEGER" : "FIT"},
        {"CRT Scanlines", engine.scanlinesEnabled() ? "ON" : "OFF"}
    }};

    y = 137;
    for (int i = 0; i < 4; ++i) {
        int idx = 3 + i;
        bool sel = (idx == selected_);
        Color col = sel ? Color{255, 220, 115, 255} : Color{215, 220, 232, 255};
        char row[80];
        std::snprintf(row, sizeof(row), "%s %-15s   < %-12s >",
                      sel ? ">" : " ", videoRows[i].first, videoRows[i].second.c_str());
        font.drawText(renderer, row, 82, y, col, 1);
        y += 17;
    }

    bool backSel = (selected_ == kOptionCount - 1);
    font.drawText(renderer, backSel ? "> BACK <" : "BACK",
                  VIRTUAL_WIDTH / 2, 210,
                  backSel ? Color{255, 220, 115, 255} : Color{210, 214, 226, 255},
                  1, TextAlign::Center);

    font.drawText(renderer, "[A/D] Adjust   [Enter] Toggle   [Esc] Back",
                  VIRTUAL_WIDTH / 2, 230, {185, 180, 165, 220}, 1, TextAlign::Center);
}

} // namespace kurokiri
