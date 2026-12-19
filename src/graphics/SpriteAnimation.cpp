#include "graphics/SpriteAnimation.hpp"

namespace kurokiri {

void SpriteAnimator::addClip(const AnimationClip& clip) {
    clips_[clip.name] = clip;
    if (currentName_.empty()) {
        currentName_ = clip.name;
    }
}

void SpriteAnimator::play(const std::string& name, bool restartIfSame) {
    if (clips_.find(name) == clips_.end()) return;
    if (currentName_ == name && !restartIfSame) return;
    currentName_ = name;
    frameIndex_ = 0;
    timer_ = 0.0f;
    finished_ = false;
}

void SpriteAnimator::update(float dt) {
    auto it = clips_.find(currentName_);
    if (it == clips_.end()) return;
    const AnimationClip& clip = it->second;
    if (clip.frameCount <= 1 || finished_) return;

    timer_ += dt;
    while (timer_ >= clip.frameDuration) {
        timer_ -= clip.frameDuration;
        if (frameIndex_ + 1 < clip.frameCount) {
            ++frameIndex_;
        } else if (clip.loop) {
            frameIndex_ = 0;
        } else {
            frameIndex_ = clip.frameCount - 1;
            finished_ = true;
            break;
        }
    }
}

SDL_Rect SpriteAnimator::currentSourceRect() const {
    auto it = clips_.find(currentName_);
    if (it == clips_.end()) return {0, 0, 64, 48};
    const AnimationClip& clip = it->second;
    int col = clip.startCol + frameIndex_;
    return SDL_Rect{col * clip.cellW, clip.row * clip.cellH, clip.cellW, clip.cellH};
}

int SpriteAnimator::cellWidth() const {
    auto it = clips_.find(currentName_);
    return it != clips_.end() ? it->second.cellW : 64;
}

int SpriteAnimator::cellHeight() const {
    auto it = clips_.find(currentName_);
    return it != clips_.end() ? it->second.cellH : 48;
}

} // namespace kurokiri
