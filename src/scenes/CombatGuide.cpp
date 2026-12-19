#include "scenes/CombatGuide.hpp"

#include "core/Engine.hpp"
#include "graphics/BitmapFont.hpp"
#include <array>
#include <cstdio>

namespace kurokiri {

namespace {

constexpr std::array<GuideMoveEntry, 8> kAllMoveEntries = {{
    {CombatMoveBit::LightSlash,
     "Light Slash:      J / Z / LMB  (Quick starter cut)",
     "Prologue"},
    {CombatMoveBit::TripleCombo,
     "Triple Combo:     J -> J -> J  (3-slash finisher)",
     "Hermit Dojo"},
    {CombatMoveBit::HeavyBreak,
     "Heavy Break:      K / X        (Shatters enemy Guard)",
     "Hermit Dojo"},
    {CombatMoveBit::ParryRiposte,
     "Parry & Execute:  L (Gold) -> J Riposte -> F Execute",
     "Hermit Dojo"},
    {CombatMoveBit::KunaiThrow,
     "Aimed Kunai:      Q / U / MMB  (Hits rooftops/interrupts)",
     "Chapter I"},
    {CombatMoveBit::IaijutsuDash,
     "Iaijutsu Draw:    E / I        (2 Focus: dash-cut)",
     "Chapter II"},
    {CombatMoveBit::DodgeDash,
     "Shadow Dodge:     Shift / V    (Invincibility frames)",
     "Chapter III"},
    {CombatMoveBit::UnblockableEvade,
     "Red Evade/Plunge: Shift (Red Glint) | Air + K (Slam)",
     "Chapter IV"}
}};

constexpr int kInfographicHeight = 64;

} // namespace

std::vector<GuideMoveEntry> CombatGuide::unlockedEntries(const PlayerProgression& prog) {
    std::vector<GuideMoveEntry> out;
    for (const auto& e : kAllMoveEntries) {
        if (prog.hasMove(e.bit)) {
            out.push_back(e);
        }
    }
    return out;
}

int CombatGuide::panelHeightFor(const PlayerProgression& prog) {
    int count = prog.learnedMoveCount();
    int movesBlockH = (count == 0) ? 10 : (count * 12);
    return 66 + movesBlockH + kInfographicHeight;
}

void CombatGuide::renderPostureInfographic(const BitmapFont& font, SDL_Renderer* renderer,
                                           int x, int y, int w) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    SDL_Rect box{x, y, w, kInfographicHeight};
    SDL_SetRenderDrawColor(renderer, 18, 15, 28, 240);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 240, 190, 65, 255);
    SDL_RenderDrawRect(renderer, &box);

    font.drawText(renderer, "INFOGRAPHIC: YELLOW BAR = ENEMY POSTURE",
                  x + w / 2, y + 5, {255, 215, 85, 255}, 1, TextAlign::Center);

    // Left diagram: enemy mini-bars showing Red (HP) + filling Yellow (Posture)
    int dx = x + 12;
    int dy = y + 20;
    SDL_Rect miniBg{dx, dy, 68, 14};
    SDL_SetRenderDrawColor(renderer, 10, 8, 14, 255);
    SDL_RenderFillRect(renderer, &miniBg);
    SDL_SetRenderDrawColor(renderer, 130, 120, 145, 255);
    SDL_RenderDrawRect(renderer, &miniBg);
    SDL_Rect hpBar{dx + 2, dy + 2, 50, 4};
    SDL_SetRenderDrawColor(renderer, 205, 40, 56, 255);
    SDL_RenderFillRect(renderer, &hpBar);
    SDL_Rect postPart{dx + 2, dy + 8, 44, 4};
    SDL_SetRenderDrawColor(renderer, 255, 205, 75, 255);
    SDL_RenderFillRect(renderer, &postPart);

    font.drawText(renderer, "RED=HP GOLD=POSTURE", dx, dy + 17, {225, 222, 210, 240}, 1);

    // Arrow to right diagram: FULL YELLOW -> STAGGERED -> [F] EXECUTE!
    int arrowX = x + w / 2 - 10;
    font.drawText(renderer, "-->", arrowX, dy + 3, {255, 215, 110, 255}, 1);

    int rx = arrowX + 26;
    SDL_Rect fullBg{rx, dy, 68, 14};
    SDL_SetRenderDrawColor(renderer, 28, 12, 16, 255);
    SDL_RenderFillRect(renderer, &fullBg);
    SDL_SetRenderDrawColor(renderer, 255, 95, 105, 255);
    SDL_RenderDrawRect(renderer, &fullBg);
    SDL_Rect fullPost{rx + 2, dy + 8, 64, 4};
    SDL_SetRenderDrawColor(renderer, 255, 230, 95, 255);
    SDL_RenderFillRect(renderer, &fullPost);
    font.drawText(renderer, "FULL->[F] EXECUTE!", rx, dy + 17, {255, 105, 115, 255}, 1);

    // Concise bottom legend
    font.drawText(renderer, "Parry[L] Heavy[K] Kunai[Q] Iaijutsu[E] -> Full -> [F]",
                  x + w / 2, y + 49, {195, 225, 245, 255}, 1, TextAlign::Center);
}

void CombatGuide::render(const Engine& engine, SDL_Renderer* renderer, const char* closeHint) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    const auto& prog = engine.progression();
    auto unlocked = unlockedEntries(prog);
    int panelW = 396;
    int panelH = panelHeightFor(prog);
    int panelX = (VIRTUAL_WIDTH - panelW) / 2;
    int panelY = std::max(10, (VIRTUAL_HEIGHT - panelH) / 2);

    SDL_Rect panel{panelX, panelY, panelW, panelH};
    SDL_SetRenderDrawColor(renderer, 12, 11, 20, 240);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 205, 175, 100, 255);
    SDL_RenderDrawRect(renderer, &panel);

    const auto& font = engine.font();
    char header[64];
    std::snprintf(header, sizeof(header), "SAMURAI SCROLL (%d/%d MOVES LEARNT)",
                  static_cast<int>(unlocked.size()), static_cast<int>(kAllMoveEntries.size()));
    font.drawText(renderer, header, VIRTUAL_WIDTH / 2, panelY + 8, {255, 215, 120, 255}, 1, TextAlign::Center);

    font.drawText(renderer, "Basics: A/D Move | W Jump | H Heal (1 Focus) | B Shop",
                  panelX + 12, panelY + 22, {185, 200, 225, 255}, 1);

    SDL_SetRenderDrawColor(renderer, 145, 55, 65, 210);
    SDL_RenderDrawLine(renderer, panelX + 12, panelY + 34, panelX + panelW - 12, panelY + 34);

    int y = panelY + 39;
    if (unlocked.empty()) {
        font.drawText(renderer, "* Play Prologue & Chapters to expand your Scroll!",
                      panelX + 14, y, {215, 210, 195, 235}, 1);
        y += 10;
    } else {
        for (const auto& entry : unlocked) {
            font.drawText(renderer, entry.label, panelX + 14, y, {235, 238, 248, 255}, 1);
            y += 12;
        }
    }

    renderPostureInfographic(font, renderer, panelX + 10, y + 4, panelW - 20);

    font.drawText(renderer, closeHint, VIRTUAL_WIDTH / 2, panelY + panelH - 15,
                  {210, 180, 110, 255}, 1, TextAlign::Center);
}

} // namespace kurokiri
