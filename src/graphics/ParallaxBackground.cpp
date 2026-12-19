#include "graphics/ParallaxBackground.hpp"

#include <cmath>

namespace kurokiri {

bool ParallaxBackground::loadTheme(ResourceManager& resources, ChapterTheme theme) {
    std::string name = themeToString(theme);
    skyTex_ = resources.loadTexture("assets/backgrounds/bg_" + name + "_sky.png");
    farTex_ = resources.loadTexture("assets/backgrounds/bg_" + name + "_far.png");
    midTex_ = resources.loadTexture("assets/backgrounds/bg_" + name + "_mid.png");
    return skyTex_ != nullptr;
}

void ParallaxBackground::triggerLightning(float intensity) {
    lightningAlpha_ = math::clamp(intensity, 0.0f, 1.0f);
}

void ParallaxBackground::update(float dt) {
    if (lightningAlpha_ > 0.0f) {
        lightningAlpha_ = std::max(0.0f, lightningAlpha_ - dt * 3.8f);
    }
}

void ParallaxBackground::drawLayer(SDL_Renderer* renderer, const TexturePtr& tex,
                                   float scrollFactor, const Camera2D& camera) const {
    if (!tex) return;
    int texW = VIRTUAL_WIDTH;
    int texH = VIRTUAL_HEIGHT;
    SDL_QueryTexture(tex.get(), nullptr, nullptr, &texW, &texH);

    float camX = camera.position().x - VIRTUAL_WIDTH * 0.5f;
    float offset = std::fmod(camX * scrollFactor, static_cast<float>(texW));
    if (offset < 0.0f) offset += static_cast<float>(texW);

    int startX = -static_cast<int>(std::round(offset));
    for (int x = startX; x < VIRTUAL_WIDTH; x += texW) {
        SDL_Rect dst{x, 0, texW, VIRTUAL_HEIGHT};
        SDL_RenderCopy(renderer, tex.get(), nullptr, &dst);
    }
}

void ParallaxBackground::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    if (!renderer) return;
    drawLayer(renderer, skyTex_, 0.04f, camera);
    drawLayer(renderer, farTex_, 0.22f, camera);
    drawLayer(renderer, midTex_, 0.48f, camera);

    if (tint_.a > 0) {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, tint_.r, tint_.g, tint_.b, tint_.a);
        SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
        SDL_RenderFillRect(renderer, &full);
    }
    if (lightningAlpha_ > 0.01f) {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        uint8_t a = static_cast<uint8_t>(lightningAlpha_ * 175.0f);
        SDL_SetRenderDrawColor(renderer, 225, 235, 255, a);
        SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
        SDL_RenderFillRect(renderer, &full);
    }
}

} // namespace kurokiri
