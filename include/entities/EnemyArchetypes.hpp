#pragma once

#include "entities/Enemy.hpp"

namespace kurokiri {

class FootSoldier : public Enemy {
public:
    FootSoldier();

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
    void onAttackTick(float dt, WorldContext& world) override;

private:
    int comboMode_ = 0;
    bool secondHitFired_ = false;
};

class RangedEnemy : public Enemy {
public:
    explicit RangedEnemy(bool isGunner);

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
    void onAttackTick(float dt, WorldContext& world) override;

private:
    bool isGunner_ = false;
    bool secondShotFired_ = false;
};

class ArmoredBrute : public Enemy {
public:
    ArmoredBrute();

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
    void onAttackTick(float dt, WorldContext& world) override;

private:
    int swingCounter_ = 0;
    bool secondHitFired_ = false;
};

class DualAssassin : public Enemy {
public:
    DualAssassin();

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
    void onAttackTick(float dt, WorldContext& world) override;

private:
    int hitStep_ = 0;
    int patternCount_ = 0;
    bool kunaiThrowPattern_ = false;
};

class TrainingDoll : public Enemy {
public:
    explicit TrainingDoll(const std::string& role);

protected:
    void decideAttackPattern(WorldContext& world) override;
    void onAttackActive(WorldContext& world) override;
};

} // namespace kurokiri
