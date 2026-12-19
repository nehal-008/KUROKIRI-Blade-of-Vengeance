#pragma once

#include "core/Types.hpp"
#include <SDL2/SDL.h>
#include <string>
#include <vector>

namespace kurokiri {

class BitmapFont;
class Engine;

struct GuideMoveEntry {
    CombatMoveBit bit;
    const char* label;
    const char* sourceHint;
};

/**
 * Dynamically growing Combat Guide overlay & Posture Bar infographic shared across
 * TitleState, PauseState, and GameplayState ([F1]).
 */
class CombatGuide {
public:
    /** Returns the ordered move definitions currently unlocked in progression. */
    static std::vector<GuideMoveEntry> unlockedEntries(const PlayerProgression& prog);

    /** Computes panel height in virtual pixels, growing as more moves are learnt. */
    static int panelHeightFor(const PlayerProgression& prog);

    /** Draws the visual Yellow Posture Bar infographic card at (x, y) with width w. */
    static void renderPostureInfographic(const BitmapFont& font, SDL_Renderer* renderer,
                                         int x, int y, int w);

    /** Renders the full growing Combat Guide panel centered on screen. */
    static void render(const Engine& engine, SDL_Renderer* renderer,
                       const char* closeHint = "[ESC / ENTER] Back");
};

} // namespace kurokiri
