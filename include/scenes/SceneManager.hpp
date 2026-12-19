#pragma once

#include "scenes/GameState.hpp"
#include <cstdint>
#include <memory>
#include <vector>

namespace kurokiri {

class Engine;

enum class PendingRestartFlag : uint32_t {
    None              = 0,
    RespawnCheckpoint = 1u << 0,
    RestartChapter    = 1u << 1,
    SyncProgression   = 1u << 2,
    RefillSupplies    = 1u << 3,
    AutoSave          = 1u << 4,
    ResetToShrine     = 1u << 5
};

inline PendingRestartFlag operator|(PendingRestartFlag a, PendingRestartFlag b) {
    return static_cast<PendingRestartFlag>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

inline PendingRestartFlag& operator|=(PendingRestartFlag& a, PendingRestartFlag b) {
    a = a | b;
    return a;
}

inline bool hasFlag(PendingRestartFlag mask, PendingRestartFlag flag) {
    return (static_cast<uint32_t>(mask) & static_cast<uint32_t>(flag)) != 0u;
}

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

    // Notify underlying GameplayState of pending restart/sync actions from Pause/GameOver/Shop
    void addPendingRestartFlags(PendingRestartFlag flags) { pendingRestartFlags_ |= flags; }
    PendingRestartFlag consumePendingRestartFlags() {
        PendingRestartFlag flags = pendingRestartFlags_;
        pendingRestartFlags_ = PendingRestartFlag::None;
        return flags;
    }

private:
    enum class PendingOpType { Push, Pop, ReplaceTop, ClearAllAndSet };
    struct PendingOp {
        PendingOpType type;
        std::unique_ptr<GameState> state;
    };

    std::vector<std::unique_ptr<GameState>> stack_;
    std::vector<PendingOp> pending_;
    PendingRestartFlag pendingRestartFlags_ = PendingRestartFlag::None;
};

} // namespace kurokiri
