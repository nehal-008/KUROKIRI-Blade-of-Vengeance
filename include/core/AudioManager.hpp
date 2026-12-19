#pragma once

#include "core/ResourceManager.hpp"
#include <string>

namespace kurokiri {

class AudioManager {
public:
    AudioManager() = default;
    ~AudioManager();

    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    bool init(ResourceManager* resources, bool headless = false);
    void shutdown();

    void playMusic(const std::string& path, bool loop = true, int fadeMs = 350);
    void stopMusic(int fadeMs = 250);
    void playSound(const std::string& path, float volumeScale = 1.0f);

    void startAmbient(const std::string& path, float volumeScale = 0.45f);
    void stopAmbient();

    void setMasterVolume(float v);
    void setMusicVolume(float v);
    void setSfxVolume(float v);

    float masterVolume() const { return masterVol_; }
    float musicVolume() const { return musicVol_; }
    float sfxVolume() const { return sfxVol_; }
    bool isAudioAvailable() const { return initialized_; }

private:
    void applyVolumes();

    ResourceManager* resources_ = nullptr;
    bool initialized_ = false;
    std::string currentMusicPath_;
    std::string currentAmbientPath_;
    MusicPtr activeMusic_;
    ChunkPtr activeAmbient_;
    int ambientChannel_ = -1;

    float masterVol_ = 0.85f;
    float musicVol_ = 0.70f;
    float sfxVol_ = 0.90f;
    float ambientScale_ = 0.45f;
};

} // namespace kurokiri
