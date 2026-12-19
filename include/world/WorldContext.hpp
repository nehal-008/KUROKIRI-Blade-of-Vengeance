#pragma once

#include "core/Types.hpp"
#include <functional>
#include <string>

namespace kurokiri {

class AudioManager;
class Camera2D;
class Entity;
class HitboxManager;
class InputManager;
class ParticleSystem;
class ResourceManager;
class TileMap;
enum class ProjectileKind;

struct WorldContext {
    TileMap* tileMap = nullptr;
    ParticleSystem* particles = nullptr;
    Camera2D* camera = nullptr;
    AudioManager* audio = nullptr;
    ResourceManager* resources = nullptr;
    HitboxManager* hitboxes = nullptr;
    InputManager* input = nullptr;

    Entity* player = nullptr;
    PlayerProgression* progression = nullptr;
    float* hitstopTimer = nullptr;
    bool isTutorialChapter = false;
    bool bossArenaActive = false;
    float arenaMinX = 0.0f;
    float arenaMaxX = 0.0f;

    std::function<void(ProjectileKind, Vec2 pos, Vec2 vel, int dmg, float postureDmg, bool fromPlayer)> spawnProjectile;
    std::function<void(const std::string& cutsceneId)> triggerCutscene;
    std::function<void(bool targetKilled, Entity* victim)> onExecutionComplete;
    std::function<void(Vec2 pos, const std::string& text, Color col)> spawnFloatingText;
    std::function<void(const std::string& eventName)> onTutorialEvent;
    std::function<bool(Vec2 origin, Direction facing, bool preferHigh, Vec2& outTarget)> findRangedTarget;
    std::function<bool(Vec2 origin, Direction facing, float maxDx, float maxDy, Vec2& outTarget)> findEnemyBehind;

    void requestHitstop(float seconds) const {
        if (hitstopTimer && seconds > *hitstopTimer) {
            *hitstopTimer = seconds;
        }
    }
};

} // namespace kurokiri
