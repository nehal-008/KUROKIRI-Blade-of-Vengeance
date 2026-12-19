#include "entities/Enemy.hpp"

#include "core/AudioManager.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <cmath>

namespace kurokiri {

Enemy::Enemy(EnemyArchetype archetype) {
    cfg_.archetype = archetype;
}

void Enemy::applyConfigStats() {
    size_ = cfg_.hitboxSize;
    maxHp_ = hp_ = cfg_.maxHp;
    maxPosture_ = cfg_.maxPosture;
    posture_ = 0.0f;
}

void Enemy::applyDifficulty(const DifficultyConfig& cfg) {
    if (isTrainingDoll_ || difficultyApplied_) return;
    difficultyApplied_ = true;
    enemyWindupMul_ = cfg.enemyWindupMul;
    cfg_.maxHp = std::max(1, static_cast<int>(std::round(cfg_.maxHp * cfg.enemyHpMul)));
    cfg_.maxPosture = std::max(10.0f, cfg_.maxPosture * cfg.enemyPostureMul);
    cfg_.attackDamage = std::max(1, static_cast<int>(std::round(cfg_.attackDamage * cfg.enemyDmgMul)));
    cfg_.windupTime = std::max(0.16f, cfg_.windupTime * cfg.enemyWindupMul);
    applyConfigStats();
}

void Enemy::init(ResourceManager& resources) {
    spriteSheet_ = resources.loadTexture(cfg_.spritePath);
    effectsTex_ = resources.loadTexture("assets/sprites/effects_projectiles.png");
    applyConfigStats();
    setupAnimations();
    animator_.play("idle", true);
}

void Enemy::resetDollForRetry(WorldContext* world) {
    alive_ = true;
    hp_ = maxHp_;
    posture_ = 0.0f;
    staggered_ = false;
    staggerTimer_ = 0.0f;
    consecutiveHitsTaken_ = 0;
    counterDelay_ = 0.0f;
    guardCooldown_ = 0.0f;
    isCounterAttack_ = false;
    decisionCooldown_ = 0.12f;
    reviveTimer_ = 0.0f;
    pos_ = spawnAnchor_;
    vel_ = {0.0f, 0.0f};
    facing_ = Direction::Left;
    aiState_ = EnemyAIState::Patrol;
    stateTimer_ = 0.0f;
    animator_.play("idle", true);
    if (world && world->particles) {
        world->particles->spawnDust({center().x, bounds().bottom()}, 8, 40.0f);
    }
}

void Enemy::retreatOutsideArena(float maxRightX) {
    if (!alive_) return;
    if (pos_.x + size_.x > maxRightX) {
        pos_.x = std::max(16.0f, maxRightX - size_.x - 8.0f);
    }
    vel_ = {0.0f, 0.0f};
    alerted_ = false;
    counterDelay_ = 0.0f;
    isCounterAttack_ = false;
    aiState_ = EnemyAIState::Patrol;
    stateTimer_ = 0.0f;
    animator_.play("idle", true);
}

void Enemy::setupAnimations() {
    int cw = cfg_.cellW;
    int ch = cfg_.cellH;
    animator_.addClip({"idle", 0, 0, 4, 0.18f, true, cw, ch});
    animator_.addClip({"run", 1, 0, 6, 0.10f, true, cw, ch});
    animator_.addClip({"windup", 2, 0, 3, 0.12f, false, cw, ch});
    animator_.addClip({"attack", 3, 0, 4, 0.075f, false, cw, ch});
    animator_.addClip({"block", 4, 0, 2, 0.12f, false, cw, ch});
    animator_.addClip({"stagger", 5, 0, 3, 0.14f, true, cw, ch});
    animator_.addClip({"hurt", 5, 0, 2, 0.11f, false, cw, ch});
    animator_.addClip({"death", 6, 0, 4, 0.14f, false, cw, ch});
}

bool Enemy::isBlocking(Direction incomingFrom) const {
    if (!alive_ || staggered_) return false;
    if (aiState_ != EnemyAIState::Block) return false;
    Direction requiredFacing = (incomingFrom == Direction::Right) ? Direction::Left : Direction::Right;
    return facing_ == requiredFacing;
}

void Enemy::onHurt(int damage, float postureDmg, Vec2 knockback,
                   bool breaksGuard, WorldContext& world) {
    if (!alive_) return;
    alerted_ = true;

    bool hadBlock = (aiState_ == EnemyAIState::Block && !breaksGuard);
    if (hadBlock) {
        onBlocked(postureDmg * 0.45f, knockback, world);
        return;
    }

    // Reactive anti-spam guard/counter when hit repeatedly without guard-break!
    ++consecutiveHitsTaken_;
    reactiveHitResetTimer_ = 1.35f;
    int threshold = isBoss() ? 2 : 1; // Normal enemies deflect on 2nd spam hit; Bosses on 3rd!
    if (cfg_.canBlock && !breaksGuard && !staggered_ &&
        aiState_ != EnemyAIState::Windup && aiState_ != EnemyAIState::Attack &&
        consecutiveHitsTaken_ > threshold) {
        consecutiveHitsTaken_ = 0;
        if (world.player) {
            facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
        }
        Entity::onBlocked(postureDmg * 0.2f, knockback * 0.3f, world);
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 14.0f}, "DEFLECT! COUNTER!", {255, 195, 75, 255});
        }
        // Immediately queue an aggressive counter-attack!
        counterDelay_ = isBoss() ? 0.12f : 0.16f;
        isCounterAttack_ = true;
        guardCooldown_ = isBoss() ? 1.35f : 1.90f;
        aiState_ = EnemyAIState::Block;
        stateTimer_ = 0.0f;
        animator_.play("block", true);
        return;
    }

    int finalDamage = staggered_ ? static_cast<int>(damage * 1.45f) : damage;
    hp_ = std::max(0, hp_ - finalDamage);
    posture_ = std::min(maxPosture_, posture_ + postureDmg);
    postureRegenDelay_ = 1.75f;
    hitFlashTimer_ = 0.14f;

    if (world.particles) {
        world.particles->spawnBloodBurst(center(), knockback, 12);
    }

    if (hp_ <= 0) {
        alive_ = false;
        staggered_ = false;
        aiState_ = EnemyAIState::Dead;
        vel_.x = knockback.x * 0.6f;
        animator_.play("death", true);
        return;
    }

    if (posture_ >= maxPosture_) {
        staggered_ = true;
        staggerTimer_ = 2.4f;
        posture_ = maxPosture_;
        aiState_ = EnemyAIState::Staggered;
        stateTimer_ = 0.0f;
        vel_.x = knockback.x * 0.5f;
        animator_.play("stagger", true);
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 16.0f}, "STAGGERED!", {255, 95, 105, 255});
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
        return;
    }

    bool poiseResists = cfg_.hasPoise &&
        (aiState_ == EnemyAIState::Approach || aiState_ == EnemyAIState::Windup ||
         aiState_ == EnemyAIState::Attack);
    if (!poiseResists && !staggered_) {
        vel_.x = knockback.x;
        vel_.y = std::min(vel_.y, knockback.y * 0.6f);
        aiState_ = EnemyAIState::Hurt;
        stateTimer_ = 0.0f;
        animator_.play("hurt", true);
    }
}

void Enemy::onBlocked(float chipPosture, Vec2 knockback, WorldContext& world) {
    Entity::onBlocked(chipPosture, knockback, world);
    if (!alive_) return;

    if (posture_ >= maxPosture_) {
        staggered_ = true;
        staggerTimer_ = 2.6f;
        posture_ = maxPosture_;
        counterDelay_ = 0.0f;
        isCounterAttack_ = false;
        aiState_ = EnemyAIState::Staggered;
        stateTimer_ = 0.0f;
        animator_.play("stagger", true);
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 16.0f}, "GUARD BROKEN!", {255, 95, 105, 255});
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
        return;
    }

    if (!isTrainingDoll_ && aiState_ == EnemyAIState::Block) {
        if (world.player) {
            facing_ = (world.player->center().x >= center().x) ? Direction::Right : Direction::Left;
        }
        if (counterDelay_ <= 0.0f) {
            counterDelay_ = isBoss() ? 0.14f : 0.18f;
        }
        isCounterAttack_ = true;
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 14.0f}, "BLOCKED! COUNTER!", {255, 200, 90, 255});
        }
    } else if (world.spawnFloatingText) {
        world.spawnFloatingText({center().x, pos_.y - 12.0f}, "BLOCKED", {220, 225, 240, 255});
    }
}

void Enemy::onHitByProjectile(int damage, float postureDmg, Vec2 knockback, WorldContext& world) {
    if (!alive_) return;
    bool wasWindup = (aiState_ == EnemyAIState::Windup && !currentAttackUnblockable_);
    if (wasWindup) {
        postureDmg += 16.0f;
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 14.0f}, "INTERRUPT!", {125, 245, 255, 255});
        }
        if (!isBoss() && !cfg_.hasPoise) {
            aiState_ = EnemyAIState::Hurt;
            stateTimer_ = 0.0f;
        }
    }
    onHurt(damage, postureDmg, knockback, false, world);
}

void Enemy::onParried(Entity* /*defender*/, float posturePenalty, WorldContext& world) {
    if (!alive_) return;
    posture_ = std::min(maxPosture_, posture_ + posturePenalty);
    postureRegenDelay_ = 2.6f;
    hitFlashTimer_ = 0.14f;
    vel_.x = (facing_ == Direction::Right ? -1.0f : 1.0f) * 90.0f;

    if (posture_ >= maxPosture_) {
        staggered_ = true;
        staggerTimer_ = 2.7f;
        posture_ = maxPosture_;
        aiState_ = EnemyAIState::Staggered;
        stateTimer_ = 0.0f;
        animator_.play("stagger", true);
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
    } else {
        aiState_ = EnemyAIState::Hurt;
        stateTimer_ = 0.0f;
        animator_.play("hurt", true);
    }
}

void Enemy::onExecuted(int damage, WorldContext& world) {
    Entity::onExecuted(damage, world);
    if (!alive_) {
        aiState_ = EnemyAIState::Dead;
    } else {
        aiState_ = EnemyAIState::Recover;
        stateTimer_ = 0.0f;
        decisionCooldown_ = 0.4f;
    }
}

void Enemy::decideAttackPattern(WorldContext& /*world*/) {
    currentAttackParryable_ = true;
    currentAttackUnblockable_ = false;
    activeWindupTime_ = cfg_.windupTime;
    if (isCounterAttack_) {
        activeWindupTime_ *= 0.72f;
        isCounterAttack_ = false;
    }
    activeAttackTime_ = cfg_.attackTime;
    activeRecoverTime_ = cfg_.recoverTime;
    activeDamage_ = cfg_.attackDamage;
    activePostureDmg_ = cfg_.attackPostureDmg;
    activeReach_ = cfg_.attackReach;
}

void Enemy::onWindupStart(WorldContext& world) {
    if (world.audio) {
        if (currentAttackUnblockable_) {
            world.audio->playSound("assets/audio/sfx_danger.wav", 0.85f);
        } else {
            world.audio->playSound("assets/audio/sfx_glint.wav", 0.65f);
        }
    }
}

void Enemy::emitMeleeHitbox(WorldContext& world, const AttackFrameData& data, float reach, float height) {
    if (!world.hitboxes) return;
    Vec2 c = center();
    Rect box{
        facing_ == Direction::Right ? c.x - 4.0f : c.x - reach + 4.0f,
        c.y - height * 0.5f,
        reach,
        height
    };
    world.hitboxes->addHitbox(currentAttackId_, this, false, box, facing_, data);
}

void Enemy::onAttackActive(WorldContext& world) {
    float dir = (facing_ == Direction::Right) ? 1.0f : -1.0f;
    if (!attackHitboxSpawned_) {
        attackHitboxSpawned_ = true;
        vel_.x = dir * 90.0f;
        if (world.audio) world.audio->playSound("assets/audio/sfx_slash1.wav", 0.7f);
    }

    AttackFrameData data;
    data.damage = activeDamage_;
    data.postureDamage = activePostureDmg_;
    data.chipPostureOnBlock = activePostureDmg_ * 0.7f;
    data.knockbackX = dir * 105.0f;
    data.knockbackY = -45.0f;
    data.parryable = currentAttackParryable_;
    data.breaksGuard = currentAttackUnblockable_;
    data.hitstopSec = currentAttackUnblockable_ ? 0.07f : 0.045f;
    data.shakeTrauma = currentAttackUnblockable_ ? 0.42f : 0.22f;

    emitMeleeHitbox(world, data, activeReach_);
}

void Enemy::onAttackTick(float /*dt*/, WorldContext& world) {
    if (stateTimer_ >= 0.02f && stateTimer_ <= std::min(activeAttackTime_ * 0.55f, 0.14f)) {
        onAttackActive(world);
    }
}

void Enemy::enterAIState(EnemyAIState next, WorldContext& world) {
    aiState_ = next;
    stateTimer_ = 0.0f;
    attackHitboxSpawned_ = false;

    switch (next) {
        case EnemyAIState::Patrol:
        case EnemyAIState::Approach:
        case EnemyAIState::Retreat:
            animator_.play("run");
            break;
        case EnemyAIState::Windup:
            decideAttackPattern(world);
            vel_.x = 0.0f;
            currentAttackId_ = world.hitboxes ? world.hitboxes->nextAttackId() : 1;
            animator_.play("windup", true);
            onWindupStart(world);
            break;
        case EnemyAIState::Attack:
            animator_.play("attack", true);
            break;
        case EnemyAIState::Recover:
            vel_.x = 0.0f;
            animator_.play("idle");
            break;
        case EnemyAIState::Block:
            vel_.x = 0.0f;
            animator_.play("block", true);
            break;
        case EnemyAIState::Staggered:
            vel_.x = 0.0f;
            animator_.play("stagger", true);
            break;
        case EnemyAIState::Dead:
            vel_.x = 0.0f;
            animator_.play("death", true);
            break;
        default:
            break;
    }
}

void Enemy::update(float dt, WorldContext& world) {
    animClock_ += dt;
    Entity::update(dt, world);
    if (scriptedControl_) return;

    if (!alive_) {
        vel_.x *= 0.85f;
        applyPhysicsAndMapCollision(dt, world.tileMap);
        animator_.update(dt);
        if (isTrainingDoll_) {
            reviveTimer_ += dt;
            if (reviveTimer_ >= 1.0f) {
                reviveTimer_ = 0.0f;
                alive_ = true;
                hp_ = maxHp_;
                posture_ = 0.0f;
                staggered_ = false;
                consecutiveHitsTaken_ = 0;
                pos_ = spawnAnchor_;
                vel_ = {0.0f, 0.0f};
                aiState_ = EnemyAIState::Patrol;
                animator_.play("idle", true);
                if (world.particles) {
                    world.particles->spawnDust({center().x, bounds().bottom()}, 8, 40.0f);
                }
                if (world.spawnFloatingText) {
                    world.spawnFloatingText({center().x, pos_.y - 12.0f}, "DOLL RESET", {215, 225, 240, 220});
                }
            }
        }
        return;
    }

    if (decisionCooldown_ > 0.0f) decisionCooldown_ -= dt;
    if (guardCooldown_ > 0.0f) guardCooldown_ -= dt;
    if (reactiveHitResetTimer_ > 0.0f) {
        reactiveHitResetTimer_ -= dt;
        if (reactiveHitResetTimer_ <= 0.0f) consecutiveHitsTaken_ = 0;
    }
    stateTimer_ += dt;

    if (staggered_) {
        aiState_ = EnemyAIState::Staggered;
        vel_.x *= 0.82f;
        applyPhysicsAndMapCollision(dt, world.tileMap);
        animator_.update(dt);
        return;
    } else if (aiState_ == EnemyAIState::Staggered) {
        enterAIState(EnemyAIState::Recover, world);
    }

    Entity* player = world.player;
    bool playerAlive = (player && player->isAlive());
    float distX = 9999.0f;
    float absDistX = 9999.0f;
    float absDistY = 9999.0f;
    if (player) {
        distX = player->center().x - center().x;
        absDistX = std::abs(distX);
        absDistY = std::abs(player->center().y - center().y);
    }

    switch (aiState_) {
        case EnemyAIState::Patrol: {
            float off = pos_.x - spawnAnchor_.x;
            if (off > patrolRange_) patrolDir_ = -1;
            else if (off < -patrolRange_) patrolDir_ = 1;
            vel_.x = patrolDir_ * cfg_.moveSpeed * 0.55f;
            facing_ = (patrolDir_ >= 0) ? Direction::Right : Direction::Left;
            animator_.play("run");

            bool withinTether = !isTrainingDoll_ ||
                (player && std::abs(player->center().x - spawnAnchor_.x) <= 110.0f);
            float maxAggroDy = cfg_.isRanged ? 120.0f : 68.0f;
            if (playerAlive && withinTether && absDistX <= cfg_.aggroRange && absDistY <= maxAggroDy) {
                alerted_ = true;
                enterAIState(EnemyAIState::Approach, world);
            }
            break;
        }

        case EnemyAIState::Approach: {
            if (!playerAlive) {
                enterAIState(EnemyAIState::Patrol, world);
                break;
            }
            if (isTrainingDoll_ && std::abs(player->center().x - spawnAnchor_.x) > 125.0f) {
                // Keep Doll strictly inside its designated Dojo bay
                enterAIState(EnemyAIState::Patrol, world);
                break;
            }
            facing_ = (distX >= 0.0f) ? Direction::Right : Direction::Left;

            if (isTrainingDoll_ && dollRole_ == "guard" && absDistX <= 95.0f && absDistY <= 52.0f) {
                enterAIState(EnemyAIState::Block, world);
                break;
            }

            // Skilled enemies proactively raise their guard against close-range light attack spam
            if (cfg_.canBlock && !isTrainingDoll_ && player->isAttackingLight() &&
                absDistX <= 62.0f && absDistY <= 48.0f && guardCooldown_ <= 0.0f) {
                guardCooldown_ = isBoss() ? 1.35f : 1.90f;
                counterDelay_ = 0.0f;
                enterAIState(EnemyAIState::Block, world);
                break;
            }

            if (cfg_.isRanged && absDistX < cfg_.minRange) {
                enterAIState(EnemyAIState::Retreat, world);
                break;
            }

            float maxAtkDy = cfg_.isRanged ? 135.0f : 52.0f;
            if (absDistX <= cfg_.preferredRange && absDistY <= maxAtkDy && decisionCooldown_ <= 0.0f) {
                enterAIState(EnemyAIState::Windup, world);
                break;
            }

            if (absDistX > cfg_.preferredRange * 0.85f) {
                float step = (distX >= 0.0f ? 1.0f : -1.0f) * cfg_.moveSpeed;
                if (isTrainingDoll_) {
                    float nextDist = (pos_.x + step * dt) - spawnAnchor_.x;
                    if (std::abs(nextDist) > 85.0f) step = 0.0f;
                }
                vel_.x = step;
                animator_.play(std::abs(step) > 1.0f ? "run" : "idle");
            } else {
                vel_.x = 0.0f;
                animator_.play("idle");
            }
            break;
        }

        case EnemyAIState::Retreat: {
            if (!playerAlive) {
                enterAIState(EnemyAIState::Patrol, world);
                break;
            }
            facing_ = (distX >= 0.0f) ? Direction::Right : Direction::Left;
            vel_.x = (distX >= 0.0f ? -1.0f : 1.0f) * cfg_.moveSpeed * 0.9f;
            animator_.play("run");
            if (absDistX >= cfg_.minRange + 28.0f || stateTimer_ >= 0.85f) {
                enterAIState(EnemyAIState::Windup, world);
            }
            break;
        }

        case EnemyAIState::Windup: {
            vel_.x *= 0.8f;
            float trackFrac = (isTrainingDoll_ && dollRole_ == "parry") ? 0.88f : 0.55f;
            if (playerAlive && stateTimer_ < activeWindupTime_ * trackFrac) {
                facing_ = (distX >= 0.0f) ? Direction::Right : Direction::Left;
            }
            if (stateTimer_ >= activeWindupTime_) {
                enterAIState(EnemyAIState::Attack, world);
            }
            break;
        }

        case EnemyAIState::Attack: {
            vel_.x *= 0.85f;
            onAttackTick(dt, world);
            if (stateTimer_ >= activeAttackTime_) {
                decisionCooldown_ = activeRecoverTime_;
                enterAIState(EnemyAIState::Recover, world);
            }
            break;
        }

        case EnemyAIState::Recover: {
            vel_.x *= 0.8f;
            if (cfg_.canBlock && !isTrainingDoll_ && playerAlive && player->isAttackingLight() &&
                absDistX <= 58.0f && absDistY <= 48.0f && guardCooldown_ <= 0.0f) {
                facing_ = (distX >= 0.0f) ? Direction::Right : Direction::Left;
                guardCooldown_ = isBoss() ? 1.35f : 1.90f;
                counterDelay_ = 0.0f;
                enterAIState(EnemyAIState::Block, world);
                break;
            }
            if (stateTimer_ >= activeRecoverTime_) {
                if (cfg_.canBlock && !isTrainingDoll_ && playerAlive && absDistX < 52.0f &&
                    guardCooldown_ <= 0.0f && (static_cast<int>(animClock_ * 10) % 2 == 0)) {
                    facing_ = (distX >= 0.0f) ? Direction::Right : Direction::Left;
                    guardCooldown_ = isBoss() ? 1.35f : 1.90f;
                    enterAIState(EnemyAIState::Block, world);
                } else {
                    enterAIState(EnemyAIState::Approach, world);
                }
            }
            break;
        }

        case EnemyAIState::Block: {
            vel_.x = 0.0f;
            if (isTrainingDoll_ && dollRole_ == "guard" && playerAlive && absDistX <= 105.0f) {
                // Keep guarding reliably until broken by Heavy / Iaijutsu!
                break;
            }
            if (counterDelay_ > 0.0f) {
                counterDelay_ -= dt;
                if (counterDelay_ <= 0.0f) {
                    enterAIState(EnemyAIState::Windup, world);
                    break;
                }
            } else if (stateTimer_ >= 0.45f) {
                enterAIState(EnemyAIState::Approach, world);
            }
            break;
        }

        case EnemyAIState::Hurt: {
            vel_.x *= 0.86f;
            if (stateTimer_ >= 0.19f) {
                enterAIState(EnemyAIState::Approach, world);
            }
            break;
        }

        case EnemyAIState::Staggered:
        case EnemyAIState::Dead:
            break;
    }

    applyPhysicsAndMapCollision(dt, world.tileMap);
    if (isTrainingDoll_) {
        pos_.x = math::clamp(pos_.x, spawnAnchor_.x - 88.0f, spawnAnchor_.x + 88.0f);
    }
    animator_.update(dt);
}

void Enemy::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    Entity::render(renderer, camera);
    if (!alive_ || !renderer) return;

    // Render floating health & posture mini-bars for non-boss damaged/alerted enemies
    if (!isBoss() && (hp_ < maxHp_ || posture_ > 1.0f)) {
        Vec2 barAnchor = camera.worldToScreen({center().x - 12.0f, pos_.y - 10.0f});
        float z = camera.zoom();
        int bw = static_cast<int>(24.0f * z);
        SDL_Rect bg{static_cast<int>(barAnchor.x), static_cast<int>(barAnchor.y), bw, static_cast<int>(5 * z)};
        SDL_SetRenderDrawColor(renderer, 15, 12, 20, 210);
        SDL_RenderFillRect(renderer, &bg);

        float hpFrac = static_cast<float>(hp_) / std::max(1, maxHp_);
        SDL_Rect hpR{bg.x + 1, bg.y + 1, static_cast<int>((bw - 2) * hpFrac), std::max(1, static_cast<int>(2 * z))};
        SDL_SetRenderDrawColor(renderer, 205, 40, 56, 255);
        SDL_RenderFillRect(renderer, &hpR);

        float postFrac = math::clamp(posture_ / std::max(1.0f, maxPosture_), 0.0f, 1.0f);
        SDL_Rect pR{bg.x + 1, bg.y + hpR.h + 1, static_cast<int>((bw - 2) * postFrac), std::max(1, static_cast<int>(1.5f * z))};
        SDL_SetRenderDrawColor(renderer, 255, 205, 75, 255);
        SDL_RenderFillRect(renderer, &pR);
    }

    // Telegraph Glint during Windup
    if (aiState_ == EnemyAIState::Windup && effectsTex_) {
        int col = currentAttackUnblockable_ ? 1 : 0;
        SDL_Rect src{col * 32, 32, 32, 32};
        float pulse = 0.8f + 0.35f * std::sin(animClock_ * 28.0f);
        float gx = center().x + (facing_ == Direction::Right ? 10.0f : -10.0f);
        float gy = pos_.y - 4.0f;
        float sz = 18.0f * pulse;
        Rect wr{gx - sz * 0.5f, gy - sz * 0.5f, sz, sz};
        SDL_Rect dst = camera.worldRectToScreen(wr);
        SDL_RenderCopy(renderer, effectsTex_.get(), &src, &dst);
    }

    // Staggered Execution Seal
    if (staggered_ && effectsTex_) {
        int frame = 2 + (static_cast<int>(animClock_ * 9.0f) % 3);
        SDL_Rect src{frame * 32, 32, 32, 32};
        Rect wr{center().x - 10.0f, pos_.y - 24.0f, 20.0f, 20.0f};
        SDL_Rect dst = camera.worldRectToScreen(wr);
        SDL_RenderCopy(renderer, effectsTex_.get(), &src, &dst);
    }
}

} // namespace kurokiri
