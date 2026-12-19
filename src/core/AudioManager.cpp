#include "core/AudioManager.hpp"

#include "core/Types.hpp"
#include <SDL2/SDL_mixer.h>
#include <iostream>

namespace kurokiri {

AudioManager::~AudioManager() {
    shutdown();
}

bool AudioManager::init(ResourceManager* resources, bool headless) {
    resources_ = resources;
    if (headless) {
        initialized_ = false;
        return false;
    }
    if (Mix_OpenAudio(22050, MIX_DEFAULT_FORMAT, 2, 1024) != 0) {
        std::cerr << "[AudioManager] Audio unavailable (" << Mix_GetError()
                  << "), continuing muted.\n";
        initialized_ = false;
        return false;
    }
    Mix_AllocateChannels(24);
    Mix_ReserveChannels(1); // Channel 0 dedicated to ambient weather loop
    initialized_ = true;
    applyVolumes();
    return true;
}

void AudioManager::shutdown() {
    if (initialized_) {
        Mix_HaltChannel(-1);
        Mix_HaltMusic();
        activeAmbient_.reset();
        activeMusic_.reset();
        Mix_CloseAudio();
        initialized_ = false;
    }
}

void AudioManager::playMusic(const std::string& path, bool loop, int fadeMs) {
    if (!initialized_ || !resources_ || path.empty()) return;
    if (currentMusicPath_ == path && Mix_PlayingMusic()) return;

    MusicPtr mus = resources_->loadMusic(path);
    if (!mus) return;

    activeMusic_ = mus;
    currentMusicPath_ = path;
    int loops = loop ? -1 : 1;
    if (fadeMs > 0) {
        Mix_FadeInMusic(mus.get(), loops, fadeMs);
    } else {
        Mix_PlayMusic(mus.get(), loops);
    }
    applyVolumes();
}

void AudioManager::stopMusic(int fadeMs) {
    if (!initialized_) return;
    currentMusicPath_.clear();
    if (Mix_PlayingMusic()) {
        if (fadeMs > 0) {
            Mix_FadeOutMusic(fadeMs);
        } else {
            Mix_HaltMusic();
        }
    }
}

void AudioManager::playSound(const std::string& path, float volumeScale) {
    if (!initialized_ || !resources_ || path.empty()) return;
    ChunkPtr chunk = resources_->loadSound(path);
    if (!chunk) return;

    int ch = Mix_PlayChannel(-1, chunk.get(), 0);
    if (ch >= 0) {
        int vol = static_cast<int>(math::clamp(masterVol_ * sfxVol_ * volumeScale, 0.0f, 1.0f) * MIX_MAX_VOLUME);
        Mix_Volume(ch, vol);
    }
}

void AudioManager::startAmbient(const std::string& path, float volumeScale) {
    if (!initialized_ || !resources_) return;
    if (path.empty()) {
        stopAmbient();
        return;
    }
    if (currentAmbientPath_ == path && ambientChannel_ >= 0 && Mix_Playing(ambientChannel_)) {
        ambientScale_ = volumeScale;
        applyVolumes();
        return;
    }
    ChunkPtr chunk = resources_->loadSound(path);
    if (!chunk) return;
    activeAmbient_ = chunk;
    currentAmbientPath_ = path;
    ambientScale_ = volumeScale;
    ambientChannel_ = Mix_PlayChannel(0, chunk.get(), -1);
    applyVolumes();
}

void AudioManager::stopAmbient() {
    if (!initialized_) return;
    currentAmbientPath_.clear();
    if (ambientChannel_ >= 0) {
        Mix_HaltChannel(ambientChannel_);
        ambientChannel_ = -1;
    }
    activeAmbient_.reset();
}

void AudioManager::setMasterVolume(float v) {
    masterVol_ = math::clamp(v, 0.0f, 1.0f);
    applyVolumes();
}

void AudioManager::setMusicVolume(float v) {
    musicVol_ = math::clamp(v, 0.0f, 1.0f);
    applyVolumes();
}

void AudioManager::setSfxVolume(float v) {
    sfxVol_ = math::clamp(v, 0.0f, 1.0f);
    applyVolumes();
}

void AudioManager::applyVolumes() {
    if (!initialized_) return;
    int mVol = static_cast<int>(math::clamp(masterVol_ * musicVol_, 0.0f, 1.0f) * MIX_MAX_VOLUME);
    Mix_VolumeMusic(mVol);
    if (ambientChannel_ >= 0) {
        int aVol = static_cast<int>(math::clamp(masterVol_ * sfxVol_ * ambientScale_, 0.0f, 1.0f) * MIX_MAX_VOLUME);
        Mix_Volume(ambientChannel_, aVol);
    }
}

} // namespace kurokiri
