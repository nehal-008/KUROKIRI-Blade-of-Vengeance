#pragma once

#include "scenes/GameState.hpp"
#include <memory>
#include <vector>

namespace kurokiri {

class Engine;

class SceneManager {
public:
    void pushState(std::unique_ptr<GameState> state);
    void popState();
    void changeState(std::unique_ptr<GameState> state);
    void clearAndSet(std::unique_ptr<GameState> state);

    void applyPending(Engine& engine);
    void handleInput(Engine& engine);
    void update(Engine& engine, float dt);
    void render(Engine& engine, SDL_Renderer* renderer);

    bool isEmpty() const { return stack_.empty(); }
    std::size_t depth() const { return stack_.size(); }
    GameState* top() const { return stack_.empty() ? nullptr : stack_.back().get(); }

    // Notify underlying GameplayState to retry checkpoint/chapter from Pause/GameOver
    void setPendingRestartMode(int mode) { pendingRestartMode_ = mode; }
    int consumePendingRestartMode() {
        int m = pendingRestartMode_;
        pendingRestartMode_ = 0;
        return m;
    }

private:
    enum class PendingOpType { Push, Pop, ReplaceTop, ClearAllAndSet };
    struct PendingOp {
        PendingOpType type;
        std::unique_ptr<GameState> state;
    };

    std::vector<std::unique_ptr<GameState>> stack_;
    std::vector<PendingOp> pending_;
    int pendingRestartMode_ = 0; // 1 = checkpoint, 2 = full chapter
};

} // namespace kurokiri
