#include "world/ChapterData.hpp"

#include "core/Json.hpp"

namespace kurokiri {

bool ChapterData::loadFromFile(const std::string& path, ChapterData& out) {
    JsonValue root;
    if (!JsonParser::parseFile(path, root)) {
        return false;
    }

    out = ChapterData{};
    out.id = root.get("id").asStringOr("ch1");
    out.index = root.get("index").asInt(0);
    out.title = root.get("title").asStringOr("CHAPTER");
    out.subtitle = root.get("subtitle").asString();
    out.theme = stringToTheme(root.get("theme").asStringOr("alley"));

    out.musicPath = root.get("music").asStringOr("assets/audio/bgm_streets.wav");
    out.bossMusicPath = root.get("bossMusic").asStringOr("assets/audio/bgm_boss.wav");
    out.ambientPath = root.get("ambient").asString();
    out.rainIntensity = root.get("rain").asFloat(0.0f);
    out.sakuraIntensity = root.get("sakura").asFloat(0.0f);
    out.emberIntensity = root.get("ember").asFloat(0.0f);
    out.youngFlashback = root.get("youngFlashback").asBool(false);
    out.isTutorial = root.get("isTutorial").asBool(false);

    if (root.has("playerSpawn")) {
        const auto& sp = root.get("playerSpawn");
        out.playerSpawn = {sp.get("x").asFloat(48.0f), sp.get("y").asFloat(192.0f)};
    }

    out.introCutscenePath = root.get("introCutscene").asString();
    out.bossCutscenePath = root.get("bossCutscene").asString();
    out.midBossCutscenePath = root.get("midBossCutscene").asString();
    out.outroCutscenePath = root.get("outroCutscene").asString();
    out.nextChapterPath = root.get("nextChapter").asString();

    out.bossTriggerX = root.get("bossTriggerX").asFloat(1500.0f);
    out.arenaMinX = root.get("arenaMinX").asFloat(1280.0f);
    out.arenaMaxX = root.get("arenaMaxX").asFloat(1800.0f);

    for (const auto& r : root.get("mapRows").asArray()) {
        out.mapRows.push_back(r.asString());
    }

    for (const auto& s : root.get("spawns").asArray()) {
        EntitySpawnDef def;
        def.id = s.get("id").asString();
        def.type = s.get("type").asStringOr("thug");
        def.x = s.get("x").asFloat(100.0f);
        def.y = s.get("y").asFloat(192.0f);
        def.patrolRange = s.get("patrol").asFloat(64.0f);
        def.facing = (s.get("facing").asStringOr("left") == "right") ? Direction::Right : Direction::Left;
        out.spawns.push_back(std::move(def));
    }

    for (const auto& t : root.get("tutorials").asArray()) {
        TutorialLessonDef td;
        td.id = t.get("id").asString();
        td.minX = t.get("minX").asFloat(0.0f);
        td.maxX = t.get("maxX").asFloat(0.0f);
        td.title = t.get("title").asString();
        td.instruction = t.get("instruction").asString();
        td.goalEvent = t.get("goalEvent").asString();
        td.targetCount = t.get("targetCount").asInt(1);
        td.rewardRyo = t.get("rewardRyo").asInt(25);
        out.tutorials.push_back(std::move(td));
    }

    return !out.mapRows.empty();
}

const std::vector<std::string>& ChapterData::campaignChapterPaths() {
    static const std::vector<std::string> kPaths = {
        "data/chapters/prologue_flashback.json",
        "data/chapters/tutorial_dojo.json",
        "data/chapters/ch1_alleys.json",
        "data/chapters/ch2_docks.json",
        "data/chapters/ch3_market.json",
        "data/chapters/ch4_ravine.json",
        "data/chapters/ch5_dojo.json",
        "data/chapters/ch6_fortress.json",
        "data/chapters/ch7_pagoda.json",
        "data/chapters/ch8_sanctum.json"
    };
    return kPaths;
}

} // namespace kurokiri
