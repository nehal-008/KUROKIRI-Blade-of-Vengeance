#pragma once

#include "core/Types.hpp"
#include <SDL2/SDL.h>
#include <string>

namespace kurokiri {

class Camera2D {
public:
    Camera2D() = default;

    void setBounds(const Rect& worldBounds);
    void snapTo(Vec2 worldCenter);
    void follow(Vec2 targetCenter, Direction facing, float dt);

    // Cutscene / scripted pan & zoom controls
    void startPan(Vec2 targetCenter, float duration, const std::string& easing = "easeInOut");
    void startZoom(float targetZoom, float duration, const std::string& easing = "easeInOut");
    void setManualControl(bool manual) { manualControl_ = manual; }
    bool isPanning() const { return panActive_; }
    bool isZooming() const { return zoomActive_; }

    void addTrauma(float amount);
    void update(float dt);

    Vec2 position() const { return position_; }
    float zoom() const { return zoom_; }
    Vec2 shakeOffset() const { return shakeOffset_; }

    Rect visibleWorldRect() const;
    Vec2 worldToScreen(Vec2 worldPos) const;
    SDL_Rect worldRectToScreen(const Rect& worldRect) const;

private:
    void clampToBounds();

    Vec2 position_{VIRTUAL_WIDTH * 0.5f, VIRTUAL_HEIGHT * 0.5f};
    Rect bounds_{0.0f, 0.0f, 2000.0f, 360.0f};
    float zoom_ = 1.0f;

    // Scripted pan
    bool manualControl_ = false;
    bool panActive_ = false;
    Vec2 panStart_{};
    Vec2 panEnd_{};
    float panElapsed_ = 0.0f;
    float panDuration_ = 0.0f;
    std::string panEasing_ = "easeInOut";

    // Scripted zoom
    bool zoomActive_ = false;
    float zoomStart_ = 1.0f;
    float zoomEnd_ = 1.0f;
    float zoomElapsed_ = 0.0f;
    float zoomDuration_ = 0.0f;
    std::string zoomEasing_ = "easeInOut";

    // Trauma screen shake
    float trauma_ = 0.0f;
    float shakeTime_ = 0.0f;
    Vec2 shakeOffset_{0.0f, 0.0f};
};

} // namespace kurokiri
