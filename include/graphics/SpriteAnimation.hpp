#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <unordered_map>

namespace kurokiri {

struct AnimationClip {
    std::string name;
    int row = 0;
    int startCol = 0;
    int frameCount = 1;
    float frameDuration = 0.1f;
    bool loop = true;
    int cellW = 64;
    int cellH = 48;
};

class SpriteAnimator {
public:
    void addClip(const AnimationClip& clip);
    void play(const std::string& name, bool restartIfSame = false);
    void update(float dt);

    const std::string& currentClipName() const { return currentName_; }
    int currentFrameIndex() const { return frameIndex_; }
    bool isFinished() const { return finished_; }
    SDL_Rect currentSourceRect() const;

    int cellWidth() const;
    int cellHeight() const;

private:
    std::unordered_map<std::string, AnimationClip> clips_;
    std::string currentName_;
    int frameIndex_ = 0;
    float timer_ = 0.0f;
    bool finished_ = false;
};

} // namespace kurokiri
