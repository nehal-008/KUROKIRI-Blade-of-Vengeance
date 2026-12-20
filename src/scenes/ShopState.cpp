#include "scenes/ShopState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "core/ResourceManager.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include <algorithm>
#include <cstdio>

namespace kurokiri {

namespace {

constexpr int kSwordCount = 5;
constexpr int kUpgradeCount = 5;
constexpr int kTotalShopItems = kSwordCount + kUpgradeCount;
constexpr int kVisibleCards = 6;
constexpr int kCardWidth = 204;
constexpr int kCardHeight = 28;
constexpr int kCardStride = 31;
constexpr int kListX = 23;
constexpr int kListStartY = 49;

struct SwordGateRule {
    SwordId id;
    int minChapterIndex;
    const char* lockHint;
};

constexpr SwordGateRule kSwordGates[kSwordCount] = {
    {SwordId::Murasame,     0, ""},
    {SwordId::KuroganeBane, 3, "CLEAR CH. 1"},
    {SwordId::Hayabusa,     5, "CLEAR CH. 3"},
    {SwordId::KitsuneBi,    7, "CLEAR CH. 5"},
    {SwordId::TenguKiri,    9, "CLEAR CH. 7"},
};

struct FocusUpgradeSpec {
    bool unlocked = false;
    int maxLevel = 2;
    int cost = 130;
    const char* lockHint = "AWAKEN FOCUS";
    const char* description =
        "Grants +1 max Focus block (up to 5 total) for Heal & Iaijutsu.";
};

// Centralized Focus scaling & gating resolver so progression tiers can evolve in one place.
FocusUpgradeSpec resolveFocusUpgrade(const PlayerProgression& prog) {
    FocusUpgradeSpec spec;
    spec.unlocked = prog.focusUnlocked;
    spec.maxLevel = 2;
    spec.cost = 130;
    spec.lockHint = "AWAKEN FOCUS";
    spec.description = "Grants +1 max Focus block (up to 5 total) for Heal & Iaijutsu.";
    return spec;
}

void drawTintedTexture(SDL_Renderer* renderer, SDL_Texture* tex,
                       const SDL_Rect& src, const SDL_Rect& dst, bool locked) {
    if (!tex) return;
    if (locked) {
        SDL_SetTextureColorMod(tex, 18, 16, 26);
        SDL_SetTextureAlphaMod(tex, 175);
    }
    SDL_RenderCopy(renderer, tex, &src, &dst);
    if (locked) {
        SDL_SetTextureColorMod(tex, 255, 255, 255);
        SDL_SetTextureAlphaMod(tex, 255);
    }
}

void drawCardFrame(SDL_Renderer* renderer, const SDL_Rect& card, bool selected, bool locked) {
    if (selected) {
        SDL_SetRenderDrawColor(renderer, 46, 38, 64, 240);
    } else if (locked) {
        SDL_SetRenderDrawColor(renderer, 18, 15, 26, 225);
    } else {
        SDL_SetRenderDrawColor(renderer, 24, 21, 36, 235);
    }
    SDL_RenderFillRect(renderer, &card);
    if (selected) {
        SDL_SetRenderDrawColor(renderer, 225, 185, 105, 255);
    } else if (locked) {
        SDL_SetRenderDrawColor(renderer, 74, 58, 72, 220);
    } else {
        SDL_SetRenderDrawColor(renderer, 78, 68, 98, 220);
    }
    SDL_RenderDrawRect(renderer, &card);
}

void drawStatBar(SDL_Renderer* renderer, BitmapFont& font,
                 const char* label, float ratio, const char* valueText,
                 int x, int y, int width, Color fillCol) {
    font.drawText(renderer, label, x, y, {178, 184, 204, 255}, 1);
    const int barX = x + 24;
    const int barW = width - 64;
    const int barH = 6;
    SDL_Rect track{barX, y + 1, barW, barH};
    SDL_SetRenderDrawColor(renderer, 30, 26, 44, 255);
    SDL_RenderFillRect(renderer, &track);
    SDL_SetRenderDrawColor(renderer, 66, 58, 86, 255);
    SDL_RenderDrawRect(renderer, &track);

    float clamped = std::max(0.0f, std::min(1.0f, ratio));
    int fillW = static_cast<int>(clamped * static_cast<float>(barW - 2));
    if (fillW > 0) {
        SDL_Rect fill{barX + 1, y + 2, fillW, barH - 2};
        SDL_SetRenderDrawColor(renderer, fillCol.r, fillCol.g, fillCol.b, 255);
        SDL_RenderFillRect(renderer, &fill);
    }
    font.drawText(renderer, valueText, x + width, y, {235, 238, 248, 255}, 1, TextAlign::Right);
}

void drawUnlockBox(SDL_Renderer* renderer, BitmapFont& font,
                   int x, int y, int width, const std::string& lockHint) {
    SDL_Rect box{x, y, width, 22};
    SDL_SetRenderDrawColor(renderer, 46, 22, 30, 240);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 195, 85, 95, 240);
    SDL_RenderDrawRect(renderer, &box);
    font.drawText(renderer, "UNLOCK: " + lockHint, x + width / 2, y + 6,
                  {255, 165, 160, 255}, 1, TextAlign::Center);
}

void drawForgeIconCard(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* iconsTex,
                       const SDL_Rect& card, const ForgeItemView& view,
                       const PlayerProgression& prog, bool selected) {
    drawCardFrame(renderer, card, selected, !view.unlocked);

    int col = view.index - kSwordCount;
    SDL_Rect src{col * 24, 0, 24, 24};
    SDL_Rect dst{card.x + 4, card.y + 2, 24, 24};
    drawTintedTexture(renderer, iconsTex, src, dst, !view.unlocked);

    Color nameCol = !view.unlocked
                        ? Color{155, 138, 152, 255}
                        : (selected ? Color{255, 225, 130, 255} : Color{224, 228, 238, 255});
    Color tagCol{255, 215, 115, 255};
    if (!view.unlocked) {
        tagCol = {195, 98, 108, 255};
    } else if (view.maxed) {
        tagCol = {130, 235, 180, 255};
    } else if (prog.ryo < view.cost) {
        tagCol = {195, 85, 95, 255};
    }
    Color subCol = !view.unlocked ? Color{178, 124, 132, 240} : Color{165, 184, 206, 235};

    font.drawText(renderer, view.name, card.x + 33, card.y + 4, nameCol, 1);
    font.drawText(renderer, view.rightTag, card.x + card.w - 4, card.y + 4, tagCol, 1, TextAlign::Right);
    font.drawText(renderer, view.cardSublabel, card.x + 33, card.y + 16, subCol, 1);
}

void drawForgeDetail(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* iconsTex,
                     const ForgeItemView& view, const PlayerProgression& prog,
                     const SDL_Rect& detailRect) {
    SDL_SetRenderDrawColor(renderer, 20, 18, 32, 240);
    SDL_RenderFillRect(renderer, &detailRect);
    SDL_SetRenderDrawColor(renderer, 110, 95, 125, 255);
    SDL_RenderDrawRect(renderer, &detailRect);

    const int cx = detailRect.x + 8;
    const int cw = detailRect.w - 16;

    Color titleCol = !view.unlocked ? Color{190, 150, 160, 255} : Color{255, 215, 125, 255};
    Color badgeCol = !view.unlocked
                         ? Color{195, 98, 108, 255}
                         : (view.maxed ? Color{130, 235, 180, 255}
                                       : (prog.ryo >= view.cost ? Color{255, 215, 115, 255}
                                                                : Color{195, 85, 95, 255}));
    std::string badge = view.rightTag;
    if (view.unlocked && !view.maxed) {
        badge = std::to_string(view.cost) + " RYO";
    }

    font.drawText(renderer, view.name, cx, detailRect.y + 6, titleCol, 1);
    font.drawText(renderer, badge, cx + cw, detailRect.y + 6, badgeCol, 1, TextAlign::Right);
    font.drawText(renderer, view.subtitle, cx, detailRect.y + 18, {188, 184, 206, 235}, 1);

    // Preview box
    SDL_Rect preview{cx, detailRect.y + 31, cw, 52};
    SDL_SetRenderDrawColor(renderer, 11, 9, 18, 255);
    SDL_RenderFillRect(renderer, &preview);
    SDL_SetRenderDrawColor(renderer, 78, 68, 98, 255);
    SDL_RenderDrawRect(renderer, &preview);

    int col = view.index - kSwordCount;
    SDL_Rect src{col * 24, 0, 24, 24};
    SDL_Rect dst{preview.x + (preview.w - 48) / 2, preview.y + 2, 48, 48};
    drawTintedTexture(renderer, iconsTex, src, dst, !view.unlocked);
    if (!view.unlocked) {
        font.drawText(renderer, "?", preview.x + preview.w / 2, preview.y + 18,
                      {225, 165, 175, 240}, 2, TextAlign::Center);
    }

    // Attributes body
    if (!view.unlocked) {
        font.drawText(renderer, "EFFECT:  ???", cx, detailRect.y + 93, {178, 162, 174, 255}, 1);
        font.drawText(renderer, "LEVEL:   ???", cx, detailRect.y + 105, {178, 162, 174, 255}, 1);
        font.drawText(renderer, "COST:    ???", cx, detailRect.y + 117, {178, 162, 174, 255}, 1);
        drawUnlockBox(renderer, font, cx, detailRect.y + 137, cw, view.lockHint);
    } else {
        if (view.maxLevel > 0) {
            font.drawText(renderer, "LEVEL", cx, detailRect.y + 91, {178, 184, 204, 255}, 1);
            int pipX = cx + 38;
            for (int lv = 0; lv < view.maxLevel; ++lv) {
                SDL_Rect pip{pipX + lv * 14, detailRect.y + 92, 10, 6};
                if (lv < view.level) {
                    SDL_SetRenderDrawColor(renderer, 125, 240, 190, 255);
                } else {
                    SDL_SetRenderDrawColor(renderer, 42, 38, 58, 255);
                }
                SDL_RenderFillRect(renderer, &pip);
                SDL_SetRenderDrawColor(renderer, 105, 98, 128, 255);
                SDL_RenderDrawRect(renderer, &pip);
            }
            char lvBuf[16];
            std::snprintf(lvBuf, sizeof(lvBuf), "%d/%d", view.level, view.maxLevel);
            font.drawText(renderer, lvBuf, cx + cw, detailRect.y + 91, {210, 224, 245, 255}, 1, TextAlign::Right);
        } else {
            font.drawText(renderer, "SERVICE", cx, detailRect.y + 91, {178, 184, 204, 255}, 1);
            font.drawText(renderer, "CONSUMABLE", cx + cw, detailRect.y + 91, {165, 225, 245, 255}, 1, TextAlign::Right);
        }

        std::string statusLine = view.maxed
                                     ? "STATUS: MAXED"
                                     : ("COST: " + std::to_string(view.cost) + " RYO");
        Color statusCol = view.maxed
                              ? Color{130, 235, 180, 255}
                              : (prog.ryo >= view.cost ? Color{255, 220, 125, 255} : Color{235, 105, 115, 255});
        font.drawText(renderer, statusLine, cx, detailRect.y + 103, statusCol, 1);

        char curBuf[32] = "";
        if (view.index == 5) {
            std::snprintf(curBuf, sizeof(curBuf), "MAX: %d", prog.maxKunai());
        } else if (view.index == 6) {
            std::snprintf(curBuf, sizeof(curBuf), "NOW: +%d%%", prog.damageLevel * 15);
        } else if (view.index == 7) {
            std::snprintf(curBuf, sizeof(curBuf), "PST: %d", static_cast<int>(prog.maxPosture()));
        } else if (view.index == 8) {
            std::snprintf(curBuf, sizeof(curBuf), "MAX: %d", prog.maxFocusBlocks(false));
        }
        if (curBuf[0] != '\0') {
            font.drawText(renderer, curBuf, cx + cw, detailRect.y + 103, {165, 215, 245, 255}, 1, TextAlign::Right);
        }

        font.drawWrapped(renderer, view.description, cx, detailRect.y + 117, cw, {226, 230, 242, 255}, 1);
    }

    // Build footer
    SDL_SetRenderDrawColor(renderer, 65, 58, 84, 220);
    SDL_RenderDrawLine(renderer, cx, detailRect.y + 168, cx + cw, detailRect.y + 168);
    ShopState::drawBuildFooter(renderer, font, prog, cx, detailRect.y + 172, cw);
}

} // namespace

int ShopState::swordCount() {
    return kSwordCount;
}

int ShopState::itemCount() {
    return kTotalShopItems;
}

ForgeItemView ShopState::resolveItem(int itemIndex, const PlayerProgression& prog) {
    ForgeItemView v;
    v.index = itemIndex;
    if (itemIndex < 0 || itemIndex >= kTotalShopItems) {
        return v;
    }

    if (itemIndex < kSwordCount) {
        v.isSword = true;
        const SwordGateRule& gate = kSwordGates[itemIndex];
        const SwordSpec& sw = getSwordSpec(gate.id);
        v.owned = prog.unlockedSwords[itemIndex];
        v.unlocked = v.owned || (prog.highestChapterIndex >= gate.minChapterIndex);
        v.equipped = (prog.equippedSword == gate.id);
        v.cost = sw.cost;

        if (!v.unlocked) {
            v.name = "???";
            v.subtitle = "LOCKED BLADE";
            v.rightTag = "LOCKED";
            v.cardSublabel = gate.lockHint;
            v.lockHint = gate.lockHint;
        } else {
            v.name = sw.name;
            v.subtitle = sw.subtitle;
            v.description = sw.perk;
            if (v.equipped) {
                v.rightTag = "[EQP]";
                v.cardSublabel = "EQUIPPED";
            } else if (v.owned) {
                v.rightTag = "OWNED";
                v.cardSublabel = "EQUIP";
            } else {
                v.rightTag = std::to_string(sw.cost) + "R";
                v.cardSublabel = "FORGE";
            }
        }
        return v;
    }

    // Forge upgrades & shrine supply refill
    if (itemIndex == 5) {
        v.unlocked = prog.hasMove(CombatMoveBit::KunaiThrow);
        v.level = prog.kunaiLevel;
        v.maxLevel = 2;
        v.cost = 75;
        v.maxed = (v.level >= v.maxLevel);
        v.lockHint = "LEARN KUNAI";
        if (!v.unlocked) {
            v.name = "???";
            v.subtitle = "LOCKED UPGRADE";
            v.rightTag = "LOCKED";
            v.cardSublabel = v.lockHint;
        } else {
            v.name = "KUNAI POUCH";
            v.subtitle = "BELT UPGRADE";
            v.rightTag = v.maxed ? "MAX" : (std::to_string(v.cost) + "R");
            v.cardSublabel = v.maxed
                                 ? "MAXED"
                                 : ("LV " + std::to_string(v.level) + "/" + std::to_string(v.maxLevel) + "  +3 MAX");
            v.description =
                "Expands your Kunai Belt by +3 blades (up to 12 max). Kunai interrupt enemy windups!";
        }
        return v;
    }

    if (itemIndex == 6) {
        v.unlocked = true;
        v.level = prog.damageLevel;
        v.maxLevel = 3;
        v.cost = 110;
        v.maxed = (v.level >= v.maxLevel);
        v.name = "WHETSTONE";
        v.subtitle = "BLADE UPGRADE";
        v.rightTag = v.maxed ? "MAX" : (std::to_string(v.cost) + "R");
        v.cardSublabel = v.maxed
                             ? "MAXED"
                             : ("LV " + std::to_string(v.level) + "/" + std::to_string(v.maxLevel) + "  +15% ATK");
        v.description = "Sharpens all katanas for +15% total melee damage per level.";
        return v;
    }

    if (itemIndex == 7) {
        v.unlocked = true;
        v.level = prog.postureLevel;
        v.maxLevel = 2;
        v.cost = 95;
        v.maxed = (v.level >= v.maxLevel);
        v.name = "POSTURE CHARM";
        v.subtitle = "GUARD UPGRADE";
        v.rightTag = v.maxed ? "MAX" : (std::to_string(v.cost) + "R");
        v.cardSublabel = v.maxed
                             ? "MAXED"
                             : ("LV " + std::to_string(v.level) + "/" + std::to_string(v.maxLevel) + "  +25 PST");
        v.description = "Increases your maximum Posture gauge by +25 so you can withstand fierce flurries.";
        return v;
    }

    if (itemIndex == 8) {
        FocusUpgradeSpec focusSpec = resolveFocusUpgrade(prog);
        v.unlocked = focusSpec.unlocked;
        v.level = prog.gourdLevel;
        v.maxLevel = focusSpec.maxLevel;
        v.cost = focusSpec.cost;
        v.maxed = (v.level >= v.maxLevel);
        v.lockHint = focusSpec.lockHint;
        if (!v.unlocked) {
            v.name = "???";
            v.subtitle = "LOCKED UPGRADE";
            v.rightTag = "LOCKED";
            v.cardSublabel = v.lockHint;
        } else {
            v.name = "FOCUS VESSEL";
            v.subtitle = "SPIRIT UPGRADE";
            v.rightTag = v.maxed ? "MAX" : (std::to_string(v.cost) + "R");
            v.cardSublabel = v.maxed
                                 ? "MAXED"
                                 : ("LV " + std::to_string(v.level) + "/" + std::to_string(v.maxLevel) + "  +1 FOCUS");
            v.description = focusSpec.description;
        }
        return v;
    }

    // itemIndex == 9: Supply Refill
    bool hasKunai = prog.hasMove(CombatMoveBit::KunaiThrow);
    bool hasFocus = prog.focusUnlocked;
    v.unlocked = hasKunai || hasFocus;
    v.cost = 35;
    v.lockHint = "LEARN KUNAI OR FOCUS";
    if (!v.unlocked) {
        v.name = "???";
        v.subtitle = "LOCKED SERVICE";
        v.rightTag = "LOCKED";
        v.cardSublabel = v.lockHint;
    } else {
        v.name = "SUPPLY REFILL";
        v.subtitle = "SHRINE SERVICE";
        v.rightTag = std::to_string(v.cost) + "R";
        if (hasKunai && hasFocus) {
            v.cardSublabel = "KUNAI & FOCUS";
            v.description = "Refills all Kunai and restores Focus to at least 2 full blocks.";
        } else if (hasKunai) {
            v.cardSublabel = "REFILL KUNAI";
            v.description = "Refills all throwing Kunai to your current belt maximum.";
        } else {
            v.cardSublabel = "REFILL FOCUS";
            v.description = "Restores your Focus gauge to at least 2 full blocks.";
        }
    }
    return v;
}

bool ShopState::equipOwnedSword(int swordIndex, PlayerProgression& prog) {
    if (swordIndex < 0 || swordIndex >= kSwordCount) return false;
    if (!prog.unlockedSwords[swordIndex]) return false;
    prog.equippedSword = static_cast<SwordId>(swordIndex);
    return true;
}

bool ShopState::tryPurchaseOrEquip(int itemIndex, PlayerProgression& prog, bool* outRefilled) {
    if (outRefilled) *outRefilled = false;
    if (itemIndex < 0 || itemIndex >= kTotalShopItems) return false;

    ForgeItemView view = resolveItem(itemIndex, prog);
    if (!view.unlocked) return false;

    if (view.isSword) {
        SwordId sid = static_cast<SwordId>(itemIndex);
        if (view.owned) {
            prog.equippedSword = sid;
            return true;
        }
        if (prog.ryo >= view.cost) {
            prog.ryo -= view.cost;
            prog.unlockedSwords[itemIndex] = true;
            prog.equippedSword = sid;
            return true;
        }
        return false;
    }

    if (itemIndex == 9) {
        if (prog.ryo < view.cost) return false;
        prog.ryo -= view.cost;
        if (outRefilled) *outRefilled = true;
        return true;
    }

    if (view.maxed || prog.ryo < view.cost) return false;

    if (itemIndex == 5) {
        prog.ryo -= view.cost;
        ++prog.kunaiLevel;
        return true;
    }
    if (itemIndex == 6) {
        prog.ryo -= view.cost;
        ++prog.damageLevel;
        return true;
    }
    if (itemIndex == 7) {
        prog.ryo -= view.cost;
        ++prog.postureLevel;
        return true;
    }
    if (itemIndex == 8) {
        prog.ryo -= view.cost;
        ++prog.gourdLevel;
        return true;
    }
    return false;
}

void ShopState::drawBuildFooter(SDL_Renderer* renderer, BitmapFont& font,
                                const PlayerProgression& prog, int x, int y, int width) {
    char atkBuf[24];
    char pstBuf[24];
    char kunaiBuf[24];
    char focusBuf[24];
    std::snprintf(atkBuf, sizeof(atkBuf), "ATK:+%d%%", prog.damageLevel * 15);
    std::snprintf(pstBuf, sizeof(pstBuf), "PST:%d", static_cast<int>(prog.maxPosture()));
    if (prog.hasMove(CombatMoveBit::KunaiThrow)) {
        std::snprintf(kunaiBuf, sizeof(kunaiBuf), "KUNAI:%d", prog.maxKunai());
    } else {
        std::snprintf(kunaiBuf, sizeof(kunaiBuf), "KUNAI:???");
    }
    if (prog.focusUnlocked) {
        std::snprintf(focusBuf, sizeof(focusBuf), "FOCUS:%d", prog.maxFocusBlocks(false));
    } else {
        std::snprintf(focusBuf, sizeof(focusBuf), "FOCUS:???");
    }

    const Color c{165, 215, 245, 255};
    font.drawText(renderer, atkBuf, x, y, c, 1);
    font.drawText(renderer, pstBuf, x + width, y, c, 1, TextAlign::Right);
    font.drawText(renderer, kunaiBuf, x, y + 10, c, 1);
    font.drawText(renderer, focusBuf, x + width, y + 10, c, 1, TextAlign::Right);
}

void ShopState::drawBladeCard(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* swordsTex,
                              const SDL_Rect& card, const ForgeItemView& view,
                              const PlayerProgression& prog, bool selected, bool armoryMode) {
    drawCardFrame(renderer, card, selected, !view.unlocked);

    SDL_Rect src{0, view.index * 20, 80, 20};
    SDL_Rect dst{card.x + 4, card.y + 6, 60, 15};
    drawTintedTexture(renderer, swordsTex, src, dst, !view.unlocked);

    Color nameCol = !view.unlocked
                        ? Color{155, 138, 152, 255}
                        : (selected ? Color{255, 225, 130, 255} : Color{224, 228, 238, 255});
    Color tagCol{255, 215, 115, 255};
    if (!view.unlocked) {
        tagCol = {195, 98, 108, 255};
    } else if (view.equipped) {
        tagCol = {125, 245, 200, 255};
    } else if (view.owned) {
        tagCol = {170, 205, 245, 255};
    } else if (prog.ryo < view.cost) {
        tagCol = {195, 85, 95, 255};
    }

    std::string sublabel = view.cardSublabel;
    if (armoryMode && view.unlocked && !view.owned) {
        sublabel = "AT SHRINE";
    }
    Color subCol = !view.unlocked
                       ? Color{178, 124, 132, 240}
                       : (view.equipped ? Color{125, 235, 190, 235}
                                        : (view.owned ? Color{165, 200, 240, 235} : Color{206, 178, 132, 235}));

    font.drawText(renderer, view.name, card.x + 69, card.y + 4, nameCol, 1);
    font.drawText(renderer, view.rightTag, card.x + card.w - 4, card.y + 4, tagCol, 1, TextAlign::Right);
    font.drawText(renderer, sublabel, card.x + 69, card.y + 16, subCol, 1);
}

void ShopState::drawBladeDetail(SDL_Renderer* renderer, BitmapFont& font, SDL_Texture* swordsTex,
                                const ForgeItemView& view, const PlayerProgression& prog,
                                const SDL_Rect& detailRect, bool armoryMode) {
    SDL_SetRenderDrawColor(renderer, 20, 18, 32, 240);
    SDL_RenderFillRect(renderer, &detailRect);
    SDL_SetRenderDrawColor(renderer, 110, 95, 125, 255);
    SDL_RenderDrawRect(renderer, &detailRect);

    const int cx = detailRect.x + 8;
    const int cw = detailRect.w - 16;

    const SwordSpec& sw = getSwordSpec(static_cast<SwordId>(view.index));
    Color titleCol = !view.unlocked ? Color{190, 150, 160, 255} : sw.trailColor;
    std::string badge = view.rightTag;
    Color badgeCol{255, 215, 115, 255};
    if (!view.unlocked) {
        badgeCol = {195, 98, 108, 255};
    } else if (view.equipped) {
        badgeCol = {125, 245, 200, 255};
    } else if (view.owned) {
        badgeCol = {170, 205, 245, 255};
    } else {
        badge = std::to_string(view.cost) + " RYO";
        if (armoryMode || prog.ryo < view.cost) {
            badgeCol = {215, 145, 125, 255};
        }
    }

    font.drawText(renderer, view.name, cx, detailRect.y + 6, titleCol, 1);
    font.drawText(renderer, badge, cx + cw, detailRect.y + 6, badgeCol, 1, TextAlign::Right);
    font.drawText(renderer, view.subtitle, cx, detailRect.y + 18, {188, 184, 206, 235}, 1);

    // Preview box
    SDL_Rect preview{cx, detailRect.y + 31, cw, 52};
    SDL_SetRenderDrawColor(renderer, 11, 9, 18, 255);
    SDL_RenderFillRect(renderer, &preview);
    SDL_SetRenderDrawColor(renderer, 78, 68, 98, 255);
    SDL_RenderDrawRect(renderer, &preview);

    SDL_Rect src{0, view.index * 20, 80, 20};
    SDL_Rect dst{preview.x + (preview.w - 160) / 2, preview.y + 6, 160, 40};
    drawTintedTexture(renderer, swordsTex, src, dst, !view.unlocked);
    if (!view.unlocked) {
        font.drawText(renderer, "?", preview.x + preview.w / 2, preview.y + 18,
                      {225, 165, 175, 240}, 2, TextAlign::Center);
    }

    // Attributes body
    if (!view.unlocked) {
        font.drawText(renderer, "DAMAGE:  ???", cx, detailRect.y + 90, {178, 162, 174, 255}, 1);
        font.drawText(renderer, "SPEED:   ???", cx, detailRect.y + 101, {178, 162, 174, 255}, 1);
        font.drawText(renderer, "POSTURE: ???", cx, detailRect.y + 112, {178, 162, 174, 255}, 1);
        font.drawText(renderer, "REACH:   ???", cx, detailRect.y + 123, {178, 162, 174, 255}, 1);
        drawUnlockBox(renderer, font, cx, detailRect.y + 137, cw, view.lockHint);
    } else {
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(sw.damageMul * 100.0f));
        drawStatBar(renderer, font, "DMG", sw.damageMul / 1.5f, buf,
                    cx, detailRect.y + 90, cw, {245, 120, 105, 255});

        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(sw.speedMul * 100.0f));
        drawStatBar(renderer, font, "SPD", sw.speedMul / 1.5f, buf,
                    cx, detailRect.y + 101, cw, {115, 225, 245, 255});

        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(sw.postureMul * 100.0f));
        drawStatBar(renderer, font, "PST", sw.postureMul / 1.5f, buf,
                    cx, detailRect.y + 112, cw, {245, 200, 105, 255});

        std::snprintf(buf, sizeof(buf), "+%dpx", static_cast<int>(sw.reachBonus));
        drawStatBar(renderer, font, "RCH", sw.reachBonus / 16.0f, buf,
                    cx, detailRect.y + 123, cw, {175, 145, 255, 255});

        font.drawWrapped(renderer, view.description, cx, detailRect.y + 137, cw, {255, 215, 125, 255}, 1);
    }

    // Build footer
    SDL_SetRenderDrawColor(renderer, 65, 58, 84, 220);
    SDL_RenderDrawLine(renderer, cx, detailRect.y + 168, cx + cw, detailRect.y + 168);
    drawBuildFooter(renderer, font, prog, cx, detailRect.y + 172, cw);
}

void ShopState::ensureScrollVisible() {
    if (selected_ < scrollTop_) {
        scrollTop_ = selected_;
    } else if (selected_ >= scrollTop_ + kVisibleCards) {
        scrollTop_ = selected_ - kVisibleCards + 1;
    }
    int maxScroll = std::max(0, kTotalShopItems - kVisibleCards);
    scrollTop_ = std::max(0, std::min(scrollTop_, maxScroll));
}

void ShopState::onEnter(Engine& engine) {
    selected_ = static_cast<int>(engine.progression().equippedSword);
    scrollTop_ = 0;
    ensureScrollVisible();
    feedbackTimer_ = 0.0f;
    feedbackMsg_.clear();
    if (auto tex = engine.resources().loadTexture("assets/sprites/swords_ui.png")) {
        swordsTex_ = tex.get();
    } else {
        swordsTex_ = nullptr;
    }
    if (auto tex = engine.resources().loadTexture("assets/sprites/shop_icons.png")) {
        iconsTex_ = tex.get();
    } else {
        iconsTex_ = nullptr;
    }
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
        ensureScrollVisible();
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::MenuDown)) {
        selected_ = (selected_ + 1) % kTotalShopItems;
        ensureScrollVisible();
        engine.audio().playSound("assets/audio/sfx_ui_move.wav");
    }
    if (in.justPressed(GameAction::Confirm)) {
        auto& prog = engine.progression();
        ForgeItemView view = resolveItem(selected_, prog);

        if (!view.unlocked) {
            feedbackMsg_ = "LOCKED: " + view.lockHint;
            feedbackCol_ = {235, 115, 120, 255};
            feedbackTimer_ = 1.6f;
            engine.audio().playSound("assets/audio/sfx_block.wav", 0.7f);
            return;
        }
        if (view.maxed) {
            feedbackMsg_ = "ALREADY MAXED OUT";
            feedbackCol_ = {215, 200, 145, 255};
            feedbackTimer_ = 1.4f;
            engine.audio().playSound("assets/audio/sfx_block.wav", 0.6f);
            return;
        }

        bool wasOwned = view.isSword && view.owned;
        bool refilled = false;
        if (tryPurchaseOrEquip(selected_, prog, &refilled)) {
            if (refilled) {
                engine.scenes().addPendingRestartFlags(
                    PendingRestartFlag::SyncProgression | PendingRestartFlag::RefillSupplies |
                    PendingRestartFlag::AutoSave);
                bool hasKunai = prog.hasMove(CombatMoveBit::KunaiThrow);
                bool hasFocus = prog.focusUnlocked;
                if (hasKunai && hasFocus) {
                    feedbackMsg_ = "KUNAI & FOCUS REPLENISHED!";
                } else if (hasKunai) {
                    feedbackMsg_ = "KUNAI REPLENISHED!";
                } else {
                    feedbackMsg_ = "FOCUS REPLENISHED!";
                }
                engine.audio().playSound("assets/audio/sfx_heal.wav");
            } else {
                engine.scenes().addPendingRestartFlags(
                    PendingRestartFlag::SyncProgression | PendingRestartFlag::AutoSave);
                if (wasOwned) {
                    feedbackMsg_ = "EQUIPPED " + std::string(prog.activeSword().name);
                    engine.audio().playSound("assets/audio/sfx_unsheathe.wav");
                } else if (view.isSword) {
                    feedbackMsg_ = "FORGED & EQUIPPED " + std::string(prog.activeSword().name) + "!";
                    engine.audio().playSound("assets/audio/sfx_parry.wav", 0.85f);
                } else {
                    feedbackMsg_ = "FORGED " + view.name + "!";
                    engine.audio().playSound("assets/audio/sfx_parry.wav", 0.85f);
                }
            }
            feedbackCol_ = {125, 245, 195, 255};
            feedbackTimer_ = 1.6f;
        } else {
            feedbackMsg_ = "INSUFFICIENT RYO (" + std::to_string(view.cost) + "R NEEDED)";
            feedbackCol_ = {255, 95, 105, 255};
            feedbackTimer_ = 1.4f;
            engine.audio().playSound("assets/audio/sfx_block.wav", 0.7f);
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
    SDL_SetRenderDrawColor(renderer, 8, 7, 14, 215);
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    SDL_Rect panel{14, 10, 452, 250};
    SDL_SetRenderDrawColor(renderer, 15, 13, 22, 245);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 205, 165, 95, 255);
    SDL_RenderDrawRect(renderer, &panel);

    auto& font = engine.font();
    const auto& prog = engine.progression();

    // Header
    SDL_Rect anvilSrc{5 * 24, 0, 24, 24};
    SDL_Rect anvilDst{22, 14, 24, 24};
    drawTintedTexture(renderer, iconsTex_, anvilSrc, anvilDst, false);
    font.drawText(renderer, "SHRINE FORGE", 52, 21, {255, 215, 120, 255}, 1);
    char ryoBuf[32];
    std::snprintf(ryoBuf, sizeof(ryoBuf), "RYO: %d", prog.ryo);
    font.drawText(renderer, ryoBuf, 456, 21, {255, 225, 110, 255}, 1, TextAlign::Right);
    SDL_SetRenderDrawColor(renderer, 85, 72, 95, 220);
    SDL_RenderDrawLine(renderer, 20, 41, 460, 41);

    // Left pane (scrollable item cards)
    SDL_Rect leftPane{20, 45, 210, 193};
    SDL_SetRenderDrawColor(renderer, 12, 10, 20, 235);
    SDL_RenderFillRect(renderer, &leftPane);
    SDL_SetRenderDrawColor(renderer, 74, 64, 92, 220);
    SDL_RenderDrawRect(renderer, &leftPane);

    int endIdx = std::min(kTotalShopItems, scrollTop_ + kVisibleCards);
    for (int i = scrollTop_; i < endIdx; ++i) {
        int slot = i - scrollTop_;
        SDL_Rect card{kListX, kListStartY + slot * kCardStride, kCardWidth, kCardHeight};
        ForgeItemView view = resolveItem(i, prog);
        bool sel = (i == selected_);
        if (view.isSword) {
            drawBladeCard(renderer, font, swordsTex_, card, view, prog, sel, false);
        } else {
            drawForgeIconCard(renderer, font, iconsTex_, card, view, prog, sel);
        }
    }

    if (scrollTop_ > 0) {
        font.drawText(renderer, "^", leftPane.x + leftPane.w / 2, leftPane.y - 1,
                      {215, 190, 130, 230}, 1, TextAlign::Center);
    }
    if (endIdx < kTotalShopItems) {
        font.drawText(renderer, "v", leftPane.x + leftPane.w / 2, leftPane.y + leftPane.h - 8,
                      {215, 190, 130, 230}, 1, TextAlign::Center);
    }

    // Right inspection pane
    SDL_Rect detail{236, 45, 224, 193};
    ForgeItemView selView = resolveItem(selected_, prog);
    if (selView.isSword) {
        drawBladeDetail(renderer, font, swordsTex_, selView, prog, detail, false);
    } else {
        drawForgeDetail(renderer, font, iconsTex_, selView, prog, detail);
    }

    // Bottom feedback / action bar
    if (feedbackTimer_ > 0.0f) {
        font.drawText(renderer, feedbackMsg_, VIRTUAL_WIDTH / 2, 244, feedbackCol_, 1, TextAlign::Center);
    } else {
        std::string prompt;
        if (!selView.unlocked) {
            prompt = "[LOCKED] " + selView.lockHint + "   [ESC/B] Close";
        } else if (selView.isSword && selView.equipped) {
            prompt = "[EQUIPPED]   [ESC/B] Close";
        } else if (selView.isSword && selView.owned) {
            prompt = "[ENTER] Equip   [ESC/B] Close";
        } else if (selView.isSword) {
            prompt = "[ENTER] Buy & Equip   [ESC/B] Close";
        } else if (selView.maxed) {
            prompt = "[MAXED OUT]   [ESC/B] Close";
        } else if (selView.index == 9) {
            prompt = "[ENTER] Refill   [ESC/B] Close";
        } else {
            prompt = "[ENTER] Forge   [ESC/B] Close";
        }
        font.drawText(renderer, prompt, VIRTUAL_WIDTH / 2, 244, {195, 200, 218, 230}, 1, TextAlign::Center);
    }
}

} // namespace kurokiri
