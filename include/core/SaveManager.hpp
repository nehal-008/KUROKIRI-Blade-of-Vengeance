#pragma once

#include "core/Types.hpp"
#include <string>
#include <vector>

namespace kurokiri {

struct SaveData {
    int version = 1;
    bool valid = false;
    std::string playerName = "Kenji";
    Difficulty difficulty = Difficulty::Ronin;
    Difficulty lowestDifficultyPlayed = Difficulty::Ronin;
    std::string chapterPath = "data/chapters/prologue_flashback.json";
    int chapterIndex = 0;
    float checkpointX = 0.0f;
    float checkpointY = 0.0f;
    bool hasCheckpoint = false;
    std::vector<Vec2> activatedShrines;
    PlayerProgression progression{};
    CampaignStats stats{};
};

struct SaveSlotSummary {
    bool exists = false;
    bool corrupt = false;
    std::string playerName = "Kenji";
    int chapterIndex = 0;
    Difficulty difficulty = Difficulty::Ronin;
    Difficulty lowestDifficultyPlayed = Difficulty::Ronin;
    float totalTimeSec = 0.0f;
};

class SaveManager {
public:
    static constexpr int kSlotCount = 3;
    static constexpr int kSaveVersion = 1;

    SaveManager();

    void setBaseDir(const std::string& dir);
    const std::string& baseDir() const { return baseDir_; }

    std::string slotPath(int slotIndex) const;
    bool saveSlot(int slotIndex, const SaveData& data) const;
    bool loadSlot(int slotIndex, SaveData& outData) const;
    bool deleteSlot(int slotIndex) const;
    SaveSlotSummary inspectSlot(int slotIndex) const;

private:
    std::string baseDir_;
};

} // namespace kurokiri
