#include "scenes/FlashbackState.hpp"

#include "core/Engine.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include <cmath>

namespace kurokiri {

FlashbackState::FlashbackState(std::string chapterPath)
    : GameplayState(std::move(chapterPath)) {}

void FlashbackState::onChapterLoaded(Engine& engine) {
    bg_.setAtmosphereTint({65, 18, 22, 65});
    GameplayState::onChapterLoaded(engine);
}

void FlashbackState::onBossArenaReached(Engine& engine) {
    bossTriggered_ = true;
    tragedyCutsceneRunning_ = true;
    camera_.setBounds({chapter_.arenaMinX, 0.0f,
                       chapter_.arenaMaxX - chapter_.arenaMinX, tileMap_.worldHeight()});
    if (!chapter_.bossCutscenePath.empty()) {
        startCutsceneFromFile(engine, chapter_.bossCutscenePath);
    }
}

void FlashbackState::update(Engine& engine, float dt) {
    memoryPulse_ += dt;
    GameplayState::update(engine, dt);

    if (tragedyCutsceneRunning_ && !director_.isActive()) {
        if (!chapter_.nextChapterPath.empty()) {
            engine.scenes().changeState(std::make_unique<GameplayState>(chapter_.nextChapterPath));
        }
    }
}

void FlashbackState::renderPostWorldOverlay(Engine& engine, SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    uint8_t borderA = static_cast<uint8_t>(55 + 15 * std::sin(memoryPulse_ * 2.0f));
    SDL_SetRenderDrawColor(renderer, 50, 12, 16, borderA);
    SDL_Rect topEdge{0, 0, VIRTUAL_WIDTH, 14};
    SDL_Rect botEdge{0, VIRTUAL_HEIGHT - 14, VIRTUAL_WIDTH, 14};
    SDL_RenderFillRect(renderer, &topEdge);
    SDL_RenderFillRect(renderer, &botEdge);

    if (!director_.isActive()) {
        engine.font().drawText(renderer, "MEMORY - 12 YEARS AGO (Reach Master Renjiro ->)",
                               VIRTUAL_WIDTH / 2, 6, {245, 195, 185, 200}, 1, TextAlign::Center);
    }
}

} // namespace kurokiri
