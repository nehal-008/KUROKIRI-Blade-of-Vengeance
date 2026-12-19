#pragma once

#include "entities/Entity.hpp"
#include <cstdint>

namespace kurokiri {

enum class PlayerState {
    Idle,
    Run,
    JumpFall,
    Dash,
    Light1,
    Light2,
    Light3,
    Heavy,
    PlungeFall,
    PlungeImpact,
    Riposte,
    ThrowKunai,
    IaijutsuCharge,
    IaijutsuDash,
    Guard,
    GuardBreak,
    Hurt,
    Healing,
    Executing,
    Dead
};

class Player : public Entity {
public:
    Player();

    void init(ResourceManager& resources, bool youngFlashbackMode = false);
    void syncProgression(const PlayerProgression& prog);
    void refillSupplies();

    bool isPlayer() const override { return true; }
    bool isBlocking(Direction incomingFrom) const override;
    bool isInParryWindow() const override;
    bool isAttackingLight() const override {
        return state_ == PlayerState::Light1 || state_ == PlayerState::Light2 ||
               state_ == PlayerState::Light3;
    }

    void onHurt(int damage, float postureDmg, Vec2 knockback,
                bool breaksGuard, WorldContext& world) override;
    void onSuccessfulParry(WorldContext& world);

    void update(float dt, WorldContext& world) override;
    void render(SDL_Renderer* renderer, const Camera2D& camera) const override;

    void beginExecution(Entity* target, WorldContext& world);
    void forceQueueCombo() {
        if (state_ == PlayerState::Light1 || state_ == PlayerState::Light2 ||
            state_ == PlayerState::ThrowKunai) {
            queuedCombo_ = true;
        }
    }
    void healWithGourd(WorldContext& world);
    void healDirect(int amount) { if (alive_) hp_ = std::min(maxHp_, hp_ + amount); }
    void restoreFullAtCheckpoint();
    void addKunai(int amount);
    void addFocus(float amount);
    void ensureFocusBlocks(int blocks);
    void setFocusUnlocked(bool unlocked);

    float stamina() const { return stamina_; }
    float maxStamina() const { return maxStamina_; }
    bool isFocusUnlocked() const { return !youngMode_ && focusUnlocked_; }
    float focus() const { return focus_; }
    float maxFocus() const { return static_cast<float>(maxFocusBlocks_) * kFocusPerBlock; }
    int focusBlocks() const { return static_cast<int>(focus_ / kFocusPerBlock); }
    int maxFocusBlocks() const { return maxFocusBlocks_; }
    float healPreviewHp() const { return healPreviewHp_; }
    bool isHealing() const { return state_ == PlayerState::Healing; }
    int healCharges() const { return focusBlocks(); }
    int maxHealCharges() const { return maxFocusBlocks_; }
    int kunaiCount() const { return kunaiCount_; }
    int maxKunai() const { return maxKunai_; }
    int comboCounter() const { return comboCounter_; }
    bool canRiposte() const { return riposteWindowTimer_ > 0.0f; }
    float currentParryWindow() const { return parryWindowTimer_; }
    int parryMashCount() const { return parryMashCount_; }
    SwordId equippedSword() const { return equippedSword_; }
    PlayerState state() const { return state_; }
    float stateTimer() const { return stateTimer_; }
    bool consumeRecentDamage() {
        bool r = tookDamageFlag_;
        tookDamageFlag_ = false;
        return r;
    }
    bool isYoungMode() const { return youngMode_; }
    bool canExecuteTarget() const { return executableTarget_ != nullptr; }
    Entity* executableTarget() const { return executableTarget_; }
    void setExecutableTarget(Entity* target) { executableTarget_ = target; }

    void incrementCombo() { ++comboCounter_; comboResetTimer_ = 2.8f; }
    void resetForRespawn(Vec2 spawnPos);

private:
    void setupAnimations();
    void enterState(PlayerState next, WorldContext& world);
    void updateActionState(float dt, WorldContext& world);
    void emitAttackHitbox(WorldContext& world);
    bool tryStartCombatAction(WorldContext& world);

    PlayerState state_ = PlayerState::Idle;
    float stateTimer_ = 0.0f;
    float stateDuration_ = 0.0f;
    uint32_t currentAttackId_ = 0;
    bool hitboxEmitted_ = false;
    bool queuedCombo_ = false;
    bool kunaiFired_ = false;

    float stamina_ = 100.0f;
    float maxStamina_ = 100.0f;
    float staminaRegenDelay_ = 0.0f;

    float parryWindowTimer_ = 0.0f;
    float riposteWindowTimer_ = 0.0f;
    float coyoteTimer_ = 0.0f;
    float afterimageTimer_ = 0.0f;
    float comboRecoveryTimer_ = 0.0f;
    float dashCooldownTimer_ = 0.0f;
    int parryMashCount_ = 0;
    float parryMashDecayTimer_ = 0.0f;
    bool deflectedDuringGuard_ = false;
    bool parryPenalizedThisGuard_ = false;

    bool focusUnlocked_ = false;
    float focus_ = kFocusPerBlock;
    int maxFocusBlocks_ = 2;
    float focusGainMul_ = 1.0f;
    float parryWindowBase_ = 0.165f;
    int healAmount_ = 38;
    float healStartHp_ = 0.0f;
    float healPreviewHp_ = 0.0f;
    int kunaiCount_ = 6;
    int maxKunai_ = 6;
    int comboCounter_ = 0;
    float comboResetTimer_ = 0.0f;

    SwordId equippedSword_ = SwordId::Murasame;
    float swordDmgMul_ = 1.0f;
    float swordPostureMul_ = 1.0f;
    float swordSpeedMul_ = 1.0f;
    float swordStaminaMul_ = 1.0f;
    float swordReachBonus_ = 0.0f;
    int lifestealOnFinish_ = 0;
    bool iaijutsuWave_ = false;
    Color trailColor_{185, 225, 255, 255};

    bool youngMode_ = false;
    bool tookDamageFlag_ = false;
    Entity* executableTarget_ = nullptr;
    Entity* executionVictim_ = nullptr;
    bool executionApplied_ = false;
};

} // namespace kurokiri
