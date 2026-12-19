#pragma once

#include "core/Types.hpp"
#include "scenes/GameState.hpp"
#include <string>
#include <vector>

namespace kurokiri {

class ShopState : public GameState {
public:
    static bool tryPurchaseOrEquip(int itemIndex, PlayerProgression& prog, bool* outRefilled = nullptr);

    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

    bool isTransparent() const override { return true; }

private:
    int selected_ = 0;
    float feedbackTimer_ = 0.0f;
    std::string feedbackMsg_;
    Color feedbackCol_{255, 215, 115, 255};
};

} // namespace kurokiri
