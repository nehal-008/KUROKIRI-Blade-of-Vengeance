#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "graphics/Camera2D.hpp"
#include <SDL2/SDL.h>

namespace kurokiri {

class ParallaxBackground {
public:
    bool loadTheme(ResourceManager& resources, ChapterTheme theme);
    void update(float dt);
    void render(SDL_Renderer* renderer, const Camera2D& camera) const;

    void triggerLightning(float intensity = 0.85f);
    void setAtmosphereTint(Color tint) { tint_ = tint; }

private:
    void drawLayer(SDL_Renderer* renderer, const TexturePtr& tex, float scrollFactor,
                   const Camera2D& camera) const;

    TexturePtr skyTex_;
    TexturePtr farTex_;
    TexturePtr midTex_;
    float lightningAlpha_ = 0.0f;
    Color tint_{0, 0, 0, 0};
};

} // namespace kurokiri
