#include "entities/Player.hpp"

#include "combat/HitboxManager.hpp"
#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "entities/Projectile.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <cmath>

namespace kurokiri {

Player::Player() {
    id_ = "player";
    size_ = {14.0f, 30.0f};
    maxHp_ = hp_ = 100;
    maxPosture_ = 100.0f;
    posture_ = 0.0f;
}

void Player::init(ResourceManager& resources, bool youngFlashbackMode) {
    youngMode_ = youngFlashbackMode;
    if (youngMode_) {
        spriteSheet_ = resources.loadTexture("assets/sprites/young_kenji.png");
        size_ = {12.0f, 24.0f};
        maxHp_ = hp_ = 65;
        focusUnlocked_ = false;
        maxFocusBlocks_ = 1;
        focus_ = 0.0f;
        kunaiCount_ = maxKunai_ = 0;
    } else {
        spriteSheet_ = resources.loadTexture("assets/sprites/player_samurai.png");
        size_ = {14.0f, 30.0f};
        maxHp_ = hp_ = 100;
        maxFocusBlocks_ = 2;
        focus_ = focusUnlocked_ ? kFocusPerBlock : 0.0f;
        kunaiCount_ = maxKunai_ = 6;
    }
    setupAnimations();
    animator_.play("idle", true);
}

void Player::syncProgression(const PlayerProgression& prog) {
    if (youngMode_) return;
    const SwordSpec& sw = prog.activeSword();
    equippedSword_ = sw.id;
    swordDmgMul_ = sw.damageMul * prog.damageBonusMul();
    swordPostureMul_ = sw.postureMul;
    swordSpeedMul_ = sw.speedMul;
    swordStaminaMul_ = sw.staminaMul;
    swordReachBonus_ = sw.reachBonus;
    lifestealOnFinish_ = sw.lifestealOnFinish;
    iaijutsuWave_ = sw.iaijutsuWave;
    trailColor_ = sw.trailColor;

    int oldMaxHp = maxHp_;
    maxHp_ = prog.maxHp();
    if (maxHp_ > oldMaxHp) {
        hp_ = std::min(maxHp_, hp_ + (maxHp_ - oldMaxHp));
    }
    maxPosture_ = prog.maxPosture();
    const DifficultyConfig& dcfg = getDifficultyConfig(prog.difficulty);
    focusUnlocked_ = prog.focusUnlocked;
    focusGainMul_ = dcfg.focusGainMul;
    parryWindowBase_ = dcfg.parryWindowSec;
    healAmount_ = dcfg.healAmount;
    maxFocusBlocks_ = prog.maxFocusBlocks(false);
    focus_ = math::clamp(focus_, 0.0f, focusUnlocked_ ? maxFocus() : 0.0f);
    int oldMaxK = maxKunai_;
    maxKunai_ = prog.maxKunai();
    if (maxKunai_ > oldMaxK) {
        kunaiCount_ = std::min(maxKunai_, kunaiCount_ + (maxKunai_ - oldMaxK));
    }
}

void Player::refillSupplies() {
    kunaiCount_ = maxKunai_;
    if (!youngMode_ && focusUnlocked_) {
        focus_ = std::max(focus_, std::min(maxFocus(), 2.0f * kFocusPerBlock));
    }
}

void Player::addFocus(float amount) {
    if (youngMode_ || !focusUnlocked_ || amount <= 0.0f) return;
    focus_ = math::clamp(focus_ + amount * focusGainMul_, 0.0f, maxFocus());
}

void Player::ensureFocusBlocks(int blocks) {
    if (youngMode_ || !focusUnlocked_) return;
    float target = std::min(maxFocus(), static_cast<float>(blocks) * kFocusPerBlock);
    if (focus_ < target) focus_ = target;
}

void Player::setFocusUnlocked(bool unlocked) {
    if (youngMode_) return;
    focusUnlocked_ = unlocked;
    if (!focusUnlocked_) {
        focus_ = 0.0f;
        healPreviewHp_ = 0.0f;
        healStartHp_ = 0.0f;
    }
}

void Player::addKunai(int amount) {
    kunaiCount_ = std::min(maxKunai_, kunaiCount_ + amount);
}

void Player::setupAnimations() {
    if (youngMode_) {
        int cw = 48, ch = 40;
        animator_.addClip({"idle", 0, 0, 4, 0.16f, true, cw, ch});
        animator_.addClip({"run", 1, 0, 6, 0.08f, true, cw, ch});
        animator_.addClip({"jump", 2, 0, 2, 0.14f, false, cw, ch});
        animator_.addClip({"fall", 2, 2, 2, 0.14f, false, cw, ch});
        animator_.addClip({"light1", 3, 0, 4, 0.06f, false, cw, ch});
        animator_.addClip({"dash", 4, 0, 4, 0.055f, false, cw, ch});
        animator_.addClip({"hurt", 5, 0, 2, 0.10f, false, cw, ch});
        animator_.addClip({"stagger", 5, 0, 2, 0.15f, true, cw, ch});
        animator_.addClip({"death", 5, 5, 3, 0.15f, false, cw, ch});
        return;
    }

    int cw = 64, ch = 48;
    animator_.addClip({"idle", 0, 0, 4, 0.16f, true, cw, ch});
    animator_.addClip({"run", 1, 0, 6, 0.085f, true, cw, ch});
    animator_.addClip({"jump", 2, 0, 2, 0.14f, false, cw, ch});
    animator_.addClip({"fall", 2, 2, 2, 0.14f, false, cw, ch});
    animator_.addClip({"light1", 3, 0, 4, 0.065f, false, cw, ch});
    animator_.addClip({"light2", 4, 0, 4, 0.065f, false, cw, ch});
    animator_.addClip({"light3", 5, 0, 5, 0.07f, false, cw, ch});
    animator_.addClip({"heavy", 6, 0, 6, 0.085f, false, cw, ch});
    animator_.addClip({"iaijutsu_charge", 7, 0, 2, 0.09f, false, cw, ch});
    animator_.addClip({"iaijutsu_dash", 7, 2, 3, 0.07f, false, cw, ch});
    animator_.addClip({"guard", 8, 0, 1, 0.12f, true, cw, ch});
    animator_.addClip({"parry", 8, 1, 2, 0.08f, false, cw, ch});
    animator_.addClip({"guard_break", 8, 3, 1, 0.45f, false, cw, ch});
    animator_.addClip({"dash", 9, 0, 4, 0.055f, false, cw, ch});
    animator_.addClip({"hurt", 10, 0, 2, 0.10f, false, cw, ch});
    animator_.addClip({"stagger", 10, 0, 2, 0.14f, true, cw, ch});
    animator_.addClip({"exec", 10, 2, 3, 0.12f, false, cw, ch});
    animator_.addClip({"death", 10, 5, 3, 0.18f, false, cw, ch});
}

void Player::restoreFullAtCheckpoint() {
    hp_ = maxHp_;
    posture_ = 0.0f;
    stamina_ = maxStamina_;
    focus_ = (!youngMode_ && focusUnlocked_) ? std::min(maxFocus(), kFocusPerBlock) : 0.0f;
    healPreviewHp_ = 0.0f;
    healStartHp_ = 0.0f;
    kunaiCount_ = maxKunai_;
    staggered_ = false;
}

void Player::resetForRespawn(Vec2 spawnPos) {
    pos_ = spawnPos;
    vel_ = {0.0f, 0.0f};
    alive_ = true;
    state_ = PlayerState::Idle;
    stateTimer_ = 0.0f;
    riposteWindowTimer_ = 0.0f;
    invincibleTimer_ = 0.6f;
    restoreFullAtCheckpoint();
    animator_.play("idle", true);
}

bool Player::isBlocking(Direction incomingFrom) const {
    if (youngMode_ || !alive_) return false;
    if (state_ != PlayerState::Guard) return false;
    Direction requiredFacing = (incomingFrom == Direction::Right) ? Direction::Left : Direction::Right;
    return facing_ == requiredFacing;
}

bool Player::isInParryWindow() const {
    return !youngMode_ && state_ == PlayerState::Guard && parryWindowTimer_ > 0.0f;
}

void Player::onSuccessfulParry(WorldContext& world) {
    parryWindowTimer_ = 0.0f;
    riposteWindowTimer_ = 0.42f; // 420ms window to strike back with Flash Riposte!
    deflectedDuringGuard_ = true;
    parryPenalizedThisGuard_ = false;
    parryMashCount_ = 0;
    parryMashDecayTimer_ = 0.0f;
    animator_.play("parry", true);
    stamina_ = std::min(maxStamina_, stamina_ + 22.0f);
    posture_ = std::max(0.0f, posture_ - 22.0f);
    invincibleTimer_ = 0.18f;
    addFocus(35.0f);
    incrementCombo();
    world.requestHitstop(0.085f);
    if (world.camera) world.camera->addTrauma(0.45f);
    if (world.audio) world.audio->playSound("assets/audio/sfx_parry.wav");
}

void Player::onHurt(int damage, float postureDmg, Vec2 knockback,
                    bool breaksGuard, WorldContext& world) {
    if (!alive_ || invincibleTimer_ > 0.0f) return;

    if (breaksGuard && state_ == PlayerState::Guard) {
        state_ = PlayerState::GuardBreak;
        stateTimer_ = 0.0f;
        stateDuration_ = 0.58f;
        animator_.play("guard_break", true);
        if (world.spawnFloatingText) {
            world.spawnFloatingText({center().x, pos_.y - 12.0f}, "GUARD BREAK!", {255, 85, 85, 255});
        }
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
    }

    hp_ = std::max(0, hp_ - damage);
    tookDamageFlag_ = true;
    healPreviewHp_ = 0.0f;
    healStartHp_ = 0.0f;
    posture_ = std::min(maxPosture_, posture_ + postureDmg);
    postureRegenDelay_ = 2.0f;
    vel_ = knockback;
    hitFlashTimer_ = 0.16f;
    invincibleTimer_ = 0.34f;
    riposteWindowTimer_ = 0.0f;

    if (world.particles) {
        world.particles->spawnBloodBurst(center(), knockback, 14);
    }
    if (world.camera) world.camera->addTrauma(0.40f);
    if (world.audio) world.audio->playSound("assets/audio/sfx_hit.wav");

    if (hp_ <= 0) {
        alive_ = false;
        state_ = PlayerState::Dead;
        animator_.play("death", true);
    } else if (state_ != PlayerState::GuardBreak) {
        state_ = PlayerState::Hurt;
        stateTimer_ = 0.0f;
        stateDuration_ = 0.24f;
        animator_.play("hurt", true);
    }
}

void Player::healWithGourd(WorldContext& world) {
    if (!alive_ || youngMode_ || !focusUnlocked_ || !grounded_ ||
        hp_ >= maxHp_ || focus_ < kFocusPerBlock) return;
    enterState(PlayerState::Healing, world);
}

void Player::beginExecution(Entity* target, WorldContext& world) {
    if (!target || !target->isAlive() || youngMode_) return;
    executableTarget_ = nullptr;
    executionVictim_ = target;
    executionApplied_ = false;
    state_ = PlayerState::Executing;
    stateTimer_ = 0.0f;
    stateDuration_ = 0.42f;
    invincibleTimer_ = 0.5f;

    float offset = (pos_.x <= target->position().x) ? -14.0f : 14.0f;
    pos_.x = target->position().x + offset;
    facing_ = (offset < 0.0f) ? Direction::Right : Direction::Left;
    vel_ = {0.0f, 0.0f};
    animator_.play("exec", true);
    if (world.camera) {
        world.camera->startZoom(1.22f, 0.14f, "easeOut");
    }
    if (world.audio) world.audio->playSound("assets/audio/sfx_unsheathe.wav");
}

void Player::enterState(PlayerState next, WorldContext& world) {
    PlayerState prevState = state_;
    state_ = next;
    stateTimer_ = 0.0f;
    hitboxEmitted_ = false;
    queuedCombo_ = false;
    kunaiFired_ = false;

    float spdInv = 1.0f / std::max(0.75f, swordSpeedMul_);
    auto& hitboxes = *world.hitboxes;

    switch (next) {
        case PlayerState::Dash: {
            float cost = 24.0f * swordStaminaMul_;
            stateDuration_ = 0.20f;
            invincibleTimer_ = 0.23f;
            stamina_ = std::max(0.0f, stamina_ - cost);
            staminaRegenDelay_ = 0.62f;
            dashCooldownTimer_ = 0.20f;
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 320.0f;
            vel_.y = 0.0f;
            animator_.play("dash", true);
            if (world.onTutorialEvent) world.onTutorialEvent("dodge");
            if (world.particles) world.particles->spawnDust({center().x, bounds().bottom()}, 5);
            if (world.audio) world.audio->playSound("assets/audio/sfx_dash.wav");
            break;
        }

        case PlayerState::Light1:
            stateDuration_ = 0.27f * spdInv;
            if (!youngMode_) {
                stamina_ = std::max(0.0f, stamina_ - 9.0f * swordStaminaMul_);
                staminaRegenDelay_ = 0.42f;
            }
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 85.0f;
            animator_.play("light1", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash1.wav");
            break;

        case PlayerState::Light2:
            stateDuration_ = 0.28f * spdInv;
            if (!youngMode_) {
                stamina_ = std::max(0.0f, stamina_ - 10.0f * swordStaminaMul_);
                staminaRegenDelay_ = 0.45f;
            }
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 95.0f;
            animator_.play("light2", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash2.wav");
            break;

        case PlayerState::Light3:
            stateDuration_ = 0.36f * spdInv;
            if (!youngMode_) {
                stamina_ = std::max(0.0f, stamina_ - 14.0f * swordStaminaMul_);
                staminaRegenDelay_ = 0.55f;
            }
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 145.0f;
            animator_.play("light3", true);
            if (world.onTutorialEvent) world.onTutorialEvent("combo");
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
            break;

        case PlayerState::Heavy:
            stateDuration_ = 0.48f * spdInv;
            stamina_ = std::max(0.0f, stamina_ - 22.0f * swordStaminaMul_);
            staminaRegenDelay_ = 0.68f;
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 135.0f;
            animator_.play("heavy", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
            break;

        case PlayerState::PlungeFall:
            stateDuration_ = 1.5f;
            stamina_ = std::max(0.0f, stamina_ - 16.0f * swordStaminaMul_);
            staminaRegenDelay_ = 0.55f;
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x *= 0.35f;
            vel_.y = 385.0f;
            animator_.play("heavy", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
            break;

        case PlayerState::PlungeImpact:
            stateDuration_ = 0.28f;
            vel_.x = 0.0f;
            vel_.y = 0.0f;
            if (world.camera) world.camera->addTrauma(0.45f);
            if (world.particles) {
                world.particles->spawnDust({center().x, bounds().bottom()}, 12, 80.0f);
                world.particles->spawnShockwaveRing({center().x, bounds().bottom() - 4.0f},
                                                    36.0f, trailColor_, 0.25f);
            }
            if (world.audio) world.audio->playSound("assets/audio/sfx_land.wav", 0.9f);
            break;

        case PlayerState::Riposte:
            riposteWindowTimer_ = 0.0f;
            stateDuration_ = 0.30f;
            invincibleTimer_ = 0.18f;
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 165.0f;
            animator_.play("light3", true);
            if (world.spawnFloatingText) {
                world.spawnFloatingText({center().x, pos_.y - 16.0f}, "RIPOSTE!", {255, 225, 115, 255});
            }
            if (world.particles) {
                world.particles->spawnSlashLine({center().x - 10, center().y},
                    {(facing_ == Direction::Right ? 42.0f : -42.0f), -10.0f}, trailColor_, 0.18f);
            }
            if (world.audio) world.audio->playSound("assets/audio/sfx_slash_heavy.wav");
            break;

        case PlayerState::ThrowKunai:
            stateDuration_ = 0.17f;
            if (kunaiCount_ > 0) --kunaiCount_;
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x *= 0.25f;
            animator_.play("light1", true);
            if (world.audio) world.audio->playSound("assets/audio/sfx_bow.wav", 0.85f);
            break;

        case PlayerState::IaijutsuCharge:
            stateDuration_ = 0.17f * spdInv;
            focus_ = std::max(0.0f, focus_ - 2.0f * kFocusPerBlock);
            stamina_ = std::max(0.0f, stamina_ - 15.0f * swordStaminaMul_);
            staminaRegenDelay_ = 0.75f;
            vel_.x = 0.0f;
            animator_.play("iaijutsu_charge", true);
            if (world.camera) world.camera->startZoom(1.12f, stateDuration_, "easeOut");
            if (world.audio) world.audio->playSound("assets/audio/sfx_iaijutsu_charge.wav");
            break;

        case PlayerState::IaijutsuDash:
            stateDuration_ = 0.21f;
            invincibleTimer_ = 0.15f;
            currentAttackId_ = hitboxes.nextAttackId();
            vel_.x = (facing_ == Direction::Right ? 1.0f : -1.0f) * 440.0f;
            vel_.y = 0.0f;
            animator_.play("iaijutsu_dash", true);
            if (world.camera) world.camera->startZoom(1.0f, 0.18f, "easeOut");
            if (world.particles) {
                float d = (facing_ == Direction::Right) ? 1.0f : -1.0f;
                world.particles->spawnShockwaveRing(center(), 26.0f, trailColor_, 0.26f);
                world.particles->spawnSlashLine({center().x - d * 10.0f, center().y},
                                                {d * 88.0f, -4.0f}, {140, 250, 255, 255}, 0.24f);
            }
            if (iaijutsuWave_ && world.spawnProjectile) {
                float d = (facing_ == Direction::Right) ? 1.0f : -1.0f;
                int wDmg = static_cast<int>(30 * swordDmgMul_);
                world.spawnProjectile(ProjectileKind::CrimsonWave,
                                      {center().x + d * 12.0f, center().y - 2.0f},
                                      {d * 270.0f, 0.0f}, wDmg, 32.0f * swordPostureMul_, true);
            }
            if (world.audio) world.audio->playSound("assets/audio/sfx_iaijutsu_dash.wav");
            break;

        case PlayerState::Healing:
            stateDuration_ = 0.55f;
            focus_ = std::max(0.0f, focus_ - kFocusPerBlock);
            posture_ = std::max(0.0f, posture_ - 25.0f);
            vel_.x *= 0.2f;
            healStartHp_ = static_cast<float>(hp_);
            healPreviewHp_ = static_cast<float>(std::min(maxHp_, hp_ + healAmount_));
            animator_.play("guard", true);
            if (world.particles) {
                world.particles->spawnShockwaveRing(center(), 20.0f, {115, 240, 185, 225}, 0.34f);
            }
            if (world.audio) world.audio->playSound("assets/audio/sfx_heal.wav");
            break;

        case PlayerState::Guard:
            stateDuration_ = 999.0f;
            deflectedDuringGuard_ = false;
            if (prevState != PlayerState::Guard) {
                parryPenalizedThisGuard_ = false;
            }
            if (parryMashCount_ == 0) {
                parryWindowTimer_ = parryWindowBase_;
            } else if (parryMashCount_ == 1) {
                parryWindowTimer_ = parryWindowBase_ * 0.55f;
                posture_ = std::min(maxPosture_, posture_ + 6.0f);
            } else {
                parryWindowTimer_ = parryWindowBase_ * 0.27f;
                posture_ = std::min(maxPosture_, posture_ + 12.0f);
            }
            vel_.x *= 0.2f;
            animator_.play("guard", true);
            break;

        default:
            break;
    }
}

void Player::emitAttackHitbox(WorldContext& world) {
    if (!world.hitboxes) return;
    float dirSign = (facing_ == Direction::Right) ? 1.0f : -1.0f;
    Vec2 c = center();
    AttackFrameData data;
    Rect box;

    auto scaledDmg = [&](int base) -> int {
        return std::max(1, static_cast<int>(std::round(base * swordDmgMul_)));
    };
    auto scaledPost = [&](float base) -> float {
        return base * swordPostureMul_;
    };

    float rBon = swordReachBonus_;

    if (state_ == PlayerState::Light1) {
        data = {scaledDmg(youngMode_ ? 8 : 15), scaledPost(18.0f), 10.0f, dirSign * 68.0f, -18.0f,
                true, false, false, false, false, false, 0.035f, 0.14f};
        float w = 28.0f + rBon;
        box = {facing_ == Direction::Right ? c.x + 2.0f : c.x - w - 2.0f, c.y - 16.0f, w, 28.0f};
    } else if (state_ == PlayerState::Light2) {
        data = {scaledDmg(17), scaledPost(21.0f), 13.0f, dirSign * 75.0f, -28.0f,
                true, false, false, false, false, false, 0.038f, 0.16f};
        float w = 30.0f + rBon;
        box = {facing_ == Direction::Right ? c.x + 2.0f : c.x - w - 2.0f, c.y - 18.0f, w, 30.0f};
    } else if (state_ == PlayerState::Light3) {
        data = {scaledDmg(26), scaledPost(32.0f), 22.0f, dirSign * 130.0f, -55.0f,
                true, false, true, false, false, false, 0.06f, 0.28f};
        float w = 38.0f + rBon;
        box = {facing_ == Direction::Right ? c.x : c.x - w, c.y - 20.0f, w, 34.0f};
    } else if (state_ == PlayerState::Heavy) {
        data = {scaledDmg(34), scaledPost(48.0f), 36.0f, dirSign * 145.0f, -65.0f,
                true, true, true, false, false, false, 0.075f, 0.36f};
        float w = 42.0f + rBon;
        box = {facing_ == Direction::Right ? c.x : c.x - w, c.y - 22.0f, w, 38.0f};
    } else if (state_ == PlayerState::PlungeFall || state_ == PlayerState::PlungeImpact) {
        data = {scaledDmg(36), scaledPost(52.0f), 38.0f, dirSign * 120.0f, -75.0f,
                true, true, true, false, false, false, 0.08f, 0.42f};
        float w = 52.0f + rBon;
        box = {c.x - w * 0.5f, c.y - 14.0f, w, 36.0f};
    } else if (state_ == PlayerState::Riposte) {
        data = {scaledDmg(42), scaledPost(58.0f), 42.0f, dirSign * 150.0f, -60.0f,
                true, true, true, false, true, false, 0.085f, 0.44f};
        float w = 44.0f + rBon;
        box = {facing_ == Direction::Right ? c.x - 4.0f : c.x - w + 4.0f, c.y - 20.0f, w, 36.0f};
    } else if (state_ == PlayerState::IaijutsuDash) {
        data = {scaledDmg(46), scaledPost(56.0f), 36.0f, dirSign * 135.0f, -48.0f,
                true, true, true, true, false, false, 0.105f, 0.58f};
        float w = 48.0f + rBon;
        box = {facing_ == Direction::Right ? c.x - 8.0f : c.x - w + 8.0f, c.y - 18.0f, w, 32.0f};
    } else {
        return;
    }

    world.hitboxes->addHitbox(currentAttackId_, this, true, box, facing_, data);
}

bool Player::tryStartCombatAction(WorldContext& world) {
    InputManager* in = world.input;
    if (!in) return false;

    if (!youngMode_ && executableTarget_ &&
        (in->consumeBuffered(GameAction::Execute) || in->consumeBuffered(GameAction::LightAttack))) {
        beginExecution(executableTarget_, world);
        return true;
    }
    if (!youngMode_ && in->consumeBuffered(GameAction::ParryBlock)) {
        enterState(PlayerState::Guard, world);
        return true;
    }
    if (in->consumeBuffered(GameAction::Dash) && dashCooldownTimer_ <= 0.0f &&
        stamina_ >= 24.0f * swordStaminaMul_) {
        enterState(PlayerState::Dash, world);
        return true;
    }
    if (!youngMode_ && in->consumeBuffered(GameAction::ThrowKunai) && kunaiCount_ > 0) {
        enterState(PlayerState::ThrowKunai, world);
        return true;
    }
    if (!youngMode_ && focusUnlocked_ && in->consumeBuffered(GameAction::Iaijutsu) &&
        focus_ >= 2.0f * kFocusPerBlock && stamina_ >= 15.0f * swordStaminaMul_ && grounded_) {
        enterState(PlayerState::IaijutsuCharge, world);
        return true;
    }
    if (!youngMode_ && in->consumeBuffered(GameAction::HeavyAttack) &&
        stamina_ >= 18.0f * swordStaminaMul_) {
        if (!grounded_) {
            enterState(PlayerState::PlungeFall, world);
        } else {
            enterState(PlayerState::Heavy, world);
        }
        return true;
    }
    if (in->consumeBuffered(GameAction::LightAttack)) {
        if (!youngMode_ && riposteWindowTimer_ > 0.0f) {
            enterState(PlayerState::Riposte, world);
            return true;
        }
        if (comboRecoveryTimer_ <= 0.0f && (youngMode_ || stamina_ >= 9.0f * swordStaminaMul_)) {
            enterState(PlayerState::Light1, world);
            return true;
        }
    }
    if (in->consumeBuffered(GameAction::Heal) && !youngMode_ && focusUnlocked_ &&
        grounded_ && hp_ < maxHp_ && focus_ >= kFocusPerBlock) {
        healWithGourd(world);
        return true;
    }
    return false;
}

void Player::updateActionState(float dt, WorldContext& world) {
    stateTimer_ += dt;
    InputManager* in = world.input;
    float spdInv = 1.0f / std::max(0.75f, swordSpeedMul_);

    if (state_ == PlayerState::Dash) {
        afterimageTimer_ -= dt;
        if (afterimageTimer_ <= 0.0f && world.particles && spriteSheet_) {
            afterimageTimer_ = 0.045f;
            SDL_Rect src = animator_.currentSourceRect();
            Vec2 drawTL{pos_.x + size_.x * 0.5f - src.w * 0.5f,
                        pos_.y + size_.y - static_cast<float>(src.h - spriteFootOffsetY_)};
            world.particles->spawnAfterimage(spriteSheet_, src, drawTL,
                                             facing_ == Direction::Left, {120, 175, 255, 160}, 0.18f);
        }
        vel_.y = 0.0f;
        if (stateTimer_ >= stateDuration_) {
            vel_.x *= 0.4f;
            if (world.findEnemyBehind) {
                Vec2 enemyPos{};
                if (world.findEnemyBehind(center(), facing_, 68.0f, 34.0f, enemyPos)) {
                    facing_ = (enemyPos.x >= center().x) ? Direction::Right : Direction::Left;
                }
            }
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::ThrowKunai) {
        vel_.x *= 0.85f;
        if (!kunaiFired_ && stateTimer_ >= 0.04f) {
            kunaiFired_ = true;
            if (world.spawnProjectile) {
                float d = (facing_ == Direction::Right) ? 1.0f : -1.0f;
                int kDmg = static_cast<int>(14 * (equippedSword_ == SwordId::KitsuneBi ? 1.25f : 1.0f));
                Vec2 muzzle{center().x + d * 8.0f, center().y - 3.0f};
                Vec2 vel{d * 420.0f, 0.0f};
                bool preferHigh = in && (in->isDown(GameAction::MenuUp) || in->isDown(GameAction::Jump));
                Vec2 targetPos;
                if (world.findRangedTarget && world.findRangedTarget(muzzle, facing_, preferHigh, targetPos)) {
                    Vec2 delta = targetPos - muzzle;
                    if (delta.lengthSq() > 1.0f) {
                        vel = delta.normalized() * 420.0f;
                    }
                } else if (preferHigh) {
                    vel = {d * 335.0f, -252.0f};
                }
                world.spawnProjectile(ProjectileKind::Kunai, muzzle, vel, kDmg, 20.0f, true);
            }
        }
        if ((in && in->consumeBuffered(GameAction::LightAttack)) || queuedCombo_) {
            // Chase-Slice lunge follow-up after throwing kunai!
            enterState(PlayerState::Light3, world);
            return;
        }
        if (stateTimer_ >= stateDuration_) {
            state_ = grounded_ ? PlayerState::Idle : PlayerState::JumpFall;
        }
        return;
    }

    if (state_ == PlayerState::PlungeFall) {
        emitAttackHitbox(world);
        if (grounded_) {
            enterState(PlayerState::PlungeImpact, world);
        }
        return;
    }

    if (state_ == PlayerState::PlungeImpact) {
        if (stateTimer_ <= 0.10f) {
            emitAttackHitbox(world);
        }
        if (stateTimer_ >= stateDuration_) {
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::IaijutsuCharge) {
        vel_.x = 0.0f;
        if (stateTimer_ >= stateDuration_) {
            enterState(PlayerState::IaijutsuDash, world);
        }
        return;
    }

    if (state_ == PlayerState::Healing) {
        vel_.x *= std::exp(-12.0f * dt);
        float t = math::clamp(stateTimer_ / std::max(0.01f, stateDuration_), 0.0f, 1.0f);
        int targetHp = static_cast<int>(std::round(math::lerp(healStartHp_, healPreviewHp_, t)));
        int capHp = std::min(maxHp_, static_cast<int>(std::round(healPreviewHp_)));
        hp_ = std::max(hp_, std::min(capHp, targetHp));
        if (stateTimer_ >= stateDuration_) {
            int gained = capHp - static_cast<int>(std::round(healStartHp_));
            hp_ = capHp;
            healPreviewHp_ = 0.0f;
            healStartHp_ = 0.0f;
            if (world.spawnFloatingText && gained > 0) {
                world.spawnFloatingText({center().x, pos_.y - 12.0f},
                                        "+" + std::to_string(gained) + " HP", {120, 245, 185, 255});
            }
            if (world.particles) {
                world.particles->spawnShockwaveRing(center(), 24.0f, {115, 240, 185, 210}, 0.25f);
            }
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::IaijutsuDash) {
        afterimageTimer_ -= dt;
        if (afterimageTimer_ <= 0.0f && world.particles && spriteSheet_) {
            afterimageTimer_ = 0.018f;
            SDL_Rect src = animator_.currentSourceRect();
            Vec2 drawTL{pos_.x + size_.x * 0.5f - src.w * 0.5f,
                        pos_.y + size_.y - static_cast<float>(src.h - spriteFootOffsetY_)};
            world.particles->spawnAfterimage(spriteSheet_, src, drawTL,
                                             facing_ == Direction::Left, trailColor_, 0.24f);
        }
        vel_.y = 0.0f;
        if (stateTimer_ >= 0.02f && stateTimer_ <= 0.17f) {
            emitAttackHitbox(world);
        }
        if (stateTimer_ >= stateDuration_) {
            vel_.x *= 0.2f;
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::Executing) {
        vel_ = {0.0f, 0.0f};
        if (!executionApplied_ && stateTimer_ >= 0.16f) {
            executionApplied_ = true;
            bool killed = false;
            if (executionVictim_ && executionVictim_->isAlive()) {
                executionVictim_->onExecuted(110, world);
                killed = !executionVictim_->isAlive();
            }
            if (world.onExecutionComplete) {
                world.onExecutionComplete(killed, executionVictim_);
            }
            int healAmt = 15 + lifestealOnFinish_;
            hp_ = std::min(maxHp_, hp_ + healAmt);
            addFocus(65.0f);
            incrementCombo();
            world.requestHitstop(0.11f);
            if (world.camera) {
                world.camera->addTrauma(0.65f);
                world.camera->startZoom(1.0f, 0.25f, "easeOut");
            }
            if (world.audio) world.audio->playSound("assets/audio/sfx_execution.wav");
        }
        if (stateTimer_ >= stateDuration_) {
            executionVictim_ = nullptr;
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::Guard) {
        vel_.x *= std::exp(-14.0f * dt);
        if (in) {
            if (in->isDown(GameAction::MoveLeft)) facing_ = Direction::Left;
            else if (in->isDown(GameAction::MoveRight)) facing_ = Direction::Right;

            if (riposteWindowTimer_ > 0.0f && in->consumeBuffered(GameAction::LightAttack)) {
                enterState(PlayerState::Riposte, world);
                return;
            }
            if (in->consumeBuffered(GameAction::Dash) && dashCooldownTimer_ <= 0.0f &&
                stamina_ >= 24.0f * swordStaminaMul_) {
                enterState(PlayerState::Dash, world);
                return;
            }
            if (in->consumeBuffered(GameAction::ParryBlock)) {
                if (!deflectedDuringGuard_) {
                    parryMashCount_ = std::min(3, parryMashCount_ + 1);
                    parryMashDecayTimer_ = 0.50f;
                    parryPenalizedThisGuard_ = true;
                }
                enterState(PlayerState::Guard, world);
                return;
            }
            // Keep quick parry taps committed through the active parry window
            if (!in->isDown(GameAction::ParryBlock) && parryWindowTimer_ <= 0.0f) {
                if (!deflectedDuringGuard_ && !parryPenalizedThisGuard_) {
                    parryMashCount_ = std::min(3, parryMashCount_ + 1);
                    parryMashDecayTimer_ = 0.50f;
                    parryPenalizedThisGuard_ = true;
                }
                state_ = PlayerState::Idle;
                return;
            }
        }
        return;
    }

    if (state_ == PlayerState::GuardBreak || state_ == PlayerState::Hurt) {
        vel_.x *= std::exp(-8.0f * dt);
        if (stateTimer_ >= stateDuration_) {
            state_ = PlayerState::Idle;
        }
        return;
    }

    if (state_ == PlayerState::Light1 || state_ == PlayerState::Light2 ||
        state_ == PlayerState::Light3 || state_ == PlayerState::Heavy ||
        state_ == PlayerState::Riposte) {
        vel_.x *= std::exp(-9.0f * dt);
        float actStart = (state_ == PlayerState::Heavy) ? 0.16f * spdInv : 0.05f * spdInv;
        float actEnd = (state_ == PlayerState::Heavy) ? 0.30f * spdInv : 0.17f * spdInv;
        if (stateTimer_ >= actStart && stateTimer_ <= actEnd) {
            emitAttackHitbox(world);
        }

        if (!youngMode_ && in) {
            if (in->consumeBuffered(GameAction::ParryBlock) && stateTimer_ > actStart) {
                enterState(PlayerState::Guard, world);
                return;
            }
            if (in->consumeBuffered(GameAction::Dash) && dashCooldownTimer_ <= 0.0f &&
                stamina_ >= 24.0f * swordStaminaMul_ && stateTimer_ > actStart) {
                enterState(PlayerState::Dash, world);
                return;
            }
            if (in->consumeBuffered(GameAction::ThrowKunai) && kunaiCount_ > 0 && stateTimer_ > actStart) {
                enterState(PlayerState::ThrowKunai, world);
                return;
            }
            if ((state_ == PlayerState::Light1 || state_ == PlayerState::Light2) &&
                (in->consumeBuffered(GameAction::LightAttack) || queuedCombo_)) {
                if (youngMode_ || stamina_ >= 9.0f * swordStaminaMul_ || queuedCombo_) {
                    queuedCombo_ = true;
                }
            }
        }

        if (stateTimer_ >= stateDuration_) {
            if (queuedCombo_ && state_ == PlayerState::Light1) {
                enterState(PlayerState::Light2, world);
            } else if (queuedCombo_ && state_ == PlayerState::Light2) {
                enterState(PlayerState::Light3, world);
            } else {
                if (state_ == PlayerState::Light3 && !youngMode_) {
                    comboRecoveryTimer_ = 0.22f;
                }
                state_ = PlayerState::Idle;
            }
        }
        return;
    }
}

void Player::update(float dt, WorldContext& world) {
    Entity::update(dt, world);
    if (scriptedControl_) {
        state_ = PlayerState::Idle;
        return;
    }

    if (comboResetTimer_ > 0.0f) {
        comboResetTimer_ -= dt;
        if (comboResetTimer_ <= 0.0f) comboCounter_ = 0;
    }
    if (parryWindowTimer_ > 0.0f) {
        parryWindowTimer_ = std::max(0.0f, parryWindowTimer_ - dt);
    }
    if (riposteWindowTimer_ > 0.0f) {
        riposteWindowTimer_ = std::max(0.0f, riposteWindowTimer_ - dt);
    }
    if (comboRecoveryTimer_ > 0.0f) {
        comboRecoveryTimer_ = std::max(0.0f, comboRecoveryTimer_ - dt);
    }
    if (dashCooldownTimer_ > 0.0f) {
        dashCooldownTimer_ = std::max(0.0f, dashCooldownTimer_ - dt);
    }
    if (parryMashDecayTimer_ > 0.0f) {
        parryMashDecayTimer_ -= dt;
        if (parryMashDecayTimer_ <= 0.0f) {
            parryMashCount_ = 0;
        }
    }

    if (staminaRegenDelay_ > 0.0f) {
        staminaRegenDelay_ -= dt;
    } else if (state_ != PlayerState::Guard) {
        stamina_ = std::min(maxStamina_, stamina_ + 38.0f * dt);
    }

    if (!alive_) {
        vel_.x *= 0.85f;
        applyPhysicsAndMapCollision(dt, world.tileMap, false);
        animator_.update(dt);
        return;
    }

    bool dropThrough = false;
    InputManager* in = world.input;

    if (state_ == PlayerState::Idle || state_ == PlayerState::Run || state_ == PlayerState::JumpFall) {
        if (!tryStartCombatAction(world) && in) {
            float moveInput = 0.0f;
            if (in->isDown(GameAction::MoveLeft)) moveInput -= 1.0f;
            if (in->isDown(GameAction::MoveRight)) moveInput += 1.0f;

            if (moveInput != 0.0f) {
                facing_ = (moveInput > 0.0f) ? Direction::Right : Direction::Left;
            }

            float targetVx = moveInput * (youngMode_ ? 124.0f : 146.0f);
            float accel = grounded_ ? 1450.0f : 920.0f;
            if (vel_.x < targetVx) vel_.x = std::min(targetVx, vel_.x + accel * dt);
            else if (vel_.x > targetVx) vel_.x = std::max(targetVx, vel_.x - accel * dt);

            if (grounded_) {
                coyoteTimer_ = 0.09f;
            } else {
                coyoteTimer_ = std::max(0.0f, coyoteTimer_ - dt);
            }

            dropThrough = in->isDown(GameAction::Down);
            if (in->consumeBuffered(GameAction::Jump)) {
                if (dropThrough && grounded_) {
                    pos_.y += 3.0f;
                    grounded_ = false;
                } else if (coyoteTimer_ > 0.0f) {
                    vel_.y = -312.0f;
                    grounded_ = false;
                    coyoteTimer_ = 0.0f;
                    if (world.particles) world.particles->spawnDust({center().x, bounds().bottom()}, 4, 25.0f);
                    if (world.audio) world.audio->playSound("assets/audio/sfx_jump.wav");
                }
            }
            if (!grounded_ && vel_.y < -60.0f && !in->isDown(GameAction::Jump)) {
                vel_.y *= 0.65f;
            }

            if (!grounded_) {
                state_ = PlayerState::JumpFall;
                animator_.play(vel_.y < 0.0f ? "jump" : "fall");
            } else if (std::abs(moveInput) > 0.1f) {
                state_ = PlayerState::Run;
                animator_.play("run");
            } else {
                state_ = PlayerState::Idle;
                animator_.play("idle");
            }
        }
    } else {
        updateActionState(dt, world);
    }

    bool wasGrounded = grounded_;
    applyPhysicsAndMapCollision(dt, world.tileMap, dropThrough);
    if (!wasGrounded && grounded_ && vel_.y >= 0.0f && state_ != PlayerState::PlungeFall) {
        if (world.particles) world.particles->spawnDust({center().x, bounds().bottom()}, 4, 30.0f);
        if (world.audio) world.audio->playSound("assets/audio/sfx_land.wav", 0.55f);
    }

    if (world.tileMap && invincibleTimer_ <= 0.0f) {
        TileType hz;
        float hazardCenterX = center().x;
        if (world.tileMap->overlapsHazard(bounds(), &hz, &hazardCenterX)) {
            float awayDir = 0.0f;
            if (std::abs(vel_.x) > 8.0f) {
                awayDir = (vel_.x > 0.0f) ? -1.0f : 1.0f;
            } else if (std::abs(center().x - hazardCenterX) > 0.5f) {
                awayDir = (center().x >= hazardCenterX) ? 1.0f : -1.0f;
            } else {
                awayDir = (facing_ == Direction::Right) ? -1.0f : 1.0f;
            }
            onHurt(18, 12.0f, {awayDir * 140.0f, -175.0f}, false, world);
        }
    }

    animator_.update(dt);
}

void Player::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    Color tint{255, 255, 255, 255};
    if (invincibleTimer_ > 0.0f && state_ != PlayerState::Dash && state_ != PlayerState::IaijutsuDash) {
        tint = {200, 225, 255, 210};
    }
    if (state_ == PlayerState::IaijutsuCharge || riposteWindowTimer_ > 0.0f) {
        tint = trailColor_;
    } else if (state_ == PlayerState::Healing) {
        tint = {155, 250, 210, 255};
    }
    renderSprite(renderer, camera, tint);
}

} // namespace kurokiri
