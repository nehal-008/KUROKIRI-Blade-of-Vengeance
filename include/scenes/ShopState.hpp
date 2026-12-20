#pragma once

#include "core/Types.hpp"
#include "scenes/GameState.hpp"
#include <string>

struct SDL_Rect;
struct SDL_Texture;

namespace kurokiri {

class BitmapFont;

struct ForgeItemView {
    int index = 0;
    bool isSword = false;
    bool unlocked = false;
    bool owned = false;
    bool equipped = false;
    bool maxed = false;
    int level = 0;
    int maxLevel = 0;
    int cost = 0;
    std::string name;
    std::string subtitle;
    std::string rightTag;
    std::string cardSublabel;
    std::string description;
    std::string lockHint;
};

class ShopState : public GameState {
public:
    static int swordCount();
    static int itemCount();
    static ForgeItemView resolveItem(int itemIndex, const PlayerProgression& prog);
    static bool equipOwnedSword(int swordIndex, PlayerProgression& prog);
    static bool tryPurchaseOrEquip(int itemIndex, PlayerProgression& prog, bool* outRefilled = nullptr);

    // Shared UI helpers reused by PauseState Armory sub-screen
    static void drawBladeCard(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* swordsTex,
                              const SDL_Rect& card, const ForgeItemView& view,
                              const PlayerProgression& prog, bool selected, bool armoryMode);
    static void drawBladeDetail(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* swordsTex,
                                const ForgeItemView& view, const PlayerProgression& prog,
                                const SDL_Rect& detailRect, bool armoryMode);
    static void drawBuildFooter(SDL_Renderer* renderer, BitmapFont& font,
                                const PlayerProgression& prog, int x, int y, int width);

    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

    bool isTransparent() const override { return true; }

private:
    void ensureScrollVisible();

    int selected_ = 0;
    int scrollTop_ = 0;
    float feedbackTimer_ = 0.0f;
    std::string feedbackMsg_;
    Color feedbackCol_{255, 215, 115, 255};
    SDL_Texture* swordsTex_ = nullptr;
    SDL_Texture* iconsTex_ = nullptr;
};

} // namespace kurokiri
