#pragma once

#include "scenes/GameplayState.hpp"

namespace kurokiri {

class FlashbackState : public GameplayState {
public:
    explicit FlashbackState(std::string chapterPath = "data/chapters/prologue_flashback.json");

protected:
    void onChapterLoaded(Engine& engine) override;
    void onBossArenaReached(Engine& engine) override;
    void renderPostWorldOverlay(Engine& engine, SDL_Renderer* renderer) override;
    void update(Engine& engine, float dt) override;

private:
    bool tragedyCutsceneRunning_ = false;
    float memoryPulse_ = 0.0f;
};

} // namespace kurokiri
