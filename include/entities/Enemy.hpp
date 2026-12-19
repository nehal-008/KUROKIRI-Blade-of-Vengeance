#pragma once

#include "combat/HitboxManager.hpp"
#include "entities/Entity.hpp"
#include <cstdint>
#include <string>

namespace kurokiri {

enum class EnemyAIState {
    Patrol,
    Approach,
    Retreat,
    Windup,
    Attack,
    Recover,
    Block,
    Staggered,
    Hurt,
    Dead
};

struct EnemyConfig {
    EnemyArchetype archetype = EnemyArchetype::FootSoldier;
    std::string spritePath = "assets/sprites/enemy_thug.png";
    int cellW = 64;
    int cellH = 48;
    Vec2 hitboxSize{14.0f, 30.0f};
    int maxHp = 60;
    float maxPosture = 65.0f;
    float moveSpeed = 68.0f;
    float aggroRange = 175.0f;
    float preferredRange = 28.0f;
    float minRange = 0.0f;
    float windupTime = 0.42f;
    float attackTime = 0.22f;
    float recoverTime = 0.50f;
    int attackDamage = 15;
    float attackPostureDmg = 24.0f;
    float attackReach = 30.0f;
    bool hasPoise = false;
    bool canBlock = false;
    bool isRanged = false;
    int ryoReward = 25;
};

class Enemy : public Entity {
public:
    explicit Enemy(EnemyArchetype archetype);
    virtual void init(ResourceManager& resources);

    bool isEnemy() const override { return true; }
    EnemyArchetype archetype() const { return cfg_.archetype; }
    EnemyAIState aiState() const { return aiState_; }
    int ryoReward() const { return cfg_.ryoReward; }

    bool isBlocking(Direction incomingFrom) const override;
    void onHurt(int damage, float postureDmg, Vec2 knockback,
                bool breaksGuard, WorldContext& world) override;
    void onBlocked(float chipPosture, Vec2 knockback, WorldContext& world) override;
    void onHitByProjectile(int damage, float postureDmg, Vec2 knockback, WorldContext& world);
    void onParried(Entity* defender, float posturePenalty, WorldContext& world) override;
    void onExecuted(int damage, WorldContext& world) override;

    void update(float dt, WorldContext& world) override;
    void render(SDL_Renderer* renderer, const Camera2D& camera) const override;

    void setSpawnAnchor(Vec2 anchor) { pos_ = anchor; spawnAnchor_ = anchor; }
    void setPatrolRange(float r) { patrolRange_ = r; }
    void applyDifficulty(const DifficultyConfig& cfg);
    void setFlashbackWeakened() {
        cfg_.maxHp = 38;
        hp_ = 38;
        cfg_.maxPosture = 35.0f;
        maxPosture_ = 35.0f;
        cfg_.canBlock = false;
        cfg_.attackDamage = 10;
        cfg_.windupTime = 0.52f;
    }
    void setTutorialSparrer(bool preferBlock) {
        cfg_.maxHp = 135;
        hp_ = 135;
        cfg_.maxPosture = 50.0f;
        maxPosture_ = 50.0f;
        cfg_.attackDamage = 7;
        cfg_.windupTime = 0.52f;
        cfg_.recoverTime = 0.55f;
        cfg_.canBlock = preferBlock;
        cfg_.ryoReward = 8;
    }
    bool isAlerted() const { return alerted_; }
    void setAlerted(bool a) { alerted_ = a; }
    void retreatOutsideArena(float maxRightX);

    bool isTrainingDoll() const { return isTrainingDoll_; }
    const std::string& dollRole() const { return dollRole_; }
    float windupProgress() const {
        if (aiState_ != EnemyAIState::Windup || activeWindupTime_ <= 0.001f) return 0.0f;
        return stateTimer_ / activeWindupTime_;
    }
    bool isAttackUnblockable() const { return currentAttackUnblockable_; }
    bool isFirstRoundGuidedDone() const { return firstRoundGuidedDone_; }
    void setFirstRoundGuidedDone(bool done) { firstRoundGuidedDone_ = done; }
    void resetDollForRetry(WorldContext* world = nullptr);

protected:
    void applyConfigStats();
    virtual void setupAnimations();
    virtual void decideAttackPattern(WorldContext& world);
    virtual void onWindupStart(WorldContext& world);
    virtual void onAttackActive(WorldContext& world);
    virtual void onAttackTick(float dt, WorldContext& world);

    void enterAIState(EnemyAIState next, WorldContext& world);
    void emitMeleeHitbox(WorldContext& world, const AttackFrameData& data, float reach, float height = 28.0f);

    EnemyConfig cfg_;
    EnemyAIState aiState_ = EnemyAIState::Patrol;
    float stateTimer_ = 0.0f;
    float decisionCooldown_ = 0.0f;

    Vec2 spawnAnchor_{};
    float patrolRange_ = 64.0f;
    int patrolDir_ = 1;
    bool alerted_ = false;

    // Active attack pattern properties
    bool currentAttackParryable_ = true;
    bool currentAttackUnblockable_ = false;
    bool attackHitboxSpawned_ = false;
    uint32_t currentAttackId_ = 0;
    float activeWindupTime_ = 0.4f;
    float activeAttackTime_ = 0.22f;
    float activeRecoverTime_ = 0.5f;
    int activeDamage_ = 15;
    float activePostureDmg_ = 22.0f;
    float activeReach_ = 30.0f;
    int consecutiveHitsTaken_ = 0;
    float reactiveHitResetTimer_ = 0.0f;
    float counterDelay_ = 0.0f;
    float guardCooldown_ = 0.0f;
    bool isCounterAttack_ = false;

    bool isTrainingDoll_ = false;
    bool difficultyApplied_ = false;
    float enemyWindupMul_ = 1.0f;
    std::string dollRole_;
    float reviveTimer_ = 0.0f;
    bool firstRoundGuidedDone_ = false;

    TexturePtr effectsTex_;
    float animClock_ = 0.0f;
};

} // namespace kurokiri
