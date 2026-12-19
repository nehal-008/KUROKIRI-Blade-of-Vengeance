#include "scenes/VictoryState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/TitleState.hpp"
#include <cstdio>

namespace kurokiri {

void VictoryState::onEnter(Engine& engine) {
    bg_.loadTheme(engine.resources(), ChapterTheme::Market);
    bg_.setAtmosphereTint({255, 190, 200, 35});
    cam_.setBounds({0.0f, 0.0f, 960.0f, 270.0f});
    cam_.snapTo({240.0f, 135.0f});
    particles_.clear();
    timer_ = 0.0f;
    engine.audio().stopAmbient();
    engine.audio().playMusic("assets/audio/bgm_victory.wav");
}

void VictoryState::onExit(Engine& /*engine*/) {}

void VictoryState::handleInput(Engine& engine) {
    if (timer_ > 0.8f &&
        (engine.input().justPressed(GameAction::Confirm) || engine.input().justPressed(GameAction::Cancel))) {
        engine.audio().playSound("assets/audio/sfx_ui_confirm.wav");
        engine.scenes().clearAndSet(std::make_unique<TitleState>());
    }
}

void VictoryState::update(Engine& /*engine*/, float dt) {
    timer_ += dt;
    particles_.emitWeather(cam_.visibleWorldRect(), 0.0f, 1.4f, 0.0f, dt);
    particles_.update(dt);
}

void VictoryState::render(Engine& engine, SDL_Renderer* renderer) {
    bg_.render(renderer, cam_);
    particles_.render(renderer, cam_);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 12, 10, 18, 200);
    SDL_Rect panel{52, 24, VIRTUAL_WIDTH - 104, VIRTUAL_HEIGHT - 48};
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 215, 180, 105, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const auto& st = engine.stats();
    auto& font = engine.font();

    font.drawText(renderer, "VENGEANCE FULFILLED", VIRTUAL_WIDTH / 2, 36,
                  {255, 220, 125, 255}, 2, TextAlign::Center);
    font.drawText(renderer, "Lord Kurogane has fallen. The rain clears at dawn.",
                  VIRTUAL_WIDTH / 2, 62, {235, 225, 235, 255}, 1, TextAlign::Center);

    int mins = static_cast<int>(st.totalTimeSec) / 60;
    int secs = static_cast<int>(st.totalTimeSec) % 60;
    char buf[128];
    std::snprintf(buf, sizeof(buf), "Campaign Time:      %02d:%02d", mins, secs);
    font.drawText(renderer, buf, 100, 92, {225, 230, 242, 255}, 1);

    std::snprintf(buf, sizeof(buf), "Perfect Parries:    %d", st.totalParries);
    font.drawText(renderer, buf, 100, 108, {255, 215, 115, 255}, 1);

    std::snprintf(buf, sizeof(buf), "Lethal Executions:  %d", st.totalExecutions);
    font.drawText(renderer, buf, 100, 124, {255, 115, 125, 255}, 1);

    std::snprintf(buf, sizeof(buf), "Enemies Defeated:   %d", st.totalKills);
    font.drawText(renderer, buf, 100, 140, {225, 230, 242, 255}, 1);

    std::snprintf(buf, sizeof(buf), "Deaths:             %d", st.totalDeaths);
    font.drawText(renderer, buf, 100, 156, {225, 230, 242, 255}, 1);

    int score = st.totalParries * 35 + st.totalExecutions * 45 + st.totalKills * 10 - st.totalDeaths * 50;
    std::string rank = "C (Wandering Ronin)";
    if (score >= 450 && st.totalDeaths <= 1) rank = "S (Sword Saint)";
    else if (score >= 280) rank = "A (Master Ronin)";
    else if (score >= 140) rank = "B (Shadow Blade)";

    std::string rankLine = "MASTER RANK: " + rank + " - " +
                           getDifficultyConfig(engine.progression().lowestDifficultyPlayed).label;
    font.drawText(renderer, rankLine, VIRTUAL_WIDTH / 2, 186,
                  {135, 245, 255, 255}, 1, TextAlign::Center);
    font.drawText(renderer, "[PRESS ENTER TO RETURN TO TITLE]", VIRTUAL_WIDTH / 2, 222,
                  {215, 195, 130, 255}, 1, TextAlign::Center);
}

} // namespace kurokiri
