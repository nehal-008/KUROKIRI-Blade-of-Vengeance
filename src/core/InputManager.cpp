#include "core/InputManager.hpp"

namespace kurokiri {

InputManager::InputManager() {
    bind(GameAction::MoveLeft, SDL_SCANCODE_A);
    bind(GameAction::MoveLeft, SDL_SCANCODE_LEFT);

    bind(GameAction::MoveRight, SDL_SCANCODE_D);
    bind(GameAction::MoveRight, SDL_SCANCODE_RIGHT);

    bind(GameAction::Jump, SDL_SCANCODE_W);
    bind(GameAction::Jump, SDL_SCANCODE_UP);
    bind(GameAction::Jump, SDL_SCANCODE_SPACE);

    bind(GameAction::Down, SDL_SCANCODE_S);
    bind(GameAction::Down, SDL_SCANCODE_DOWN);

    bind(GameAction::LightAttack, SDL_SCANCODE_J);
    bind(GameAction::LightAttack, SDL_SCANCODE_Z);

    bind(GameAction::HeavyAttack, SDL_SCANCODE_K);
    bind(GameAction::HeavyAttack, SDL_SCANCODE_X);

    bind(GameAction::ParryBlock, SDL_SCANCODE_L);
    bind(GameAction::ParryBlock, SDL_SCANCODE_C);

    bind(GameAction::Iaijutsu, SDL_SCANCODE_E);
    bind(GameAction::Iaijutsu, SDL_SCANCODE_I);

    bind(GameAction::Dash, SDL_SCANCODE_LSHIFT);
    bind(GameAction::Dash, SDL_SCANCODE_RSHIFT);
    bind(GameAction::Dash, SDL_SCANCODE_V);

    bind(GameAction::Execute, SDL_SCANCODE_F);
    bind(GameAction::Heal, SDL_SCANCODE_H);
    bind(GameAction::Heal, SDL_SCANCODE_R);
    bind(GameAction::ThrowKunai, SDL_SCANCODE_Q);
    bind(GameAction::ThrowKunai, SDL_SCANCODE_U);
    bind(GameAction::OpenShop, SDL_SCANCODE_B);
    bind(GameAction::OpenShop, SDL_SCANCODE_T);

    bind(GameAction::AdvanceDialogue, SDL_SCANCODE_SPACE);
    bind(GameAction::AdvanceDialogue, SDL_SCANCODE_RETURN);
    bind(GameAction::AdvanceDialogue, SDL_SCANCODE_J);
    bind(GameAction::AdvanceDialogue, SDL_SCANCODE_Z);

    bind(GameAction::SkipCutscene, SDL_SCANCODE_TAB);
    bind(GameAction::Pause, SDL_SCANCODE_ESCAPE);

    bind(GameAction::Confirm, SDL_SCANCODE_RETURN);
    bind(GameAction::Confirm, SDL_SCANCODE_SPACE);
    bind(GameAction::Confirm, SDL_SCANCODE_J);
    bind(GameAction::Confirm, SDL_SCANCODE_Z);

    bind(GameAction::Cancel, SDL_SCANCODE_ESCAPE);
    bind(GameAction::Cancel, SDL_SCANCODE_BACKSPACE);

    bind(GameAction::MenuUp, SDL_SCANCODE_W);
    bind(GameAction::MenuUp, SDL_SCANCODE_UP);

    bind(GameAction::MenuDown, SDL_SCANCODE_S);
    bind(GameAction::MenuDown, SDL_SCANCODE_DOWN);

    bind(GameAction::ToggleControlsHelp, SDL_SCANCODE_F1);
}

void InputManager::bind(GameAction action, SDL_Scancode scancode) {
    bindings_[static_cast<std::size_t>(action)].push_back(scancode);
}

void InputManager::beginFrame() {
    previous_ = current_;
    if (!useVirtualOnly_) {
        recomputeFromKeyboard();
    } else {
        current_ = virtualState_;
    }

    for (std::size_t i = 0; i < kActionCount; ++i) {
        if (current_[i] && !previous_[i]) {
            bufferTimers_[i] = 0.16f; // 160ms input buffer
        }
    }
}

void InputManager::processEvent(const SDL_Event& event) {
    if (event.type == SDL_MOUSEBUTTONDOWN) {
        if (event.button.button == SDL_BUTTON_LEFT) {
            virtualState_[static_cast<std::size_t>(GameAction::LightAttack)] = true;
            bufferTimers_[static_cast<std::size_t>(GameAction::LightAttack)] = 0.16f;
        } else if (event.button.button == SDL_BUTTON_RIGHT) {
            virtualState_[static_cast<std::size_t>(GameAction::ParryBlock)] = true;
            bufferTimers_[static_cast<std::size_t>(GameAction::ParryBlock)] = 0.16f;
        } else if (event.button.button == SDL_BUTTON_MIDDLE) {
            virtualState_[static_cast<std::size_t>(GameAction::ThrowKunai)] = true;
            bufferTimers_[static_cast<std::size_t>(GameAction::ThrowKunai)] = 0.16f;
        }
    } else if (event.type == SDL_MOUSEBUTTONUP) {
        if (event.button.button == SDL_BUTTON_LEFT) {
            virtualState_[static_cast<std::size_t>(GameAction::LightAttack)] = false;
        } else if (event.button.button == SDL_BUTTON_RIGHT) {
            virtualState_[static_cast<std::size_t>(GameAction::ParryBlock)] = false;
        } else if (event.button.button == SDL_BUTTON_MIDDLE) {
            virtualState_[static_cast<std::size_t>(GameAction::ThrowKunai)] = false;
        }
    }
}

void InputManager::update(float dt) {
    for (float& timer : bufferTimers_) {
        if (timer > 0.0f) {
            timer = std::max(0.0f, timer - dt);
        }
    }
}

void InputManager::recomputeFromKeyboard() {
    int numKeys = 0;
    const Uint8* kb = SDL_GetKeyboardState(&numKeys);
    for (std::size_t i = 0; i < kActionCount; ++i) {
        bool down = virtualState_[i];
        if (!down && kb) {
            for (SDL_Scancode sc : bindings_[i]) {
                if (sc < numKeys && kb[sc]) {
                    down = true;
                    break;
                }
            }
        }
        current_[i] = down;
    }
}

void InputManager::setActionFilter(bool enabled, GameAction allowed1, GameAction allowed2) {
    filterEnabled_ = enabled;
    allowed1_ = allowed1;
    allowed2_ = allowed2;
    if (enabled) {
        // Clear stale buffers for non-allowed actions so wrong prior taps never leak
        for (std::size_t i = 0; i < kActionCount; ++i) {
            GameAction a = static_cast<GameAction>(i);
            if (!isActionAllowed(a)) {
                bufferTimers_[i] = 0.0f;
            }
        }
    }
}

bool InputManager::isActionAllowed(GameAction action) const {
    if (!filterEnabled_) return true;
    if (action == GameAction::Pause) return true;
    return action == allowed1_ || (allowed2_ != GameAction::Count && action == allowed2_);
}

bool InputManager::anyFilteredActionJustPressed() const {
    if (!filterEnabled_) return false;
    // Check combat/movement actions that were pressed but blocked by the filter
    const GameAction checkList[] = {
        GameAction::MoveLeft, GameAction::MoveRight, GameAction::Jump, GameAction::Down,
        GameAction::LightAttack, GameAction::HeavyAttack, GameAction::Iaijutsu,
        GameAction::ParryBlock, GameAction::Dash, GameAction::Execute,
        GameAction::Heal, GameAction::ThrowKunai, GameAction::OpenShop
    };
    for (GameAction a : checkList) {
        if (isActionAllowed(a)) continue;
        std::size_t idx = static_cast<std::size_t>(a);
        if (current_[idx] && !previous_[idx]) {
            return true;
        }
    }
    return false;
}

bool InputManager::isDown(GameAction action) const {
    if (!isActionAllowed(action)) return false;
    return current_[static_cast<std::size_t>(action)];
}

bool InputManager::justPressed(GameAction action) const {
    if (!isActionAllowed(action)) return false;
    std::size_t idx = static_cast<std::size_t>(action);
    return current_[idx] && !previous_[idx];
}

bool InputManager::justReleased(GameAction action) const {
    if (!isActionAllowed(action)) return false;
    std::size_t idx = static_cast<std::size_t>(action);
    return !current_[idx] && previous_[idx];
}

bool InputManager::hasBuffered(GameAction action) const {
    if (!isActionAllowed(action)) return false;
    return bufferTimers_[static_cast<std::size_t>(action)] > 0.0f;
}

bool InputManager::consumeBuffered(GameAction action) {
    if (!isActionAllowed(action)) return false;
    std::size_t idx = static_cast<std::size_t>(action);
    if (bufferTimers_[idx] > 0.0f) {
        bufferTimers_[idx] = 0.0f;
        return true;
    }
    return false;
}

void InputManager::clearBuffers() {
    bufferTimers_.fill(0.0f);
}

void InputManager::setVirtualAction(GameAction action, bool down) {
    useVirtualOnly_ = true;
    virtualState_[static_cast<std::size_t>(action)] = down;
}

} // namespace kurokiri
