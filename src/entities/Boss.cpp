#include "entities/Boss.hpp"

#include "core/AudioManager.hpp"
#include "entities/Projectile.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <cmath>

namespace kurokiri {

Boss::Boss(EnemyArchetype bossType) : Enemy(bossType) {
    cfg_.cellW = 80;
    cfg_.cellH = 64;
    cfg_.hitboxSize = {22.0f, 38.0f};
    cfg_.aggroRange = 360.0f;
    cfg_.hasPoise = true;
    cfg_.canBlock = true;

    switch (bossType) {
        case EnemyArchetype::BossTatsuya:
            id_ = "boss_tatsuya";
            displayName_ = "HERMIT TATSUYA";
            subtitle_ = "Trial Master of the Blade";
            cfg_.spritePath = "assets/sprites/boss_tatsuya.png";
            cfg_.maxHp = 210;
            cfg_.maxPosture = 95.0f;
            cfg_.moveSpeed = 84.0f;
            cfg_.preferredRange = 42.0f;
            cfg_.attackDamage = 15;
            cfg_.attackPostureDmg = 24.0f;
            cfg_.attackReach = 40.0f;
            cfg_.ryoReward = 110;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossGoro:
            id_ = "boss_goro";
            displayName_ = "GORO SATO";
            subtitle_ = "The Iron Hook Enforcer";
            cfg_.spritePath = "assets/sprites/boss_goro.png";
            cfg_.maxHp = 320;
            cfg_.maxPosture = 130.0f;
            cfg_.moveSpeed = 86.0f;
            cfg_.preferredRange = 44.0f;
            cfg_.attackDamage = 24;
            cfg_.attackPostureDmg = 38.0f;
            cfg_.attackReach = 42.0f;
            cfg_.ryoReward = 130;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossJin:
            id_ = "boss_jin";
            displayName_ = "CAPTAIN JIN";
            subtitle_ = "Tide-Breaker Enforcer";
            cfg_.spritePath = "assets/sprites/boss_jin.png";
            cfg_.maxHp = 330;
            cfg_.maxPosture = 115.0f;
            cfg_.moveSpeed = 122.0f;
            cfg_.preferredRange = 42.0f;
            cfg_.attackDamage = 18;
            cfg_.attackPostureDmg = 26.0f;
            cfg_.attackReach = 38.0f;
            cfg_.ryoReward = 145;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossKagero:
            id_ = "boss_kagero";
            displayName_ = "KAGERO HAYATE";
            subtitle_ = "Mist-Fang Assassin";
            cfg_.spritePath = "assets/sprites/boss_kagero.png";
            cfg_.maxHp = 350;
            cfg_.maxPosture = 125.0f;
            cfg_.moveSpeed = 138.0f;
            cfg_.preferredRange = 42.0f;
            cfg_.attackDamage = 19;
            cfg_.attackPostureDmg = 28.0f;
            cfg_.attackReach = 38.0f;
            cfg_.ryoReward = 160;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossKuma:
            id_ = "boss_kuma";
            displayName_ = "KUMA BO";
            subtitle_ = "Mountain-Breaker Brute";
            cfg_.spritePath = "assets/sprites/boss_kuma.png";
            cfg_.maxHp = 430;
            cfg_.maxPosture = 155.0f;
            cfg_.moveSpeed = 76.0f;
            cfg_.preferredRange = 46.0f;
            cfg_.attackDamage = 26;
            cfg_.attackPostureDmg = 42.0f;
            cfg_.attackReach = 46.0f;
            cfg_.ryoReward = 175;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossDaichi:
            id_ = "boss_daichi";
            displayName_ = "SENSEI DAICHI";
            subtitle_ = "The Fallen Disciple";
            cfg_.spritePath = "assets/sprites/boss_daichi.png";
            cfg_.maxHp = 440;
            cfg_.maxPosture = 150.0f;
            cfg_.moveSpeed = 110.0f;
            cfg_.preferredRange = 46.0f;
            cfg_.attackDamage = 23;
            cfg_.attackPostureDmg = 34.0f;
            cfg_.attackReach = 44.0f;
            cfg_.ryoReward = 190;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossTetsuo:
            id_ = "boss_tetsuo";
            displayName_ = "TETSUO ODA";
            subtitle_ = "Crimson Bastion Warden";
            cfg_.spritePath = "assets/sprites/boss_tetsuo.png";
            cfg_.maxHp = 490;
            cfg_.maxPosture = 175.0f;
            cfg_.moveSpeed = 84.0f;
            cfg_.preferredRange = 48.0f;
            cfg_.attackDamage = 28;
            cfg_.attackPostureDmg = 44.0f;
            cfg_.attackReach = 48.0f;
            cfg_.ryoReward = 215;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossAkane:
            id_ = "boss_akane";
            displayName_ = "LADY AKANE";
            subtitle_ = "Scarlet Viper Commander";
            cfg_.spritePath = "assets/sprites/boss_akane.png";
            cfg_.maxHp = 520;
            cfg_.maxPosture = 170.0f;
            cfg_.moveSpeed = 132.0f;
            cfg_.preferredRange = 44.0f;
            cfg_.attackDamage = 24;
            cfg_.attackPostureDmg = 34.0f;
            cfg_.attackReach = 44.0f;
            cfg_.ryoReward = 240;
            maxPhases_ = 2;
            break;

        case EnemyArchetype::BossKurogane:
        default:
            id_ = "boss_kurogane";
            displayName_ = "LORD KUROGANE";
            subtitle_ = "Syndicate Master";
            cfg_.spritePath = "assets/sprites/boss_kurogane.png";
            cfg_.maxHp = 620;
            cfg_.maxPosture = 210.0f;
            cfg_.moveSpeed = 114.0f;
            cfg_.preferredRange = 48.0f;
            cfg_.attackDamage = 26;
            cfg_.attackPostureDmg = 38.0f;
            cfg_.attackReach = 48.0f;
            cfg_.ryoReward = 300;
            maxPhases_ = 3;
            break;
    }
    cfg_.ryoReward = getBossRewardSpec(bossType).ryoReward;
    applyConfigStats();
}

void Boss::init(ResourceManager& resources) {
    Enemy::init(resources);
    spriteFootOffsetY_ = 3;
}

void Boss::checkPhaseTransition(WorldContext& world) {
    if (!alive_) return;
    float frac = static_cast<float>(hp_) / std::max(1, maxHp_);
    int prevPhase = phase_;

    if (maxPhases_ == 2 && phase_ == 1 && frac <= 0.55f) {
        phase_ = 2;
    } else if (maxPhases_ == 3) {
        if (phase_ == 1 && frac <= 0.65f) phase_ = 2;
        else if (phase_ == 2 && frac <= 0.28f) phase_ = 3;
    }

    if (phase_ != prevPhase) {
        staggered_ = false;
        posture_ = 0.0f;
        invincibleTimer_ = 0.65f;
        if (world.particles) {
            world.particles->spawnShockwaveRing(center(), 54.0f, {255, 55, 75, 240}, 0.42f);
            world.particles->spawnEmberBurst(center(), 24);
        }
        if (world.camera) world.camera->addTrauma(0.65f);
        if (world.audio) world.audio->playSound("assets/audio/sfx_thunder.wav");

        if (cfg_.archetype == EnemyArchetype::BossKurogane && phase_ == 2 &&
            !triggeredMidCutscene_ && world.triggerCutscene) {
            triggeredMidCutscene_ = true;
            world.triggerCutscene("ch8_boss_phase2");
        }
    }
}

void Boss::onHurt(int damage, float postureDmg, Vec2 knockback,
                  bool breaksGuard, WorldContext& world) {
    Enemy::onHurt(damage, postureDmg, knockback * 0.45f, breaksGuard, world);
    checkPhaseTransition(world);
}

void Boss::onExecuted(int damage, WorldContext& world) {
    // Bosses take massive lethal-feeling execution chunk + phase check instead of instant 1-shot if high HP
    int bossExecDmg = std::max(damage, static_cast<int>(maxHp_ * 0.28f));
    Enemy::onExecuted(bossExecDmg, world);
    checkPhaseTransition(world);
}

void Boss::decideAttackPattern(WorldContext& world) {
    bool wasCounter = isCounterAttack_;
    Enemy::decideAttackPattern(world);
    subHitsFired_ = 0;
    ++patternIdx_;

    float speedMul = (phase_ == 1) ? 0.90f : (phase_ == 2 ? 0.76f : 0.65f);
    float dist = world.player ? std::abs(world.player->center().x - center().x) : 40.0f;

    switch (cfg_.archetype) {
        case EnemyArchetype::BossTatsuya:
            if (patternIdx_ % 3 == 0) currentPattern_ = BossPattern::HeavySlam;
            else if (dist > 70.0f) currentPattern_ = BossPattern::DashLunge;
            else currentPattern_ = BossPattern::Combo2;
            break;

        case EnemyArchetype::BossGoro:
            if (patternIdx_ % 3 == 0) currentPattern_ = BossPattern::HeavySlam;
            else if (dist > 65.0f || patternIdx_ % 2 == 0) currentPattern_ = BossPattern::DashLunge;
            else currentPattern_ = BossPattern::Combo2;
            break;

        case EnemyArchetype::BossJin:
            if (dist > 85.0f && patternIdx_ % 2 == 0) currentPattern_ = BossPattern::KunaiFan;
            else if (patternIdx_ % 3 == 0) currentPattern_ = BossPattern::DashLunge;
            else currentPattern_ = BossPattern::Combo3;
            break;

        case EnemyArchetype::BossKagero:
            if (dist > 85.0f && patternIdx_ % 2 == 0) currentPattern_ = BossPattern::KunaiFan;
            else if (phase_ >= 2 && patternIdx_ % 3 == 0) currentPattern_ = BossPattern::ShadowBackstab;
            else currentPattern_ = BossPattern::Combo3;
            break;

        case EnemyArchetype::BossKuma:
            if (patternIdx_ % 2 == 0) currentPattern_ = BossPattern::HeavySlam;
            else if (dist > 70.0f) currentPattern_ = BossPattern::DashLunge;
            else currentPattern_ = BossPattern::Combo2;
            break;

        case EnemyArchetype::BossDaichi:
            if (dist > 70.0f || patternIdx_ % 3 == 1) currentPattern_ = BossPattern::DashLunge;
            else if (phase_ >= 2 && patternIdx_ % 3 == 0) currentPattern_ = BossPattern::CrimsonWaveSlash;
            else currentPattern_ = BossPattern::Combo3;
            break;

        case EnemyArchetype::BossTetsuo:
            if (patternIdx_ % 3 == 0) currentPattern_ = BossPattern::HeavySlam;
            else if (phase_ >= 2 && patternIdx_ % 2 == 0) currentPattern_ = BossPattern::CrimsonWaveSlash;
            else currentPattern_ = BossPattern::Combo2;
            break;

        case EnemyArchetype::BossAkane:
            if (phase_ >= 2 && patternIdx_ % 3 == 0) currentPattern_ = BossPattern::Flurry4;
            else if (dist > 80.0f || patternIdx_ % 2 == 0) currentPattern_ = BossPattern::CrimsonWaveSlash;
            else if (phase_ >= 2 && patternIdx_ % 3 == 1) currentPattern_ = BossPattern::ShadowBackstab;
            else currentPattern_ = BossPattern::Combo3;
            break;

        case EnemyArchetype::BossKurogane:
        default:
            if (phase_ == 3 && patternIdx_ % 3 == 0) currentPattern_ = BossPattern::Flurry4;
            else if (phase_ >= 2 && patternIdx_ % 4 == 1) currentPattern_ = BossPattern::ShadowBackstab;
            else if (phase_ >= 2 && (dist > 75.0f || patternIdx_ % 3 == 2)) currentPattern_ = BossPattern::CrimsonWaveSlash;
            else if (patternIdx_ % 2 == 0) currentPattern_ = BossPattern::DashLunge;
            else currentPattern_ = BossPattern::Combo3;
            break;
    }

    switch (currentPattern_) {
        case BossPattern::Combo2:
            activeWindupTime_ = 0.36f * speedMul;
            activeAttackTime_ = 0.42f;
            activeRecoverTime_ = 0.34f * speedMul;
            break;
        case BossPattern::Combo3:
            activeWindupTime_ = 0.34f * speedMul;
            activeAttackTime_ = 0.60f;
            activeRecoverTime_ = 0.36f * speedMul;
            break;
        case BossPattern::HeavySlam:
            currentAttackParryable_ = false;
            currentAttackUnblockable_ = true;
            activeWindupTime_ = 0.56f * speedMul;
            activeAttackTime_ = 0.32f;
            activeRecoverTime_ = 0.44f * speedMul;
            activeDamage_ = cfg_.attackDamage + 12;
            activeReach_ = cfg_.attackReach + 12.0f;
            break;
        case BossPattern::DashLunge:
            activeWindupTime_ = 0.34f * speedMul;
            activeAttackTime_ = 0.28f;
            activeRecoverTime_ = 0.34f * speedMul;
            activeReach_ = cfg_.attackReach + 10.0f;
            break;
        case BossPattern::KunaiFan:
            activeWindupTime_ = 0.32f * speedMul;
            activeAttackTime_ = 0.28f;
            activeRecoverTime_ = 0.34f * speedMul;
            break;
        case BossPattern::CrimsonWaveSlash:
            activeWindupTime_ = 0.40f * speedMul;
            activeAttackTime_ = 0.28f;
            activeRecoverTime_ = 0.38f * speedMul;
            break;
        case BossPattern::ShadowBackstab:
            if (world.player) {
                if (world.particles) world.particles->spawnDust(center(), 10, 50.0f);
                float off = (world.player->facing() == Direction::Right) ? -28.0f : 28.0f;
                float nx = world.player->center().x + off;
                float minX = 24.0f;
                float maxX = world.tileMap ? world.tileMap->worldWidth() - 48.0f : 1800.0f;
                if (world.bossArenaActive && world.arenaMaxX > world.arenaMinX) {
                    minX = world.arenaMinX + 4.0f;
                    maxX = std::max(minX, world.arenaMaxX - size_.x - 4.0f);
                }
                pos_.x = math::clamp(nx, minX, maxX);
                facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
                if (world.particles) world.particles->spawnEmberBurst(center(), 10);
            }
            activeWindupTime_ = 0.30f * speedMul;
            activeAttackTime_ = 0.32f;
            activeRecoverTime_ = 0.34f * speedMul;
            break;
        case BossPattern::Flurry4:
            activeWindupTime_ = 0.34f;
            activeAttackTime_ = 0.80f;
            activeRecoverTime_ = 0.42f;
            break;
    }
    activeWindupTime_ = std::max(0.16f, activeWindupTime_ * enemyWindupMul_);
    if (wasCounter) {
        activeWindupTime_ *= 0.74f;
    }
}

void Boss::onAttackActive(WorldContext& world) {
    if (attackHitboxSpawned_) return;
    attackHitboxSpawned_ = true;

    float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
    if (currentPattern_ == BossPattern::KunaiFan) {
        if (world.spawnProjectile) {
            Vec2 sp{center().x + dir * 10.0f, center().y - 4.0f};
            world.spawnProjectile(ProjectileKind::Kunai, sp, {dir * 240.0f, 0.0f}, 12, 16.0f, false);
            world.spawnProjectile(ProjectileKind::Kunai, sp, {dir * 225.0f, -45.0f}, 12, 16.0f, false);
            world.spawnProjectile(ProjectileKind::Kunai, sp, {dir * 225.0f, 35.0f}, 12, 16.0f, false);
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_bow.wav");
        return;
    }

    if (currentPattern_ == BossPattern::CrimsonWaveSlash) {
        if (world.spawnProjectile) {
            Vec2 sp{center().x + dir * 14.0f, center().y - 2.0f};
            world.spawnProjectile(ProjectileKind::CrimsonWave, sp, {dir * 205.0f, 0.0f}, 18, 28.0f, false);
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
        return;
    }

    if (currentPattern_ == BossPattern::DashLunge) {
        vel_.x = dir * 270.0f;
        if (world.particles) world.particles->spawnDust({center().x, bounds().bottom()}, 7, 50.0f);
    } else if (currentPattern_ == BossPattern::HeavySlam) {
        vel_.x = dir * 80.0f;
        if (world.camera) world.camera->addTrauma(0.55f);
        if (world.particles) {
            world.particles->spawnShockwaveRing({center().x + dir * 22.0f, bounds().bottom()},
                                                38.0f, {255, 110, 50, 230}, 0.30f);
            world.particles->spawnEmberBurst({center().x + dir * 20.0f, bounds().bottom() - 4.0f}, 14);
        }
        if (cfg_.archetype == EnemyArchetype::BossTetsuo && phase_ >= 2 && world.spawnProjectile) {
            world.spawnProjectile(ProjectileKind::CrimsonWave, {center().x + 14.0f, center().y},
                                  {180.0f, 0.0f}, 16, 22.0f, false);
            world.spawnProjectile(ProjectileKind::CrimsonWave, {center().x - 14.0f, center().y},
                                  {-180.0f, 0.0f}, 16, 22.0f, false);
        }
    } else {
        vel_.x = dir * 90.0f;
    }

    AttackFrameData data;
    data.damage = activeDamage_;
    data.postureDamage = activePostureDmg_;
    data.chipPostureOnBlock = activePostureDmg_ * 0.72f;
    data.knockbackX = dir * 120.0f;
    data.knockbackY = -50.0f;
    data.parryable = currentAttackParryable_;
    data.breaksGuard = currentAttackUnblockable_;
    data.hitstopSec = currentAttackUnblockable_ ? 0.08f : 0.05f;
    data.shakeTrauma = currentAttackUnblockable_ ? 0.50f : 0.25f;

    emitMeleeHitbox(world, data, activeReach_, 36.0f);
    if (world.audio) {
        world.audio->playSound(currentAttackUnblockable_ ? "assets/audio/sfx_slash_heavy.wav" : "assets/audio/sfx_slash1.wav");
    }
}

void Boss::onAttackTick(float dt, WorldContext& world) {
    Enemy::onAttackTick(dt, world);

    auto fireFollowup = [&](float triggerTime, const char* sfx, float reachBonus) {
        if (stateTimer_ >= triggerTime) {
            currentAttackId_ = world.hitboxes ? world.hitboxes->nextAttackId() : currentAttackId_ + 1;
            if (world.player) {
                facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
            }
            float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
            vel_.x = dir * 115.0f;
            AttackFrameData data{activeDamage_, activePostureDmg_ * 0.85f, activePostureDmg_ * 0.6f,
                                 dir * 110.0f, -40.0f, true, false, false, false, false, false, 0.048f, 0.24f};
            emitMeleeHitbox(world, data, activeReach_ + reachBonus, 36.0f);
            animator_.play("attack", true);
            if (world.audio) world.audio->playSound(sfx);
            return true;
        }
        return false;
    };

    if (currentPattern_ == BossPattern::Combo2 && subHitsFired_ == 0 && fireFollowup(0.22f, "assets/audio/sfx_slash2.wav", 4.0f)) {
        subHitsFired_ = 1;
    } else if (currentPattern_ == BossPattern::Combo3) {
        if (subHitsFired_ == 0 && fireFollowup(0.21f, "assets/audio/sfx_slash2.wav", 2.0f)) subHitsFired_ = 1;
        else if (subHitsFired_ == 1 && fireFollowup(0.42f, "assets/audio/sfx_slash_heavy.wav", 8.0f)) subHitsFired_ = 2;
    } else if (currentPattern_ == BossPattern::Flurry4) {
        if (subHitsFired_ == 0 && fireFollowup(0.19f, "assets/audio/sfx_slash2.wav", 4.0f)) subHitsFired_ = 1;
        else if (subHitsFired_ == 1 && fireFollowup(0.39f, "assets/audio/sfx_slash1.wav", 6.0f)) subHitsFired_ = 2;
        else if (subHitsFired_ == 2 && fireFollowup(0.59f, "assets/audio/sfx_slash_heavy.wav", 10.0f)) subHitsFired_ = 3;
    }
}

void Boss::update(float dt, WorldContext& world) {
    Enemy::update(dt, world);
    if (!scriptedControl_ && alive_ && phase_ >= 2 && world.particles) {
        constexpr float kPhaseEmberInterval = 0.10f;
        phaseEmberTimer_ += dt;
        int spawned = 0;
        while (phaseEmberTimer_ >= kPhaseEmberInterval && spawned < 4) {
            phaseEmberTimer_ -= kPhaseEmberInterval;
            world.particles->spawnEmberBurst({center().x, bounds().bottom() - 8.0f}, 1);
            ++spawned;
        }
    } else {
        phaseEmberTimer_ = 0.0f;
    }
}

void Boss::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    Color tint{255, 255, 255, 255};
    if (phase_ == 2) tint = {255, 225, 225, 255};
    else if (phase_ >= 3) tint = {255, 185, 195, 255};
    renderSprite(renderer, camera, tint);

    if (!alive_ || !renderer) return;
    // Still render telegraph glint and staggered execution seal
    if (aiState_ == EnemyAIState::Windup && effectsTex_) {
        int col = currentAttackUnblockable_ ? 1 : 0;
        SDL_Rect src{col * 32, 32, 32, 32};
        float pulse = 0.85f + 0.35f * std::sin(animClock_ * 28.0f);
        float gx = center().x + (facing_ == Direction::Right ? 14.0f : -14.0f);
        float gy = pos_.y - 6.0f;
        float sz = 22.0f * pulse;
        Rect wr{gx - sz * 0.5f, gy - sz * 0.5f, sz, sz};
        SDL_Rect dst = camera.worldRectToScreen(wr);
        SDL_RenderCopy(renderer, effectsTex_.get(), &src, &dst);
    }
    if (staggered_ && effectsTex_) {
        int frame = 2 + (static_cast<int>(animClock_ * 9.0f) % 3);
        SDL_Rect src{frame * 32, 32, 32, 32};
        Rect wr{center().x - 11.0f, pos_.y - 26.0f, 22.0f, 22.0f};
        SDL_Rect dst = camera.worldRectToScreen(wr);
        SDL_RenderCopy(renderer, effectsTex_.get(), &src, &dst);
    }
}

} // namespace kurokiri
