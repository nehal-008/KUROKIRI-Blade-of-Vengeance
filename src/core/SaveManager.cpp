#include "core/SaveManager.hpp"

#include "core/Json.hpp"
#include <SDL2/SDL.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace kurokiri {

namespace {

std::string escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        unsigned char uc = static_cast<unsigned char>(c);
        switch (c) {
            case '"': out.append("\\\""); break;
            case '\\': out.append("\\\\"); break;
            case '\b': out.append("\\b"); break;
            case '\f': out.append("\\f"); break;
            case '\n': out.append("\\n"); break;
            case '\r': out.append("\\r"); break;
            case '\t': out.append("\\t"); break;
            default:
                if (uc >= 32 && uc <= 126) out.push_back(c);
                else out.push_back('?');
                break;
        }
    }
    return out;
}

std::string serializeSave(const SaveData& d) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    oss << "{\n";
    oss << "  \"version\": " << SaveManager::kSaveVersion << ",\n";
    oss << "  \"playerName\": \"" << escapeJson(d.playerName.empty() ? "Kenji" : d.playerName) << "\",\n";
    oss << "  \"difficulty\": \"" << difficultyToString(d.difficulty) << "\",\n";
    oss << "  \"lowestDifficultyPlayed\": \"" << difficultyToString(d.lowestDifficultyPlayed) << "\",\n";
    oss << "  \"chapterPath\": \"" << escapeJson(d.chapterPath) << "\",\n";
    oss << "  \"chapterIndex\": " << d.chapterIndex << ",\n";
    oss << "  \"hasCheckpoint\": " << (d.hasCheckpoint ? "true" : "false") << ",\n";
    oss << "  \"checkpointX\": " << d.checkpointX << ",\n";
    oss << "  \"checkpointY\": " << d.checkpointY << ",\n";

    oss << "  \"activatedShrines\": [";
    for (std::size_t i = 0; i < d.activatedShrines.size(); ++i) {
        if (i > 0) oss << ", ";
        oss << "{\"x\": " << d.activatedShrines[i].x << ", \"y\": " << d.activatedShrines[i].y << "}";
    }
    oss << "],\n";

    const auto& p = d.progression;
    oss << "  \"progression\": {\n";
    oss << "    \"ryo\": " << p.ryo << ",\n";
    oss << "    \"equippedSword\": " << static_cast<int>(p.equippedSword) << ",\n";
    oss << "    \"unlockedSwords\": ["
        << (p.unlockedSwords[0] ? "true" : "false") << ", "
        << (p.unlockedSwords[1] ? "true" : "false") << ", "
        << (p.unlockedSwords[2] ? "true" : "false") << ", "
        << (p.unlockedSwords[3] ? "true" : "false") << ", "
        << (p.unlockedSwords[4] ? "true" : "false") << "],\n";
    oss << "    \"kunaiLevel\": " << p.kunaiLevel << ",\n";
    oss << "    \"damageLevel\": " << p.damageLevel << ",\n";
    oss << "    \"postureLevel\": " << p.postureLevel << ",\n";
    oss << "    \"gourdLevel\": " << p.gourdLevel << ",\n";
    oss << "    \"claimedBossMask\": " << p.claimedBossMask << ",\n";
    oss << "    \"learnedMovesMask\": " << p.learnedMovesMask << ",\n";
    oss << "    \"shrineTutorialDone\": " << (p.shrineTutorialDone ? "true" : "false") << ",\n";
    oss << "    \"focusUnlocked\": " << (p.focusUnlocked ? "true" : "false") << ",\n";
    oss << "    \"healTutorialDone\": " << (p.healTutorialDone ? "true" : "false") << ",\n";
    oss << "    \"highestChapterIndex\": " << p.highestChapterIndex << ",\n";
    oss << "    \"bossHpBonus\": " << p.bossHpBonus << ",\n";
    oss << "    \"bossPostureBonus\": " << p.bossPostureBonus << ",\n";
    oss << "    \"bossKunaiBonus\": " << p.bossKunaiBonus << ",\n";
    oss << "    \"bossGourdBonus\": " << p.bossGourdBonus << ",\n";
    oss << "    \"bossDmgBonus\": " << p.bossDmgBonus << "\n";
    oss << "  },\n";

    const auto& s = d.stats;
    oss << "  \"stats\": {\n";
    oss << "    \"totalParries\": " << s.totalParries << ",\n";
    oss << "    \"totalExecutions\": " << s.totalExecutions << ",\n";
    oss << "    \"totalKills\": " << s.totalKills << ",\n";
    oss << "    \"totalDeaths\": " << s.totalDeaths << ",\n";
    oss << "    \"damageTaken\": " << s.damageTaken << ",\n";
    oss << "    \"totalTimeSec\": " << s.totalTimeSec << ",\n";
    oss << "    \"highestChapterUnlocked\": " << s.highestChapterUnlocked << "\n";
    oss << "  }\n";
    oss << "}\n";
    return oss.str();
}

} // namespace

SaveManager::SaveManager() {
    char* pref = SDL_GetPrefPath("Kurokiri", "BladeOfVengeance");
    if (pref) {
        baseDir_ = pref;
        SDL_free(pref);
    } else {
        baseDir_ = ".";
    }
}

void SaveManager::setBaseDir(const std::string& dir) {
    baseDir_ = dir.empty() ? "." : dir;
}

std::string SaveManager::slotPath(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kSlotCount) return "";
    fs::path p(baseDir_);
    p /= ("slot_" + std::to_string(slotIndex + 1) + ".json");
    return p.string();
}

bool SaveManager::saveSlot(int slotIndex, const SaveData& data) const {
    if (slotIndex < 0 || slotIndex >= kSlotCount) return false;
    std::string targetStr = slotPath(slotIndex);
    fs::path target(targetStr);
    fs::path tmp(targetStr + ".tmp");

    std::error_code ec;
    if (!baseDir_.empty()) {
        fs::create_directories(baseDir_, ec);
    }

    std::string payload = serializeSave(data);
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            fs::remove(tmp, ec);
            return false;
        }
    }

    fs::rename(tmp, target, ec);
    if (ec) {
        // Windows rename fallback if destination already exists
        ec.clear();
        fs::remove(target, ec);
        ec.clear();
        fs::rename(tmp, target, ec);
        if (ec) {
            fs::remove(tmp, ec);
            return false;
        }
    }
    return true;
}

bool SaveManager::loadSlot(int slotIndex, SaveData& outData) const {
    outData = SaveData{};
    if (slotIndex < 0 || slotIndex >= kSlotCount) return false;
    std::string path = slotPath(slotIndex);
    std::error_code ec;
    if (!fs::exists(path, ec)) return false;

    JsonValue root;
    std::string err;
    if (!JsonParser::parseFile(path, root, &err) || !root.isObject()) {
        return false;
    }

    int ver = root.get("version").asInt(-1);
    if (ver != kSaveVersion) {
        return false;
    }

    std::string chapterPath = root.get("chapterPath").asString();
    if (chapterPath.empty()) {
        return false;
    }

    outData.version = ver;
    outData.valid = true;
    outData.playerName = root.get("playerName").asStringOr("Kenji");
    if (outData.playerName.empty()) outData.playerName = "Kenji";
    outData.difficulty = stringToDifficulty(root.get("difficulty").asStringOr("ronin"));
    outData.lowestDifficultyPlayed = stringToDifficulty(root.get("lowestDifficultyPlayed").asStringOr(
        difficultyToString(outData.difficulty)));
    if (static_cast<int>(outData.lowestDifficultyPlayed) > static_cast<int>(outData.difficulty)) {
        outData.lowestDifficultyPlayed = outData.difficulty;
    }
    outData.chapterPath = chapterPath;
    outData.chapterIndex = std::clamp(root.get("chapterIndex").asInt(0), 0, 9);
    outData.hasCheckpoint = root.get("hasCheckpoint").asBool(false);
    outData.checkpointX = root.get("checkpointX").asFloat(0.0f);
    outData.checkpointY = root.get("checkpointY").asFloat(0.0f);

    const auto& shArr = root.get("activatedShrines");
    if (shArr.isArray()) {
        for (const auto& item : shArr.asArray()) {
            if (item.isObject()) {
                outData.activatedShrines.push_back({item.get("x").asFloat(0.0f), item.get("y").asFloat(0.0f)});
            }
        }
    }

    PlayerProgression& p = outData.progression;
    p = PlayerProgression{};
    p.playerName = outData.playerName;
    p.difficulty = outData.difficulty;
    p.lowestDifficultyPlayed = outData.lowestDifficultyPlayed;
    p.focusGainMul = getDifficultyConfig(outData.difficulty).focusGainMul;

    const auto& pj = root.get("progression");
    if (pj.isObject()) {
        p.ryo = std::max(0, pj.get("ryo").asInt(35));
        int swIdx = std::clamp(pj.get("equippedSword").asInt(0), 0, static_cast<int>(SwordId::Count) - 1);
        p.equippedSword = static_cast<SwordId>(swIdx);
        const auto& uArr = pj.get("unlockedSwords");
        if (uArr.isArray()) {
            for (std::size_t i = 0; i < 5 && i < uArr.size(); ++i) {
                p.unlockedSwords[i] = uArr.at(i).asBool(i == 0);
            }
        }
        p.unlockedSwords[0] = true;
        if (!p.unlockedSwords[swIdx]) p.equippedSword = SwordId::Murasame;

        p.kunaiLevel = std::clamp(pj.get("kunaiLevel").asInt(0), 0, 2);
        p.damageLevel = std::clamp(pj.get("damageLevel").asInt(0), 0, 3);
        p.postureLevel = std::clamp(pj.get("postureLevel").asInt(0), 0, 2);
        p.gourdLevel = std::clamp(pj.get("gourdLevel").asInt(0), 0, 2);
        p.claimedBossMask = static_cast<uint32_t>(std::max(0.0, pj.get("claimedBossMask").asDouble(0.0)));
        p.learnedMovesMask = static_cast<uint32_t>(std::max(0.0, pj.get("learnedMovesMask").asDouble(0.0)));
        p.shrineTutorialDone = pj.get("shrineTutorialDone").asBool(false);
        p.focusUnlocked = pj.get("focusUnlocked").asBool(false);
        p.healTutorialDone = pj.get("healTutorialDone").asBool(false);
        p.highestChapterIndex = std::clamp(pj.get("highestChapterIndex").asInt(0), 0, 9);
        p.bossHpBonus = std::clamp(pj.get("bossHpBonus").asInt(0), 0, 200);
        p.bossPostureBonus = math::clamp(pj.get("bossPostureBonus").asFloat(0.0f), 0.0f, 200.0f);
        p.bossKunaiBonus = std::clamp(pj.get("bossKunaiBonus").asInt(0), 0, 20);
        p.bossGourdBonus = std::clamp(pj.get("bossGourdBonus").asInt(0), 0, 10);
        p.bossDmgBonus = math::clamp(pj.get("bossDmgBonus").asFloat(0.0f), 0.0f, 2.0f);
    }

    CampaignStats& s = outData.stats;
    s = CampaignStats{};
    const auto& sj = root.get("stats");
    if (sj.isObject()) {
        s.totalParries = std::max(0, sj.get("totalParries").asInt(0));
        s.totalExecutions = std::max(0, sj.get("totalExecutions").asInt(0));
        s.totalKills = std::max(0, sj.get("totalKills").asInt(0));
        s.totalDeaths = std::max(0, sj.get("totalDeaths").asInt(0));
        s.damageTaken = std::max(0, sj.get("damageTaken").asInt(0));
        s.totalTimeSec = std::max(0.0f, sj.get("totalTimeSec").asFloat(0.0f));
        s.highestChapterUnlocked = std::clamp(sj.get("highestChapterUnlocked").asInt(0), 0, 9);
    }

    return true;
}

bool SaveManager::deleteSlot(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kSlotCount) return false;
    std::string path = slotPath(slotIndex);
    std::error_code ec;
    fs::remove(path + ".tmp", ec);
    ec.clear();
    if (!fs::exists(path, ec)) return true;
    return fs::remove(path, ec) && !ec;
}

SaveSlotSummary SaveManager::inspectSlot(int slotIndex) const {
    SaveSlotSummary sum;
    if (slotIndex < 0 || slotIndex >= kSlotCount) return sum;
    std::error_code ec;
    if (!fs::exists(slotPath(slotIndex), ec)) return sum;
    sum.exists = true;
    SaveData data;
    if (!loadSlot(slotIndex, data)) {
        sum.corrupt = true;
        return sum;
    }
    sum.playerName = data.playerName;
    sum.chapterIndex = data.chapterIndex;
    sum.difficulty = data.difficulty;
    sum.lowestDifficultyPlayed = data.lowestDifficultyPlayed;
    sum.totalTimeSec = data.stats.totalTimeSec;
    return sum;
}

} // namespace kurokiri
