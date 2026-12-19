#pragma once

#include "graphics/Camera2D.hpp"
#include "graphics/ParallaxBackground.hpp"
#include "graphics/ParticleSystem.hpp"
#include "scenes/GameState.hpp"

namespace kurokiri {

class VictoryState : public GameState {
public:
    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

private:
    ParallaxBackground bg_;
    Camera2D cam_;
    ParticleSystem particles_{400};
    float timer_ = 0.0f;
};

} // namespace kurokiri
