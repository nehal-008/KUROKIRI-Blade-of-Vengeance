#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "cutscene/CutsceneAction.hpp"
#include <SDL2/SDL.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace kurokiri {

class AudioManager;
class BitmapFont;
class Camera2D;
class Entity;
class InputManager;
class ParallaxBackground;

struct WeatherController {
    float* rainIntensity = nullptr;
    float* sakuraIntensity = nullptr;
    float* emberIntensity = nullptr;
    ParallaxBackground* background = nullptr;
};

struct CutsceneContext {
    Camera2D* camera = nullptr;
    AudioManager* audio = nullptr;
    InputManager* input = nullptr;
    ResourceManager* resources = nullptr;
    WeatherController weather{};
    std::string playerName = "Kenji";
    std::function<Entity*(const std::string& id)> findEntity;
    std::function<void(const std::string& eventName)> onCustomEvent;
};

class CutsceneDirector {
public:
    void init(ResourceManager& resources);
    bool loadScriptFile(const std::string& jsonPath);
    bool startScriptFile(const std::string& jsonPath, const CutsceneContext& ctx);
    void startFromActions(std::vector<CutsceneAction> actions, const CutsceneContext& ctx);
    void skip(const CutsceneContext& ctx);

    void update(float dt, const CutsceneContext& ctx);
    void render(SDL_Renderer* renderer, const BitmapFont& font) const;

    bool isActive() const { return active_; }
    bool hasPendingScript() const { return !actions_.empty(); }
    std::size_t actionCount() const { return actions_.size(); }
    float letterboxRatio() const { return letterboxRatio_; }
    float fadeAlpha() const { return fadeAlpha_; }
    const std::string& activeDialogueSpeaker() const { return activeDialogue_.def.speaker; }
    const std::string& activeDialogueText() const { return activeDialogue_.def.text; }

    // Set external fade directly if transitioning between states
    void resetOverlays();

private:
    struct RunningAction {
        CutsceneAction def;
        float elapsed = 0.0f;
        bool started = false;
        bool finished = false;
        float startScalar = 0.0f;
        Color startColor{0, 0, 0, 255};
        std::size_t printedChars = 0;
        float typeTimer = 0.0f;
        float autoTimer = 0.0f;
        bool waitingInput = false;
    };

    void beginStep(std::size_t index, const CutsceneContext& ctx);
    void startAction(RunningAction& act, const CutsceneContext& ctx);
    void updateAction(RunningAction& act, float dt, const CutsceneContext& ctx);
    void applyImmediateFinal(const CutsceneAction& act, const CutsceneContext& ctx);
    void finishCutscene(const CutsceneContext& ctx);

    static int portraitRowForName(const std::string& name);

    std::vector<CutsceneAction> actions_;
    std::vector<RunningAction> currentBatch_;
    std::size_t currentIndex_ = 0;
    bool active_ = false;

    // Visual state controlled by CutsceneDirector
    float letterboxRatio_ = 0.0f;
    float letterboxStart_ = 0.0f;
    float letterboxTarget_ = 0.0f;
    float letterboxElapsed_ = 0.0f;
    float letterboxDuration_ = 0.0f;
    bool letterboxAnimating_ = false;

    float fadeAlpha_ = 0.0f;
    float fadeStart_ = 0.0f;
    float fadeTarget_ = 0.0f;
    float fadeElapsed_ = 0.0f;
    float fadeDuration_ = 0.0f;
    bool fadeAnimating_ = false;
    Color fadeColor_{0, 0, 0, 255};

    // Active dialogue UI state
    bool showDialogue_ = false;
    RunningAction activeDialogue_{};
    float talkAnimClock_ = 0.0f;

    // Active title card state
    bool showTitleCard_ = false;
    std::string cardTitle_;
    std::string cardSubtitle_;
    float cardAlpha_ = 0.0f;

    TexturePtr portraitsTex_;
};

} // namespace kurokiri
