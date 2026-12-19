#pragma once

#include "scenes/GameState.hpp"
#include <string>
#include <vector>

namespace kurokiri {

class GameOverState : public GameState {
public:
    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

    bool isTransparent() const override { return true; }

private:
    int selected_ = 0;
    float timer_ = 0.0f;
    std::vector<std::string> items_ = {
        "RETRY CHECKPOINT",
        "RESTART CHAPTER",
        "RETURN TO TITLE"
    };
};

} // namespace kurokiri
