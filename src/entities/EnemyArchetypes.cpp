#include "entities/EnemyArchetypes.hpp"

#include "core/AudioManager.hpp"
#include "entities/Projectile.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <algorithm>
#include <cmath>

namespace kurokiri {

FootSoldier::FootSoldier() : Enemy(EnemyArchetype::FootSoldier) {
    cfg_.spritePath = "assets/sprites/enemy_thug.png";
    cfg_.cellW = 64;
    cfg_.cellH = 48;
    cfg_.hitboxSize = {14.0f, 30.0f};
    cfg_.maxHp = 85;
    cfg_.maxPosture = 75.0f;
    cfg_.moveSpeed = 88.0f;
    cfg_.aggroRange = 170.0f;
    cfg_.preferredRange = 32.0f;
    cfg_.windupTime = 0.34f;
    cfg_.attackTime = 0.38f;
    cfg_.recoverTime = 0.34f;
    cfg_.attackDamage = 19;
    cfg_.attackPostureDmg = 26.0f;
    cfg_.attackReach = 32.0f;
    cfg_.canBlock = true;
    cfg_.ryoReward = 10;
    applyConfigStats();
}

void FootSoldier::decideAttackPattern(WorldContext& world) {
    Enemy::decideAttackPattern(world);
    secondHitFired_ = false;
    ++comboMode_;
    if (comboMode_ % 2 == 0) {
        // 2-hit lunging sword combo
        activeWindupTime_ = 0.32f;
        activeAttackTime_ = 0.42f;
        activeRecoverTime_ = 0.36f;
    } else {
        // Fast single step-slash
        activeWindupTime_ = 0.34f;
        activeAttackTime_ = 0.22f;
        activeRecoverTime_ = 0.30f;
    }
}

void FootSoldier::onAttackActive(WorldContext& world) {
    float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
    if (!attackHitboxSpawned_) {
        attackHitboxSpawned_ = true;
        vel_.x = dir * 95.0f;
        if (world.audio) world.audio->playSound("assets/audio/sfx_slash1.wav", 0.75f);
    }
    AttackFrameData data{activeDamage_, activePostureDmg_, activePostureDmg_ * 0.7f,
                         dir * 105.0f, -40.0f, true, false, false, false, false, false, 0.045f, 0.22f};
    emitMeleeHitbox(world, data, activeReach_);
}

void FootSoldier::onAttackTick(float /*dt*/, WorldContext& world) {
    if (!secondHitFired_ && stateTimer_ >= 0.02f && stateTimer_ <= std::min(activeAttackTime_ * 0.55f, 0.14f)) {
        onAttackActive(world);
    }
    if ((comboMode_ % 2 == 0) && stateTimer_ >= 0.21f && stateTimer_ <= 0.32f) {
        if (!secondHitFired_) {
            secondHitFired_ = true;
            currentAttackId_ = world.hitboxes ? world.hitboxes->nextAttackId() : currentAttackId_ + 1;
            if (world.player) {
                facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
            }
            float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
            vel_.x = dir * 115.0f;
            animator_.play("attack", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash2.wav", 0.8f);
        }
        float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
        AttackFrameData data{activeDamage_ + 3, activePostureDmg_, activePostureDmg_ * 0.75f,
                             dir * 120.0f, -45.0f, true, false, false, false, false, false, 0.05f, 0.25f};
        emitMeleeHitbox(world, data, activeReach_ + 4.0f);
    }
}

RangedEnemy::RangedEnemy(bool isGunner)
    : Enemy(isGunner ? EnemyArchetype::Gunner : EnemyArchetype::Archer), isGunner_(isGunner) {
    cfg_.spritePath = isGunner ? "assets/sprites/enemy_gunner.png" : "assets/sprites/enemy_archer.png";
    cfg_.cellW = 64;
    cfg_.cellH = 48;
    cfg_.hitboxSize = {14.0f, 30.0f};
    cfg_.maxHp = isGunner ? 80 : 65;
    cfg_.maxPosture = isGunner ? 60.0f : 50.0f;
    cfg_.moveSpeed = isGunner ? 78.0f : 72.0f;
    cfg_.aggroRange = 205.0f;
    cfg_.preferredRange = 160.0f;
    cfg_.minRange = 76.0f;
    cfg_.windupTime = isGunner ? 0.50f : 0.42f;
    cfg_.attackTime = isGunner ? 0.26f : 0.44f;
    cfg_.recoverTime = isGunner ? 0.72f : 0.62f;
    cfg_.attackDamage = isGunner ? 26 : 16;
    cfg_.attackPostureDmg = isGunner ? 36.0f : 22.0f;
    cfg_.isRanged = true;
    cfg_.ryoReward = isGunner ? 15 : 12;
    applyConfigStats();
}

void RangedEnemy::decideAttackPattern(WorldContext& world) {
    Enemy::decideAttackPattern(world);
    secondShotFired_ = false;
    if (isGunner_ && world.player && std::abs(world.player->center().x - center().x) < 75.0f) {
        // Quick evasive back-hop before shooting!
        float away = (world.player->center().x >= center().x) ? -1.0f : 1.0f;
        vel_.x = away * 175.0f;
        vel_.y = -110.0f;
    }
}

void RangedEnemy::onAttackActive(WorldContext& world) {
    if (attackHitboxSpawned_) return;
    attackHitboxSpawned_ = true;

    if (world.spawnProjectile) {
        float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
        Vec2 spawnPos{center().x + dir * 10.0f, center().y - 3.0f};
        float speed = isGunner_ ? 360.0f : 240.0f;
        Vec2 vel{dir * speed, 0.0f};
        if (world.player) {
            Vec2 d = world.player->center() - spawnPos;
            if (d.x * dir > 8.0f && std::abs(d.y) > 10.0f) {
                float maxDy = std::max(24.0f, std::abs(d.x)) * 1.15f;
                d.y = math::clamp(d.y, -maxDy, maxDy);
                if (d.lengthSq() > 1.0f) vel = d.normalized() * speed;
            }
        }
        ProjectileKind kind = isGunner_ ? ProjectileKind::Bullet : ProjectileKind::Arrow;
        world.spawnProjectile(kind, spawnPos, vel,
                              cfg_.attackDamage, cfg_.attackPostureDmg, false);
    }
    if (world.audio) {
        world.audio->playSound(isGunner_ ? "assets/audio/sfx_gun.wav" : "assets/audio/sfx_bow.wav");
    }
}

void RangedEnemy::onAttackTick(float dt, WorldContext& world) {
    Enemy::onAttackTick(dt, world);
    // Archers fire a rapid 2nd follow-up arrow!
    if (!isGunner_ && !secondShotFired_ && stateTimer_ >= 0.22f) {
        secondShotFired_ = true;
        if (world.player) {
            facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
        }
        if (world.spawnProjectile) {
            float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
            Vec2 spawnPos{center().x + dir * 10.0f, center().y - 5.0f};
            Vec2 vel{dir * 255.0f, -18.0f};
            if (world.player) {
                Vec2 d = world.player->center() - spawnPos;
                if (d.x * dir > 8.0f && std::abs(d.y) > 10.0f) {
                    float maxDy = std::max(24.0f, std::abs(d.x)) * 1.15f;
                    d.y = math::clamp(d.y, -maxDy, maxDy);
                    if (d.lengthSq() > 1.0f) vel = d.normalized() * 255.0f;
                }
            }
            world.spawnProjectile(ProjectileKind::Arrow, spawnPos,
                                  vel, cfg_.attackDamage, cfg_.attackPostureDmg, false);
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_bow.wav");
    }
}

ArmoredBrute::ArmoredBrute() : Enemy(EnemyArchetype::ArmoredBrute) {
    cfg_.spritePath = "assets/sprites/enemy_brute.png";
    cfg_.cellW = 80;
    cfg_.cellH = 64;
    cfg_.hitboxSize = {20.0f, 38.0f};
    cfg_.maxHp = 175;
    cfg_.maxPosture = 135.0f;
    cfg_.moveSpeed = 62.0f;
    cfg_.aggroRange = 170.0f;
    cfg_.preferredRange = 40.0f;
    cfg_.windupTime = 0.48f;
    cfg_.attackTime = 0.46f;
    cfg_.recoverTime = 0.44f;
    cfg_.attackDamage = 26;
    cfg_.attackPostureDmg = 42.0f;
    cfg_.attackReach = 40.0f;
    cfg_.hasPoise = true;
    cfg_.canBlock = true;
    cfg_.ryoReward = 20;
    applyConfigStats();
}

void ArmoredBrute::decideAttackPattern(WorldContext& world) {
    Enemy::decideAttackPattern(world);
    secondHitFired_ = false;
    ++swingCounter_;
    if (swingCounter_ % 3 == 0) {
        currentAttackParryable_ = false;
        currentAttackUnblockable_ = true;
        activeWindupTime_ = 0.60f;
        activeAttackTime_ = 0.30f;
        activeDamage_ = 36;
        activeReach_ = 48.0f;
    } else {
        // 2-hit heavy sweep combo!
        activeWindupTime_ = 0.44f;
        activeAttackTime_ = 0.48f;
        activeRecoverTime_ = 0.42f;
    }
}

void ArmoredBrute::onAttackActive(WorldContext& world) {
    Enemy::onAttackActive(world);
    if (currentAttackUnblockable_) {
        if (world.camera) world.camera->addTrauma(0.45f);
        if (world.particles) {
            world.particles->spawnDust({center().x, bounds().bottom()}, 12, 85.0f);
            world.particles->spawnShockwaveRing({center().x, bounds().bottom() - 4.0f},
                                                34.0f, {255, 85, 65, 220}, 0.28f);
        }
    }
}

void ArmoredBrute::onAttackTick(float dt, WorldContext& world) {
    Enemy::onAttackTick(dt, world);
    if (!currentAttackUnblockable_ && !secondHitFired_ && stateTimer_ >= 0.24f) {
        secondHitFired_ = true;
        currentAttackId_ = world.hitboxes ? world.hitboxes->nextAttackId() : currentAttackId_ + 1;
        float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
        vel_.x = dir * 110.0f;
        AttackFrameData data{activeDamage_ + 4, activePostureDmg_, activePostureDmg_ * 0.75f,
                             dir * 135.0f, -55.0f, true, false, false, false, false, false, 0.06f, 0.30f};
        emitMeleeHitbox(world, data, activeReach_ + 4.0f, 32.0f);
        animator_.play("attack", true);
        if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
    }
}

DualAssassin::DualAssassin() : Enemy(EnemyArchetype::DualAssassin) {
    cfg_.spritePath = "assets/sprites/enemy_assassin.png";
    cfg_.cellW = 64;
    cfg_.cellH = 48;
    cfg_.hitboxSize = {14.0f, 28.0f};
    cfg_.maxHp = 110;
    cfg_.maxPosture = 90.0f;
    cfg_.moveSpeed = 132.0f;
    cfg_.aggroRange = 175.0f;
    cfg_.preferredRange = 36.0f;
    cfg_.windupTime = 0.28f;
    cfg_.attackTime = 0.56f;
    cfg_.recoverTime = 0.30f;
    cfg_.attackDamage = 15;
    cfg_.attackPostureDmg = 22.0f;
    cfg_.attackReach = 32.0f;
    cfg_.canBlock = true;
    cfg_.ryoReward = 18;
    applyConfigStats();
}

void DualAssassin::decideAttackPattern(WorldContext& world) {
    Enemy::decideAttackPattern(world);
    hitStep_ = 0;
    ++patternCount_;
    kunaiThrowPattern_ = (patternCount_ % 3 == 0);

    if (kunaiThrowPattern_) {
        activeWindupTime_ = 0.28f;
        activeAttackTime_ = 0.24f;
        activeRecoverTime_ = 0.24f;
    } else if (patternCount_ % 2 == 0 && world.player) {
        if (world.particles) world.particles->spawnDust(center(), 8, 45.0f);
        float targetX = world.player->center().x +
            (pos_.x < world.player->position().x ? 26.0f : -26.0f);
        float minX = 24.0f;
        float maxX = world.tileMap ? world.tileMap->worldWidth() - 40.0f : 1800.0f;
        if (world.bossArenaActive && world.arenaMaxX > world.arenaMinX) {
            minX = world.arenaMinX + 4.0f;
            maxX = std::max(minX, world.arenaMaxX - size_.x - 4.0f);
        }
        pos_.x = math::clamp(targetX, minX, maxX);
        facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
        if (world.particles) world.particles->spawnDust(center(), 8, 45.0f);
    }
}

void DualAssassin::onAttackActive(WorldContext& world) {
    if (attackHitboxSpawned_) return;
    attackHitboxSpawned_ = true;

    float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
    if (kunaiThrowPattern_) {
        vel_.x = -dir * 120.0f; // Back-leap while throwing twin kunai!
        vel_.y = -90.0f;
        if (world.spawnProjectile) {
            Vec2 sp{center().x + dir * 8.0f, center().y - 3.0f};
            world.spawnProjectile(ProjectileKind::Kunai, sp, {dir * 270.0f, 0.0f}, 14, 18.0f, false);
            world.spawnProjectile(ProjectileKind::Kunai, sp, {dir * 255.0f, -35.0f}, 14, 18.0f, false);
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_bow.wav");
        return;
    }

    vel_.x = dir * 155.0f;
    AttackFrameData data{14, 22.0f, 15.0f, dir * 70.0f, -20.0f, true, false, false, false, false, false, 0.04f, 0.18f};
    emitMeleeHitbox(world, data, 32.0f);
    if (world.audio) world.audio->playSound("assets/audio/sfx_slash1.wav");
}

void DualAssassin::onAttackTick(float dt, WorldContext& world) {
    Enemy::onAttackTick(dt, world);
    if (kunaiThrowPattern_) return;

    auto fireSlash = [&](float time, const char* sfx, int dmg, float reach) {
        if (stateTimer_ >= time) {
            currentAttackId_ = world.hitboxes ? world.hitboxes->nextAttackId() : currentAttackId_ + 1;
            if (world.player) {
                facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
            }
            float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
            vel_.x = dir * 130.0f;
            AttackFrameData data{dmg, 24.0f, 16.0f, dir * 95.0f, -35.0f,
                                 true, false, false, false, false, false, 0.045f, 0.24f};
            emitMeleeHitbox(world, data, reach);
            animator_.play("attack", true);
            if (world.audio) world.audio->playSound(sfx);
            return true;
        }
        return false;
    };

    if (hitStep_ == 0 && fireSlash(0.17f, "assets/audio/sfx_slash2.wav", 15, 34.0f)) hitStep_ = 1;
    else if (hitStep_ == 1 && fireSlash(0.35f, "assets/audio/sfx_slash_heavy.wav", 18, 36.0f)) hitStep_ = 2;
}

TrainingDoll::TrainingDoll(const std::string& role) : Enemy(EnemyArchetype::FootSoldier) {
    isTrainingDoll_ = true;
    dollRole_ = role;
    cfg_.spritePath = "assets/sprites/enemy_doll.png";
    cfg_.cellW = 64;
    cfg_.cellH = 48;
    cfg_.hitboxSize = {14.0f, 30.0f};
    cfg_.maxHp = 100;
    cfg_.maxPosture = 50.0f;
    cfg_.aggroRange = 120.0f;
    cfg_.attackDamage = 5;
    cfg_.attackPostureDmg = 18.0f;
    cfg_.attackReach = 40.0f;
    cfg_.ryoReward = 0;
    patrolRange_ = 16.0f;

    if (role == "combo") {
        cfg_.moveSpeed = 38.0f;
        cfg_.preferredRange = 34.0f;
        cfg_.windupTime = 0.78f;
        cfg_.recoverTime = 0.95f;
        cfg_.canBlock = false;
    } else if (role == "guard") {
        cfg_.maxPosture = 45.0f; // 1 Heavy Slash (48 posture) cleanly staggers for Punish step!
        cfg_.moveSpeed = 40.0f;
        cfg_.preferredRange = 34.0f;
        cfg_.windupTime = 0.72f;
        cfg_.recoverTime = 0.85f;
        cfg_.canBlock = true;
    } else if (role == "parry") {
        cfg_.maxPosture = 75.0f; // Parry -> Riposte staggers reliably for Execution step!
        cfg_.moveSpeed = 72.0f;
        cfg_.preferredRange = 36.0f;
        cfg_.attackReach = 44.0f;
        cfg_.windupTime = 0.52f;
        cfg_.recoverTime = 0.62f;
        cfg_.canBlock = false;
    } else if (role == "unblockable") {
        cfg_.moveSpeed = 64.0f;
        cfg_.preferredRange = 38.0f;
        cfg_.windupTime = 0.72f;
        cfg_.recoverTime = 0.72f;
        cfg_.canBlock = false;
        cfg_.hasPoise = true;
    } else if (role == "kunai") {
        cfg_.aggroRange = 195.0f;
        cfg_.moveSpeed = 44.0f;
        cfg_.preferredRange = 135.0f;
        cfg_.windupTime = 0.92f;
        cfg_.recoverTime = 0.65f;
        cfg_.canBlock = false;
    } else { // "iaijutsu"
        cfg_.moveSpeed = 50.0f;
        cfg_.preferredRange = 46.0f;
        cfg_.windupTime = 0.72f;
        cfg_.recoverTime = 0.78f;
        cfg_.canBlock = false;
    }
    applyConfigStats();
}

void TrainingDoll::decideAttackPattern(WorldContext& world) {
    Enemy::decideAttackPattern(world);
    if (dollRole_ == "unblockable") {
        currentAttackParryable_ = false;
        currentAttackUnblockable_ = true;
        activeDamage_ = 9;
        activeReach_ = 40.0f;
    } else {
        currentAttackParryable_ = true;
        currentAttackUnblockable_ = false;
    }
}

void TrainingDoll::onAttackActive(WorldContext& world) {
    if (dollRole_ == "kunai") {
        if (attackHitboxSpawned_) return;
        attackHitboxSpawned_ = true;
        // Throws slow practice kunai from range so player can deflect or interrupt!
        if (world.spawnProjectile) {
            float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
            world.spawnProjectile(ProjectileKind::Kunai,
                                  {center().x + dir * 10.0f, center().y - 3.0f},
                                  {dir * 185.0f, 0.0f}, 6, 12.0f, false);
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_bow.wav");
        return;
    }

    Enemy::onAttackActive(world);
}

} // namespace kurokiri
