#include "graphics/Camera2D.hpp"

#include <cmath>

namespace kurokiri {

void Camera2D::setBounds(const Rect& worldBounds) {
    bounds_ = worldBounds;
    clampToBounds();
}

void Camera2D::snapTo(Vec2 worldCenter) {
    position_ = worldCenter;
    panActive_ = false;
    clampToBounds();
}

void Camera2D::follow(Vec2 targetCenter, Direction facing, float dt) {
    if (manualControl_ || panActive_) return;
    float lookaheadX = (facing == Direction::Right ? 26.0f : -26.0f);
    Vec2 desired{targetCenter.x + lookaheadX, targetCenter.y - 18.0f};
    float smoothX = 1.0f - std::exp(-7.5f * dt);
    float smoothY = 1.0f - std::exp(-6.0f * dt);
    position_.x = math::lerp(position_.x, desired.x, smoothX);
    position_.y = math::lerp(position_.y, desired.y, smoothY);
    clampToBounds();
}

void Camera2D::startPan(Vec2 targetCenter, float duration, const std::string& easing) {
    manualControl_ = true;
    panStart_ = position_;
    panEnd_ = targetCenter;
    panElapsed_ = 0.0f;
    panDuration_ = std::max(0.001f, duration);
    panEasing_ = easing;
    panActive_ = true;
}

void Camera2D::startZoom(float targetZoom, float duration, const std::string& easing) {
    zoomStart_ = zoom_;
    zoomEnd_ = math::clamp(targetZoom, 0.65f, 2.5f);
    zoomElapsed_ = 0.0f;
    zoomDuration_ = std::max(0.001f, duration);
    zoomEasing_ = easing;
    zoomActive_ = true;
}

void Camera2D::addTrauma(float amount) {
    trauma_ = math::clamp(trauma_ + amount, 0.0f, 1.0f);
}

void Camera2D::update(float dt) {
    if (panActive_) {
        panElapsed_ += dt;
        float t = math::clamp(panElapsed_ / panDuration_, 0.0f, 1.0f);
        float e = math::applyEasing(panEasing_, t);
        position_.x = math::lerp(panStart_.x, panEnd_.x, e);
        position_.y = math::lerp(panStart_.y, panEnd_.y, e);
        clampToBounds();
        if (t >= 1.0f) {
            panActive_ = false;
        }
    }

    if (zoomActive_) {
        zoomElapsed_ += dt;
        float t = math::clamp(zoomElapsed_ / zoomDuration_, 0.0f, 1.0f);
        float e = math::applyEasing(zoomEasing_, t);
        zoom_ = math::lerp(zoomStart_, zoomEnd_, e);
        clampToBounds();
        if (t >= 1.0f) {
            zoomActive_ = false;
        }
    }

    if (trauma_ > 0.001f) {
        shakeTime_ += dt * 42.0f;
        float shakeMag = trauma_ * trauma_ * 9.5f;
        shakeOffset_.x = std::sin(shakeTime_ * 1.7f) * shakeMag;
        shakeOffset_.y = std::cos(shakeTime_ * 2.3f) * shakeMag * 0.8f;
        trauma_ = std::max(0.0f, trauma_ - dt * 2.4f);
    } else {
        trauma_ = 0.0f;
        shakeOffset_ = {0.0f, 0.0f};
    }
}

void Camera2D::clampToBounds() {
    float halfW = (VIRTUAL_WIDTH * 0.5f) / zoom_;
    float halfH = (VIRTUAL_HEIGHT * 0.5f) / zoom_;
    if (bounds_.w <= halfW * 2.0f) {
        position_.x = bounds_.x + bounds_.w * 0.5f;
    } else {
        position_.x = math::clamp(position_.x, bounds_.x + halfW, bounds_.right() - halfW);
    }
    if (bounds_.h <= halfH * 2.0f) {
        position_.y = bounds_.y + bounds_.h * 0.5f;
    } else {
        position_.y = math::clamp(position_.y, bounds_.y + halfH, bounds_.bottom() - halfH);
    }
}

Rect Camera2D::visibleWorldRect() const {
    float viewW = VIRTUAL_WIDTH / zoom_;
    float viewH = VIRTUAL_HEIGHT / zoom_;
    return {
        position_.x + shakeOffset_.x - viewW * 0.5f,
        position_.y + shakeOffset_.y - viewH * 0.5f,
        viewW,
        viewH
    };
}

Vec2 Camera2D::worldToScreen(Vec2 worldPos) const {
    Rect view = visibleWorldRect();
    return {
        (worldPos.x - view.x) * zoom_,
        (worldPos.y - view.y) * zoom_
    };
}

SDL_Rect Camera2D::worldRectToScreen(const Rect& worldRect) const {
    Vec2 topLeft = worldToScreen({worldRect.x, worldRect.y});
    return SDL_Rect{
        static_cast<int>(std::round(topLeft.x)),
        static_cast<int>(std::round(topLeft.y)),
        static_cast<int>(std::ceil(worldRect.w * zoom_)),
        static_cast<int>(std::ceil(worldRect.h * zoom_))
    };
}

} // namespace kurokiri
