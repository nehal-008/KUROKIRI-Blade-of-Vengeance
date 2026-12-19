#include "scenes/ShopState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include <cstdio>

namespace kurokiri {

namespace {
constexpr int kTotalShopItems = 10;
}

bool ShopState::tryPurchaseOrEquip(int idx, PlayerProgression& prog, bool* outRefilled) {
    if (outRefilled) *outRefilled = false;
    if (idx < 0 || idx >= kTotalShopItems) return false;

    if (idx < 5) {
        SwordId sid = static_cast<SwordId>(idx);
        const SwordSpec& sw = getSwordSpec(sid);
        if (prog.unlockedSwords[idx]) {
            prog.equippedSword = sid;
            return true;
        }
        if (prog.ryo >= sw.cost) {
            prog.ryo -= sw.cost;
            prog.unlockedSwords[idx] = true;
            prog.equippedSword = sid;
            return true;
        }
        return false;
    }

    if (idx == 5) {
        if (prog.kunaiLevel >= 2 || prog.ryo < 75) return false;
        prog.ryo -= 75;
        ++prog.kunaiLevel;
        return true;
    }
    if (idx == 6) {
        if (prog.damageLevel >= 3 || prog.ryo < 110) return false;
        prog.ryo -= 110;
        ++prog.damageLevel;
        return true;
    }
    if (idx == 7) {
        if (prog.postureLevel >= 2 || prog.ryo < 95) return false;
        prog.ryo -= 95;
        ++prog.postureLevel;
        return true;
    }
    if (idx == 8) {
        if (prog.highestChapterIndex < 4 || prog.gourdLevel >= 2 || prog.ryo < 130) return false;
        prog.ryo -= 130;
        ++prog.gourdLevel;
        return true;
    }
    if (idx == 9) {
        if (prog.ryo < 35) return false;
        prog.ryo -= 35;
        if (outRefilled) *outRefilled = true;
        return true;
    }
    return false;
}

void ShopState::onEnter(Engine& engine) {
    selected_ = static_cast<int>(engine.progression().equippedSword);
    feedbackTimer_ = 0.0f;
    feedbackMsg_.clear();
    engine.audio().playSound("assets/audio/sfx_unsheathe.wav", 0.6f);
}

void ShopState::onExit(Engine& /*engine*/) {}

void ShopState::handleInput(Engine& engine) {
    auto& in = engine.input();
    if (in.justPressed(GameAction::Cancel) || in.justPressed(GameAction::Pause) ||
        in.justPressed(GameAction::OpenShop)) {
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
        engine.scenes().popState();
        return;
    }
    if (in.justPressed(GameAction::MenuUp)) {
        selected_ = (selected_ - 1 + kTotalShopItems) % kTotalShopItems;
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::MenuDown)) {
        selected_ = (selected_ + 1) % kTotalShopItems;
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::Confirm)) {
        auto& prog = engine.progression();
        bool wasUnlocked = (selected_ < 5) && prog.unlockedSwords[selected_];
        bool refilled = false;
        if (tryPurchaseOrEquip(selected_, prog, &refilled)) {
            if (refilled) {
                engine.scenes().addPendingRestartFlags(
                    PendingRestartFlag::SyncProgression | PendingRestartFlag::RefillSupplies |
                    PendingRestartFlag::AutoSave);
                feedbackMsg_ = "KUNAI & FOCUS REPLENISHED!";
                engine.audio().playSound("assets/audio/sfx_heal.wav");
            } else {
                engine.scenes().addPendingRestartFlags(
                    PendingRestartFlag::SyncProgression | PendingRestartFlag::AutoSave);
                if (wasUnlocked) {
                    feedbackMsg_ = "EQUIPPED " + std::string(prog.activeSword().name);
                    engine.audio().playSound("assets/audio/sfx_unsheathe.wav");
                } else {
                    feedbackMsg_ = "FORGED & EQUIPPED!";
                    engine.audio().playSound("assets/audio/sfx_parry.wav", 0.85f);
                }
            }
            feedbackCol_ = {125, 245, 195, 255};
            feedbackTimer_ = 1.6f;
        } else {
            feedbackMsg_ = "INSUFFICIENT RYO OR MAXED OUT";
            feedbackCol_ = {255, 95, 105, 255};
            feedbackTimer_ = 1.4f;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav", 0.5f);
        }
    }
}

void ShopState::update(Engine& /*engine*/, float dt) {
    if (feedbackTimer_ > 0.0f) {
        feedbackTimer_ = std::max(0.0f, feedbackTimer_ - dt);
    }
}

void ShopState::render(Engine& engine, SDL_Renderer* renderer) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 8, 7, 14, 210);
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    SDL_Rect panel{22, 16, VIRTUAL_WIDTH - 44, VIRTUAL_HEIGHT - 32};
    SDL_SetRenderDrawColor(renderer, 15, 13, 22, 242);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 205, 165, 95, 255);
    SDL_RenderDrawRect(renderer, &panel);

    auto& font = engine.font();
    const auto& prog = engine.progression();

    font.drawText(renderer, "BLACKSMITH & ARMORY", 34, 24, {255, 215, 120, 255}, 1);
    char ryoBuf[32];
    std::snprintf(ryoBuf, sizeof(ryoBuf), "RYO: %d", prog.ryo);
    font.drawText(renderer, ryoBuf, VIRTUAL_WIDTH - 34, 24, {255, 225, 110, 255}, 1, TextAlign::Right);
    SDL_SetRenderDrawColor(renderer, 85, 72, 95, 220);
    SDL_RenderDrawLine(renderer, 30, 38, VIRTUAL_WIDTH - 30, 38);

    // Left list of Swords + Upgrades
    const char* upgradeLabels[] = {
        "KUNAI POUCH (+3 MAX)",
        "WHETSTONE (+15% ATK)",
        "POSTURE CHARM (+25)",
        "FOCUS VESSEL (+1)",
        "REFILL KUNAI & FOCUS"
    };
    const int upgradeCosts[] = {75, 110, 95, 130, 35};

    int y = 44;
    for (int i = 0; i < kTotalShopItems; ++i) {
        bool sel = (i == selected_);
        if (i == 5) {
            SDL_SetRenderDrawColor(renderer, 65, 58, 82, 180);
            SDL_RenderDrawLine(renderer, 32, y + 1, 248, y + 1);
            y += 6;
        }

        std::string label;
        std::string rightTag;
        Color rowCol = sel ? Color{255, 225, 125, 255} : Color{215, 220, 232, 255};
        Color tagCol = {255, 215, 115, 255};

        if (i < 5) {
            const SwordSpec& sw = getSwordSpec(static_cast<SwordId>(i));
            label = sw.name;
            if (prog.equippedSword == sw.id) {
                rightTag = "[EQP]";
                tagCol = {125, 245, 200, 255};
            } else if (prog.unlockedSwords[i]) {
                rightTag = "OWNED";
                tagCol = {170, 205, 245, 255};
            } else {
                rightTag = std::to_string(sw.cost) + "R";
                if (prog.ryo < sw.cost) tagCol = {195, 85, 95, 255};
            }
        } else {
            int ui = i - 5;
            label = upgradeLabels[ui];
            bool maxed = (ui == 0 && prog.kunaiLevel >= 2) ||
                         (ui == 1 && prog.damageLevel >= 3) ||
                         (ui == 2 && prog.postureLevel >= 2) ||
                         (ui == 3 && prog.gourdLevel >= 2);
            if (ui == 3 && prog.highestChapterIndex < 4) {
                rightTag = "CH III";
                tagCol = {195, 85, 95, 255};
            } else if (maxed) {
                rightTag = "MAX";
                tagCol = {130, 235, 180, 255};
            } else {
                rightTag = std::to_string(upgradeCosts[ui]) + "R";
                if (prog.ryo < upgradeCosts[ui]) tagCol = {195, 85, 95, 255};
            }
        }

        if (sel) {
            SDL_SetRenderDrawColor(renderer, 45, 38, 62, 210);
            SDL_Rect hi{30, y - 2, 222, 13};
            SDL_RenderFillRect(renderer, &hi);
        }
        font.drawText(renderer, (sel ? "> " : "  ") + label, 32, y, rowCol, 1);
        font.drawText(renderer, rightTag, 248, y, tagCol, 1, TextAlign::Right);
        y += 15;
    }

    // Right Details Panel
    SDL_Rect detail{260, 44, 186, 178};
    SDL_SetRenderDrawColor(renderer, 22, 20, 34, 235);
    SDL_RenderFillRect(renderer, &detail);
    SDL_SetRenderDrawColor(renderer, 110, 95, 125, 255);
    SDL_RenderDrawRect(renderer, &detail);

    if (selected_ < 5) {
        const SwordSpec& sw = getSwordSpec(static_cast<SwordId>(selected_));
        font.drawText(renderer, sw.name, 268, 52, sw.trailColor, 1);
        font.drawText(renderer, sw.subtitle, 268, 64, {200, 195, 210, 255}, 1);

        // Blade Trail Color Preview Bar
        SDL_SetRenderDrawColor(renderer, sw.trailColor.r, sw.trailColor.g, sw.trailColor.b, 255);
        SDL_Rect bladePreview{268, 78, 170, 4};
        SDL_RenderFillRect(renderer, &bladePreview);

        char statsBuf[96];
        std::snprintf(statsBuf, sizeof(statsBuf), "Damage:   %d%%\nSpeed:    %d%%\nPosture:  %d%%\nReach:   +%d px",
                      static_cast<int>(sw.damageMul * 100),
                      static_cast<int>(sw.speedMul * 100),
                      static_cast<int>(sw.postureMul * 100),
                      static_cast<int>(sw.reachBonus));
        font.drawText(renderer, statsBuf, 268, 90, {230, 234, 244, 255}, 1);
        font.drawWrapped(renderer, sw.perk, 268, 138, 170, {255, 215, 125, 255}, 1);
    } else {
        int ui = selected_ - 5;
        font.drawText(renderer, upgradeLabels[ui], 268, 54, {255, 215, 125, 255}, 1);
        const char* desc[] = {
            "Expands your Kunai Belt by +3 blades (up to 12 max). Kunai interrupt enemy windups!",
            "Sharpens all katanas for +15% total melee damage per level.",
            "Increases your maximum Posture gauge by +25 so you can withstand fierce flurries.",
            "Unlocks +1 max Focus block (up to 5 total) for Heal & Iaijutsu. Unlocks in Chapter III.",
            "Refills all Kunai and restores Focus to at least 2 full blocks."
        };
        font.drawWrapped(renderer, desc[ui], 268, 74, 170, {225, 230, 242, 255}, 1);
    }

    char summary[128];
    std::snprintf(summary, sizeof(summary), "ATK:+%d%%  MAX KUNAI:%d\nPOSTURE:%d  FOCUS MAX:%d",
                  prog.damageLevel * 15, prog.maxKunai(),
                  static_cast<int>(prog.maxPosture()), prog.maxFocusBlocks(false));
    font.drawText(renderer, summary, 268, 186, {165, 215, 245, 255}, 1);

    if (feedbackTimer_ > 0.0f) {
        font.drawText(renderer, feedbackMsg_, VIRTUAL_WIDTH / 2, 226, feedbackCol_, 1, TextAlign::Center);
    } else {
        font.drawText(renderer, "[ENTER] Buy / Equip   [ESC / B] Close",
                      VIRTUAL_WIDTH / 2, 226, {195, 200, 218, 230}, 1, TextAlign::Center);
    }
}

} // namespace kurokiri
