#include "core/Engine.hpp"

#include "graphics/BitmapFont.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/TitleState.hpp"
#include <SDL2/SDL_image.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace kurokiri {

Engine::Engine() = default;
Engine::~Engine() {
    shutdown();
}

bool Engine::init(const std::string& title, int windowWidth, int windowHeight, bool headless) {
    headless_ = headless;
    if (windowWidth <= 960) windowPresetIndex_ = 0;
    else if (windowWidth <= 1280) windowPresetIndex_ = 1;
    else if (windowWidth <= 1440) windowPresetIndex_ = 2;
    else windowPresetIndex_ = 3;
    if (headless_) {
        SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0"); // Crisp nearest-neighbor pixel art

    Uint32 initFlags = SDL_INIT_VIDEO | (headless_ ? 0u : SDL_INIT_AUDIO);
    if (SDL_Init(initFlags) != 0) {
        std::cerr << "[Engine] SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    if ((IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG) == 0) {
        std::cerr << "[Engine] IMG_Init PNG warning: " << IMG_GetError() << "\n";
    }

    Uint32 winFlags = SDL_WINDOW_RESIZABLE | (headless_ ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN);
    window_ = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               windowWidth, windowHeight, winFlags);
    if (!window_) {
        std::cerr << "[Engine] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        return false;
    }

    Uint32 renFlags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE |
                      (headless_ ? 0u : static_cast<Uint32>(SDL_RENDERER_PRESENTVSYNC));
    renderer_ = SDL_CreateRenderer(window_, -1, renFlags);
    if (!renderer_) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    }
    if (!renderer_) {
        std::cerr << "[Engine] SDL_CreateRenderer failed: " << SDL_GetError() << "\n";
        return false;
    }

    renderTarget_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888,
                                      SDL_TEXTUREACCESS_TARGET, VIRTUAL_WIDTH, VIRTUAL_HEIGHT);
    if (!renderTarget_) {
        std::cerr << "[Engine] Failed to create virtual render target: " << SDL_GetError() << "\n";
        return false;
    }

    resources_ = std::make_unique<ResourceManager>(renderer_);
    audio_.init(resources_.get(), headless_);
    font_ = std::make_unique<BitmapFont>();
    font_->load(*resources_, "assets/fonts/pixel_font.png");
    scenes_ = std::make_unique<SceneManager>();

    initialized_ = true;
    running_ = true;
    return true;
}

void Engine::resetStats() {
    std::string savedName = progression_.playerName;
    Difficulty savedDiff = progression_.difficulty;
    Difficulty savedLowest = progression_.lowestDifficultyPlayed;
    stats_ = CampaignStats{};
    progression_ = PlayerProgression{};
    if (!savedName.empty()) {
        progression_.playerName = std::move(savedName);
    }
    progression_.difficulty = savedDiff;
    progression_.lowestDifficultyPlayed = savedLowest;
    progression_.focusGainMul = getDifficultyConfig(savedDiff).focusGainMul;
}

void Engine::startNewCampaign(int slot, const std::string& name, Difficulty diff) {
    activeSaveSlot_ = slot;
    stats_ = CampaignStats{};
    progression_ = PlayerProgression{};
    progression_.playerName = name.empty() ? "Kenji" : name;
    progression_.difficulty = diff;
    progression_.lowestDifficultyPlayed = diff;
    progression_.focusGainMul = getDifficultyConfig(diff).focusGainMul;
}

void Engine::toggleFullscreen() {
    fullscreen_ = !fullscreen_;
    if (window_) {
        SDL_SetWindowFullscreen(window_, fullscreen_ ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    }
}

namespace {
constexpr std::array<std::pair<int, int>, 4> kWindowPresets = {{
    {960, 540},
    {1280, 720},
    {1440, 810},
    {1920, 1080}
}};
} // namespace

void Engine::cycleWindowResolution(int delta) {
    int count = static_cast<int>(kWindowPresets.size());
    windowPresetIndex_ = ((windowPresetIndex_ + delta) % count + count) % count;
    if (fullscreen_) {
        toggleFullscreen();
    }
    if (window_ && !headless_) {
        auto [w, h] = kWindowPresets[windowPresetIndex_];
        SDL_SetWindowSize(window_, w, h);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
}

std::string Engine::windowResolutionLabel() const {
    if (fullscreen_) return "DESKTOP FULL";
    auto [w, h] = kWindowPresets[windowPresetIndex_];
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%dx%d", w, h);
    return buf;
}

void Engine::toggleIntegerScaling() {
    integerScaling_ = !integerScaling_;
}

void Engine::toggleScanlines() {
    scanlines_ = !scanlines_;
}

void Engine::stepFrame(float dt) {
    input_.beginFrame();
    scenes_->handleInput(*this);
    scenes_->update(*this, dt);
    input_.update(dt);
    scenes_->applyPending(*this);
}

void Engine::renderFrame() {
    if (!renderer_ || !renderTarget_) return;

    // 1. Render entire retro scene into crisp 480x270 virtual buffer
    SDL_SetRenderTarget(renderer_, renderTarget_);
    SDL_SetRenderDrawColor(renderer_, 8, 6, 12, 255);
    SDL_RenderClear(renderer_);
    scenes_->render(*this, renderer_);

    // 2. Present scaled cleanly to window with aspect-ratio preservation
    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);

    int winW = 0, winH = 0;
    SDL_GetRendererOutputSize(renderer_, &winW, &winH);
    float scaleX = static_cast<float>(winW) / VIRTUAL_WIDTH;
    float scaleY = static_cast<float>(winH) / VIRTUAL_HEIGHT;
    float scale = std::min(scaleX, scaleY);
    if (integerScaling_ && scale >= 1.0f) {
        scale = std::floor(scale);
    }
    int dstW = static_cast<int>(VIRTUAL_WIDTH * scale);
    int dstH = static_cast<int>(VIRTUAL_HEIGHT * scale);
    SDL_Rect dst{(winW - dstW) / 2, (winH - dstH) / 2, dstW, dstH};

    SDL_RenderCopy(renderer_, renderTarget_, nullptr, &dst);

    if (scanlines_ && dstH > 0) {
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 48);
        int step = std::max(2, static_cast<int>(std::max(1.0f, scale)));
        for (int y = dst.y + 1; y < dst.y + dst.h; y += step) {
            SDL_RenderDrawLine(renderer_, dst.x, y, dst.x + dst.w - 1, y);
        }
    }
    SDL_RenderPresent(renderer_);
}

void Engine::run(int maxFrames) {
    if (!initialized_) return;

    Uint64 prevTicks = SDL_GetPerformanceCounter();
    double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;
    int frameCount = 0;

    while (running_ && !scenes_->isEmpty()) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running_ = false;
            }
            if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.scancode == SDL_SCANCODE_F11) {
                toggleFullscreen();
            }
            input_.processEvent(event);
        }

        Uint64 now = SDL_GetPerformanceCounter();
        double frameDt = static_cast<double>(now - prevTicks) / freq;
        prevTicks = now;
        if (frameDt > 0.1) frameDt = 0.1;

        if (headless_) {
            stepFrame(FIXED_DT);
        } else {
            accumulator += frameDt;
            while (accumulator >= FIXED_DT && running_ && !scenes_->isEmpty()) {
                stepFrame(FIXED_DT);
                accumulator -= FIXED_DT;
            }
        }

        renderFrame();

        ++frameCount;
        if (maxFrames > 0 && frameCount >= maxFrames) {
            break;
        }
        if (!headless_) {
            SDL_Delay(1);
        }
    }
}

void Engine::shutdown() {
    if (!initialized_) return;
    scenes_.reset();
    font_.reset();
    audio_.shutdown();
    if (resources_) {
        resources_->clear();
        resources_.reset();
    }
    if (renderTarget_) {
        SDL_DestroyTexture(renderTarget_);
        renderTarget_ = nullptr;
    }
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    IMG_Quit();
    SDL_Quit();
    initialized_ = false;
}

} // namespace kurokiri
