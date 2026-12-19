#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace kurokiri {

inline constexpr int VIRTUAL_WIDTH = 480;
inline constexpr int VIRTUAL_HEIGHT = 270;
inline constexpr int TILE_SIZE = 16;
inline constexpr float FIXED_DT = 1.0f / 60.0f;
inline constexpr float kFocusPerBlock = 100.0f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }

    float length() const { return std::sqrt(x * x + y * y); }
    float lengthSq() const { return x * x + y * y; }
    Vec2 normalized() const {
        float l = length();
        return (l > 1e-5f) ? Vec2{x / l, y / l} : Vec2{0.0f, 0.0f};
    }
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr Rect() = default;
    constexpr Rect(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}

    float left() const { return x; }
    float right() const { return x + w; }
    float top() const { return y; }
    float bottom() const { return y + h; }
    Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }

    bool intersects(const Rect& o) const {
        return x < o.x + o.w && x + w > o.x && y < o.y + o.h && y + h > o.y;
    }
};

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;

    constexpr Color() = default;
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}
};

enum class Direction : int {
    Left = -1,
    Right = 1
};

enum class GameAction {
    MoveLeft,
    MoveRight,
    Jump,
    Down,
    LightAttack,
    HeavyAttack,
    Iaijutsu,
    ParryBlock,
    Dash,
    Execute,
    Heal,
    ThrowKunai,
    OpenShop,
    AdvanceDialogue,
    Pause,
    SkipCutscene,
    Confirm,
    Cancel,
    MenuUp,
    MenuDown,
    ToggleControlsHelp,
    Count
};

enum class SwordId : int {
    Murasame = 0,
    KuroganeBane = 1,
    Hayabusa = 2,
    KitsuneBi = 3,
    TenguKiri = 4,
    Count
};

struct SwordSpec {
    SwordId id = SwordId::Murasame;
    const char* name = "Murasame";
    const char* subtitle = "Rain-Tempered Steel";
    const char* perk = "Balanced blade and steady posture.";
    int cost = 0;
    float damageMul = 1.0f;
    float postureMul = 1.0f;
    float speedMul = 1.0f;
    float staminaMul = 1.0f;
    float reachBonus = 0.0f;
    float parryPostureBonus = 0.0f;
    int lifestealOnFinish = 0;
    bool iaijutsuWave = false;
    Color trailColor{185, 225, 255, 255};
};

inline const SwordSpec& getSwordSpec(SwordId id) {
    static const SwordSpec kSwords[] = {
        {SwordId::Murasame, "MURASAME", "Rain-Tempered Steel",
         "Balanced damage, speed, and reach.",
         0, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, false, {185, 225, 255, 255}},
        {SwordId::KuroganeBane, "KUROGANE-BANE", "Obsidian Heavy Blade",
         "+35% Damage, +30% Posture Break, +8px Reach.",
         140, 1.35f, 1.30f, 0.90f, 1.10f, 8.0f, 6.0f, 0, false, {255, 165, 65, 255}},
        {SwordId::Hayabusa, "HAYABUSA", "Wind-Walker Edge",
         "+22% Attack Speed, -30% Dash/Iaijutsu Stamina.",
         160, 1.05f, 1.0f, 1.22f, 0.70f, 2.0f, 4.0f, 0, false, {110, 245, 215, 255}},
        {SwordId::KitsuneBi, "KITSUNE-BI", "Crimson Foxfire",
         "+40% Parry Posture Dmg, +8 HP on Riposte/Exec.",
         220, 1.15f, 1.15f, 1.08f, 0.95f, 4.0f, 22.0f, 8, false, {255, 85, 115, 255}},
        {SwordId::TenguKiri, "TENGU-KIRI", "Celestial Demon-Slayer",
         "+35% Dmg, +15% Speed, Iaijutsu fires Shockwave.",
         320, 1.35f, 1.25f, 1.15f, 0.85f, 6.0f, 12.0f, 5, true, {215, 145, 255, 255}},
    };
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(SwordId::Count)) idx = 0;
    return kSwords[idx];
}

enum class CombatMoveBit : uint32_t {
    LightSlash       = 1u << 0,
    TripleCombo      = 1u << 1,
    HeavyBreak       = 1u << 2,
    ParryRiposte     = 1u << 3,
    KunaiThrow       = 1u << 4,
    IaijutsuDash     = 1u << 5,
    DodgeDash        = 1u << 6,
    UnblockableEvade = 1u << 7
};

enum class Difficulty : int {
    Beginner = 0,
    Ronin = 1,
    Impossible = 2
};

struct DifficultyConfig {
    Difficulty id = Difficulty::Ronin;
    const char* label = "RONIN";
    float focusGainMul = 1.00f;
    float enemyHpMul = 1.00f;
    float enemyDmgMul = 1.00f;
    float enemyPostureMul = 1.00f;
    float enemyWindupMul = 1.00f;
    float parryWindowSec = 0.165f;
    int healAmount = 38;
    float bossRyoMul = 1.00f;
};

inline const DifficultyConfig& getDifficultyConfig(Difficulty d) {
    static const DifficultyConfig kConfigs[] = {
        {Difficulty::Beginner,   "BEGINNER",   1.40f, 0.78f, 0.70f, 0.85f, 1.15f, 0.210f, 46, 1.15f},
        {Difficulty::Ronin,      "RONIN",      1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 0.165f, 38, 1.00f},
        {Difficulty::Impossible, "IMPOSSIBLE", 0.80f, 1.20f, 1.25f, 1.15f, 0.92f, 0.125f, 30, 1.30f},
    };
    int idx = static_cast<int>(d);
    if (idx < 0 || idx > 2) idx = 1;
    return kConfigs[idx];
}

inline std::string difficultyToString(Difficulty d) {
    switch (d) {
        case Difficulty::Beginner: return "beginner";
        case Difficulty::Impossible: return "impossible";
        case Difficulty::Ronin:
        default: return "ronin";
    }
}

inline Difficulty stringToDifficulty(const std::string& s) {
    if (s == "beginner") return Difficulty::Beginner;
    if (s == "impossible") return Difficulty::Impossible;
    return Difficulty::Ronin;
}

struct PlayerProgression {
    std::string playerName = "Kenji";
    int ryo = 35; // Starting purse so players can stock kunai or save for blades
    SwordId equippedSword = SwordId::Murasame;
    bool unlockedSwords[5] = {true, false, false, false, false};
    int kunaiLevel = 0;   // +3 max kunai per level (up to 2 -> max 12)
    int damageLevel = 0;  // +15% damage per level (up to 3)
    int postureLevel = 0; // +25 max posture per level (up to 2)
    int gourdLevel = 0;   // +1 max Focus block per level (up to 2, unlocked in Ch III+)

    uint32_t claimedBossMask = 0;
    uint32_t learnedMovesMask = 0;
    bool shrineTutorialDone = false;
    bool focusUnlocked = false;
    bool healTutorialDone = false;
    int highestChapterIndex = 0;
    Difficulty difficulty = Difficulty::Ronin;
    Difficulty lowestDifficultyPlayed = Difficulty::Ronin;
    float focusGainMul = 1.0f; // Driven by DifficultyConfig
    int bossHpBonus = 0;
    float bossPostureBonus = 0.0f;
    int bossKunaiBonus = 0;
    int bossGourdBonus = 0;
    float bossDmgBonus = 0.0f;

    void setDifficulty(Difficulty d) {
        difficulty = d;
        if (static_cast<int>(d) < static_cast<int>(lowestDifficultyPlayed)) {
            lowestDifficultyPlayed = d;
        }
        focusGainMul = getDifficultyConfig(d).focusGainMul;
    }

    bool hasMove(CombatMoveBit m) const {
        return (learnedMovesMask & static_cast<uint32_t>(m)) != 0u;
    }
    bool learnMove(CombatMoveBit m) {
        uint32_t bit = static_cast<uint32_t>(m);
        bool fresh = (learnedMovesMask & bit) == 0u;
        learnedMovesMask |= bit;
        return fresh;
    }
    int learnedMoveCount() const {
        int count = 0;
        for (int i = 0; i < 8; ++i) {
            if ((learnedMovesMask & (1u << i)) != 0u) ++count;
        }
        return count;
    }

    int maxHp() const { return 100 + bossHpBonus; }
    int maxKunai() const { return 6 + kunaiLevel * 3 + bossKunaiBonus; }
    int maxFocusBlocks(bool young) const { return young ? 1 : (2 + gourdLevel + bossGourdBonus); }
    int maxGourds(bool young) const { return maxFocusBlocks(young); }
    float maxPosture() const { return 100.0f + postureLevel * 25.0f + bossPostureBonus; }
    float damageBonusMul() const { return 1.0f + damageLevel * 0.15f + bossDmgBonus; }
    const SwordSpec& activeSword() const { return getSwordSpec(equippedSword); }
};

enum class ChapterTheme {
    Flashback,
    Alley,
    Docks,
    Market,
    Ravine,
    Dojo,
    Fortress,
    Pagoda,
    Sanctum
};

enum class EnemyArchetype {
    FootSoldier,
    Archer,
    Gunner,
    ArmoredBrute,
    DualAssassin,
    BossTatsuya,
    BossGoro,
    BossJin,
    BossKagero,
    BossKuma,
    BossDaichi,
    BossTetsuo,
    BossAkane,
    BossKurogane
};

struct BossRewardSpec {
    int bitIndex = 0;
    int ryoReward = 100;
    const char* relicLabel = "";
    int hpBonus = 0;
    float postureBonus = 0.0f;
    int kunaiBonus = 0;
    int gourdBonus = 0;
    float dmgBonus = 0.0f;
};

inline const BossRewardSpec& getBossRewardSpec(EnemyArchetype bossType) {
    static const BossRewardSpec kDefault{0, 80, "DOJO MASTER SEAL (+10 MAX HP)", 10, 0.0f, 0, 0, 0.0f};
    static const BossRewardSpec kSpecs[] = {
        {0, 80,  "DOJO MASTER SEAL (+10 MAX HP)",      10,  0.0f, 0, 0, 0.0f},  // BossTatsuya
        {1, 100, "IRON CREST (+10 MAX HP)",            10,  0.0f, 0, 0, 0.0f},  // BossGoro
        {2, 120, "TIDE-BREAKER SEAL (+15 POSTURE)",     0, 15.0f, 0, 0, 0.0f},  // BossJin
        {3, 140, "MIST-FANG POUCH (+2 MAX KUNAI)",      0,  0.0f, 2, 0, 0.0f},  // BossKagero
        {4, 160, "MOUNTAIN HIDE (+15 MAX HP)",         15,  0.0f, 0, 0, 0.0f},  // BossKuma
        {5, 180, "SACRED VESSEL (+1 MAX FOCUS)",       0,  0.0f, 0, 1, 0.0f},  // BossDaichi
        {6, 200, "BASTION CORE (+20 POSTURE)",          0, 20.0f, 0, 0, 0.0f},  // BossTetsuo
        {7, 235, "SCARLET EDGE (+15% BLADE DMG)",       0,  0.0f, 0, 0, 0.15f}, // BossAkane
        {8, 350, "KUROGANE SEAL (+20 HP & +15% DMG)",  20,  0.0f, 0, 0, 0.15f}, // BossKurogane
    };
    int idx = static_cast<int>(bossType) - static_cast<int>(EnemyArchetype::BossTatsuya);
    if (idx < 0 || idx >= 9) return kDefault;
    return kSpecs[idx];
}

inline int applyBossReward(EnemyArchetype bossType, PlayerProgression& prog,
                           bool* outRelicUnlocked = nullptr, float ryoMul = 1.0f) {
    const BossRewardSpec& spec = getBossRewardSpec(bossType);
    uint32_t mask = (1u << spec.bitIndex);
    bool firstTime = (prog.claimedBossMask & mask) == 0u;
    int baseRyo = firstTime ? spec.ryoReward : std::max(25, spec.ryoReward / 2);
    int awardedRyo = std::max(1, static_cast<int>(std::round(baseRyo * ryoMul)));
    prog.ryo += awardedRyo;
    if (firstTime) {
        prog.claimedBossMask |= mask;
        prog.bossHpBonus += spec.hpBonus;
        prog.bossPostureBonus += spec.postureBonus;
        prog.bossKunaiBonus += spec.kunaiBonus;
        prog.bossGourdBonus += spec.gourdBonus;
        prog.bossDmgBonus += spec.dmgBonus;
    }
    if (outRelicUnlocked) *outRelicUnlocked = firstTime;
    return awardedRyo;
}

enum class PortraitEmotion : int {
    Calm = 0,
    Angry = 1,
    Shocked = 2,
    Injured = 3,
    Smirk = 4
};

struct CampaignStats {
    int totalParries = 0;
    int totalExecutions = 0;
    int totalKills = 0;
    int totalDeaths = 0;
    int damageTaken = 0;
    float totalTimeSec = 0.0f;
    int highestChapterUnlocked = 0;
};

namespace math {

inline float clamp(float v, float lo, float hi) {
    return std::max(lo, std::min(v, hi));
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float easeOutCubic(float t) {
    t = clamp(t, 0.0f, 1.0f);
    float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}

inline float easeInOutQuad(float t) {
    t = clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 2.0f * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f;
}

inline float applyEasing(const std::string& name, float t) {
    if (name == "easeOut") return easeOutCubic(t);
    if (name == "easeInOut") return easeInOutQuad(t);
    return clamp(t, 0.0f, 1.0f);
}

} // namespace math

inline std::string themeToString(ChapterTheme t) {
    switch (t) {
        case ChapterTheme::Flashback: return "flashback";
        case ChapterTheme::Alley: return "alley";
        case ChapterTheme::Docks: return "docks";
        case ChapterTheme::Market: return "market";
        case ChapterTheme::Ravine: return "ravine";
        case ChapterTheme::Dojo: return "dojo";
        case ChapterTheme::Fortress: return "fortress";
        case ChapterTheme::Pagoda: return "pagoda";
        case ChapterTheme::Sanctum: return "sanctum";
    }
    return "alley";
}

inline ChapterTheme stringToTheme(const std::string& s) {
    if (s == "flashback") return ChapterTheme::Flashback;
    if (s == "docks") return ChapterTheme::Docks;
    if (s == "market") return ChapterTheme::Market;
    if (s == "ravine") return ChapterTheme::Ravine;
    if (s == "dojo") return ChapterTheme::Dojo;
    if (s == "fortress") return ChapterTheme::Fortress;
    if (s == "pagoda") return ChapterTheme::Pagoda;
    if (s == "sanctum") return ChapterTheme::Sanctum;
    return ChapterTheme::Alley;
}

} // namespace kurokiri
