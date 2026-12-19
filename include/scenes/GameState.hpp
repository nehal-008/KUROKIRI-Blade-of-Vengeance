#pragma once

#include <SDL2/SDL.h>

namespace kurokiri {

class Engine;

class GameState {
public:
    virtual ~GameState() = default;

    virtual void onEnter(Engine& engine) = 0;
    virtual void onExit(Engine& engine) = 0;
    virtual void handleInput(Engine& engine) = 0;
    virtual void update(Engine& engine, float dt) = 0;
    virtual void render(Engine& engine, SDL_Renderer* renderer) = 0;

    virtual bool isTransparent() const { return false; }
    virtual bool blocksUpdateBelow() const { return true; }
};

} // namespace kurokiri
