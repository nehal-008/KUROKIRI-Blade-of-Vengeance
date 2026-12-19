#pragma once

#include "core/Types.hpp"
#include <string>
#include <vector>

namespace kurokiri {

struct EntitySpawnDef {
    std::string id;
    std::string type;
    float x = 0.0f;
    float y = 0.0f;
    float patrolRange = 64.0f;
    Direction facing = Direction::Left;
};

struct TutorialLessonDef {
    std::string id;
    float minX = 0.0f;
    float maxX = 0.0f;
    std::string title;
    std::string instruction;
    std::string goalEvent;
    int targetCount = 1;
    int rewardRyo = 25;
};

struct ChapterData {
    std::string id;
    int index = 0;
    std::string title;
    std::string subtitle;
    ChapterTheme theme = ChapterTheme::Alley;

    std::string musicPath;
    std::string bossMusicPath = "assets/audio/bgm_boss.wav";
    std::string ambientPath;
    float rainIntensity = 0.0f;
    float sakuraIntensity = 0.0f;
    float emberIntensity = 0.0f;
    bool youngFlashback = false;
    bool isTutorial = false;

    Vec2 playerSpawn{48.0f, 192.0f};
    std::string introCutscenePath;
    std::string bossCutscenePath;
    std::string midBossCutscenePath;
    std::string outroCutscenePath;
    std::string nextChapterPath;

    float bossTriggerX = 1600.0f;
    float arenaMinX = 1350.0f;
    float arenaMaxX = 1900.0f;

    std::vector<std::string> mapRows;
    std::vector<EntitySpawnDef> spawns;
    std::vector<TutorialLessonDef> tutorials;

    static bool loadFromFile(const std::string& path, ChapterData& outData);
    static const std::vector<std::string>& campaignChapterPaths();
};

} // namespace kurokiri
