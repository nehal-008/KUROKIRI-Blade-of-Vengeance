#pragma once

#include <SDL2/SDL.h>

namespace kurokiri {

class Engine;

/**
 * Shared inline Audio & Video settings panel reusable across TitleState and PauseState.
 */
class SettingsMenu {
public:
    static constexpr int kOptionCount = 8;

    void reset() { selected_ = 0; }
    int selectedIndex() const { return selected_; }

    /**
     * Handles navigation and live adjustment of Audio/Video settings.
     * Returns true when the user requests to close the settings panel.
     */
    bool handleInput(Engine& engine);

    /** Renders the shared Audio & Video configuration panel into the active frame. */
    void render(Engine& engine, SDL_Renderer* renderer) const;

private:
    int selected_ = 0;
};

} // namespace kurokiri
