#pragma once

#include "entities/Enemy.hpp"
#include <string>

namespace kurokiri {

enum class BossPattern {
    Combo2,
    Combo3,
    HeavySlam,
    DashLunge,
    KunaiFan,
    CrimsonWaveSlash,
    ShadowBackstab,
    Flurry4
};

class Boss : public Enemy {
public:
    explicit Boss(EnemyArchetype bossType);
    void init(ResourceManager& resources) override;

    bool isBoss() const override { return true; }
    const std::string& displayName() const { return displayName_; }
    const std::string& subtitle() const { return subtitle_; }
    int phase() const { return phase_; }
    int maxPhases() const { return maxPhases_; }

    void onHurt(int damage, float postureDmg, Vec2 knockback,
                bool breaksGuard, WorldContext& world) override;
    void onExecuted(int damage, WorldContext& world) override;

    void update(float dt, WorldContext& world) override;
    void render(SDL_Renderer* renderer, const Camera2D& camera) const override;

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
    void onAttackTick(float dt, WorldContext& world) override;

private:
    void checkPhaseTransition(WorldContext& world);

    std::string displayName_;
    std::string subtitle_;
    int phase_ = 1;
    int maxPhases_ = 2;
    int patternIdx_ = 0;
    BossPattern currentPattern_ = BossPattern::Combo2;
    int subHitsFired_ = 0;
    bool triggeredMidCutscene_ = false;
    float phaseEmberTimer_ = 0.0f;
};

} // namespace kurokiri
