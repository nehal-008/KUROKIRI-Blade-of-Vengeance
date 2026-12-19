#pragma once

#include "core/Types.hpp"
#include <SDL2/SDL.h>
#include <array>
#include <string>
#include <vector>

namespace kurokiri {

class InputManager {
public:
    InputManager();

    void beginFrame();
    void processEvent(const SDL_Event& event);
    void update(float dt);

    bool isDown(GameAction action) const;
    bool justPressed(GameAction action) const;
    bool justReleased(GameAction action) const;

    // Input buffer for responsive combo chaining & parry buffering
    bool consumeBuffered(GameAction action);
    bool hasBuffered(GameAction action) const;
    void clearBuffers();

    // Synthesize action state for tests or scripted cutscenes
    void setVirtualAction(GameAction action, bool down);

    // Restrict accepted gameplay inputs during guided slow-mo prompts
    void setActionFilter(bool enabled, GameAction allowed1 = GameAction::Count,
                         GameAction allowed2 = GameAction::Count);
    bool isActionAllowed(GameAction action) const;
    bool anyFilteredActionJustPressed() const;

    // Text-entry capture for player name prompt (preserves '\b' backspace in event order)
    void beginTextInput();
    void endTextInput();
    bool isTextInputActive() const { return textInputActive_; }
    std::string consumeTextInput();
    bool consumeTextSubmit();
    bool consumeTextCancel();

private:
    static constexpr std::size_t kActionCount = static_cast<std::size_t>(GameAction::Count);

    void bind(GameAction action, SDL_Scancode scancode);
    void recomputeFromKeyboard();

    std::array<std::vector<SDL_Scancode>, kActionCount> bindings_;
    std::array<bool, kActionCount> current_{};
    std::array<bool, kActionCount> previous_{};
    std::array<bool, kActionCount> virtualState_{};
    std::array<bool, kActionCount> latchedPress_{};
    std::array<float, kActionCount> bufferTimers_{};
    bool useVirtualOnly_ = false;

    bool filterEnabled_ = false;
    GameAction allowed1_ = GameAction::Count;
    GameAction allowed2_ = GameAction::Count;

    bool textInputActive_ = false;
    std::string textQueue_;
    bool textSubmit_ = false;
    bool textCancel_ = false;
};

} // namespace kurokiri
