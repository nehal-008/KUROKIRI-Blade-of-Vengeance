#pragma once

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/ResourceManager.hpp"
#include "core/SaveManager.hpp"
#include "core/Types.hpp"
#include <SDL2/SDL.h>
#include <memory>

namespace kurokiri {

class SceneManager;
class BitmapFont;

class Engine {
public:
    Engine();
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool init(const std::string& title, int windowWidth, int windowHeight, bool headless = false);
    void run(int maxFrames = -1);
    void requestQuit() { running_ = false; }
    void shutdown();

    SDL_Renderer* renderer() const { return renderer_; }
    SDL_Window* window() const { return window_; }
    ResourceManager& resources() { return *resources_; }
    AudioManager& audio() { return audio_; }
    InputManager& input() { return input_; }
    SceneManager& scenes() { return *scenes_; }
    BitmapFont& font() { return *font_; }
    const BitmapFont& font() const { return *font_; }
    CampaignStats& stats() { return stats_; }
    const CampaignStats& stats() const { return stats_; }
    PlayerProgression& progression() { return progression_; }
    const PlayerProgression& progression() const { return progression_; }
    SaveManager& saves() { return saves_; }
    const SaveManager& saves() const { return saves_; }
    int activeSaveSlot() const { return activeSaveSlot_; }
    void setActiveSaveSlot(int slot) { activeSaveSlot_ = slot; }

    void resetStats();
    void startNewCampaign(int slot, const std::string& name, Difficulty diff);
    void toggleFullscreen();
    bool isFullscreen() const { return fullscreen_; }
    void cycleWindowResolution(int delta);
    std::string windowResolutionLabel() const;
    void toggleIntegerScaling();
    bool isIntegerScaling() const { return integerScaling_; }
    void toggleScanlines();
    bool scanlinesEnabled() const { return scanlines_; }

    // Single fixed-step tick helper (also useful for deterministic smoke tests)
    void stepFrame(float dt);

private:
    void renderFrame();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* renderTarget_ = nullptr;

    std::unique_ptr<ResourceManager> resources_;
    AudioManager audio_;
    InputManager input_;
    std::unique_ptr<SceneManager> scenes_;
    std::unique_ptr<BitmapFont> font_;
    CampaignStats stats_;
    PlayerProgression progression_;
    SaveManager saves_;
    int activeSaveSlot_ = -1;

    bool initialized_ = false;
    bool running_ = false;
    bool fullscreen_ = false;
    bool integerScaling_ = false;
    bool scanlines_ = false;
    int windowPresetIndex_ = 1;
    bool headless_ = false;
};

} // namespace kurokiri
