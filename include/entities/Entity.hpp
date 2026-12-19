#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/SpriteAnimation.hpp"
#include "world/WorldContext.hpp"
#include <SDL2/SDL.h>
#include <string>

namespace kurokiri {

class Entity {
public:
    virtual ~Entity() = default;

    const std::string& id() const { return id_; }
    void setId(const std::string& id) { id_ = id; }

    Vec2 position() const { return pos_; }
    void setPosition(Vec2 pos) { pos_ = pos; }
    Vec2 velocity() const { return vel_; }
    void setVelocity(Vec2 vel) { vel_ = vel; }
    Vec2 size() const { return size_; }

    Vec2 center() const { return {pos_.x + size_.x * 0.5f, pos_.y + size_.y * 0.5f}; }
    Rect bounds() const { return {pos_.x, pos_.y, size_.x, size_.y}; }
    virtual Rect getHurtbox() const { return bounds(); }

    Direction facing() const { return facing_; }
    void setFacing(Direction d) { facing_ = d; }

    bool isAlive() const { return alive_; }
    bool isGrounded() const { return grounded_; }
    bool isStaggered() const { return staggered_; }
    bool isInvincible() const { return invincibleTimer_ > 0.0f; }

    int hp() const { return hp_; }
    int maxHp() const { return maxHp_; }
    float posture() const { return posture_; }
    float maxPosture() const { return maxPosture_; }

    // Combat queries & hooks
    virtual bool isPlayer() const { return false; }
    virtual bool isEnemy() const { return false; }
    virtual bool isBoss() const { return false; }
    virtual bool isBlocking(Direction /*incomingFrom*/) const { return false; }
    virtual bool isInParryWindow() const { return false; }
    virtual bool isAttackingLight() const { return false; }

    virtual void onHurt(int damage, float postureDmg, Vec2 knockback,
                        bool breaksGuard, WorldContext& world);
    virtual void onBlocked(float chipPosture, Vec2 knockback, WorldContext& world);
    virtual void onParried(Entity* defender, float posturePenalty, WorldContext& world);
    virtual void onExecuted(int damage, WorldContext& world);

    // Cutscene scripting control
    void setScriptedControl(bool scripted);
    bool isScripted() const { return scriptedControl_; }
    void scriptMoveTo(float targetX, float speed);
    void scriptPlayAnim(const std::string& animName, bool restart = false);
    bool isScriptMoveDone() const { return !scriptMoving_; }

    virtual void update(float dt, WorldContext& world);
    virtual void render(SDL_Renderer* renderer, const Camera2D& camera) const;

protected:
    void applyPhysicsAndMapCollision(float dt, TileMap* tileMap, bool dropThrough = false);
    void updateScriptedBehavior(float dt, TileMap* tileMap);
    void renderSprite(SDL_Renderer* renderer, const Camera2D& camera,
                      Color tintOverride = {255, 255, 255, 255}) const;

    std::string id_;
    Vec2 pos_{};
    Vec2 vel_{};
    Vec2 size_{14.0f, 30.0f};
    Direction facing_ = Direction::Right;
    bool grounded_ = false;
    bool alive_ = true;

    int hp_ = 100;
    int maxHp_ = 100;
    float posture_ = 0.0f;
    float maxPosture_ = 100.0f;
    float postureRegenDelay_ = 0.0f;

    bool staggered_ = false;
    float staggerTimer_ = 0.0f;
    float invincibleTimer_ = 0.0f;
    float hitFlashTimer_ = 0.0f;

    bool scriptedControl_ = false;
    bool scriptMoving_ = false;
    float scriptTargetX_ = 0.0f;
    float scriptMoveSpeed_ = 75.0f;
    std::string scriptIdleAnim_ = "idle";

    TexturePtr spriteSheet_;
    SpriteAnimator animator_;
    int spriteFootOffsetY_ = 3; // Pixels from bottom of sprite frame to feet
};

} // namespace kurokiri
