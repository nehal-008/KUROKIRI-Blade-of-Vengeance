#include "entities/Entity.hpp"

#include "core/AudioManager.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <cmath>

namespace kurokiri {

void Entity::setScriptedControl(bool scripted) {
    scriptedControl_ = scripted;
    if (!scripted) {
        scriptMoving_ = false;
    } else {
        vel_.x = 0.0f;
    }
}

void Entity::scriptMoveTo(float targetX, float speed) {
    scriptedControl_ = true;
    scriptMoving_ = true;
    scriptTargetX_ = targetX;
    scriptMoveSpeed_ = std::max(20.0f, speed);
    float cx = pos_.x + size_.x * 0.5f;
    facing_ = (targetX >= cx) ? Direction::Right : Direction::Left;
}

void Entity::scriptPlayAnim(const std::string& animName, bool restart) {
    scriptIdleAnim_ = animName;
    animator_.play(animName, restart);
}

void Entity::updateScriptedBehavior(float dt, TileMap* tileMap) {
    if (scriptMoving_) {
        float cx = pos_.x + size_.x * 0.5f;
        float diff = scriptTargetX_ - cx;
        if (std::abs(diff) <= 3.0f) {
            pos_.x = scriptTargetX_ - size_.x * 0.5f;
            vel_.x = 0.0f;
            scriptMoving_ = false;
            animator_.play("idle");
        } else {
            facing_ = (diff > 0.0f) ? Direction::Right : Direction::Left;
            vel_.x = (diff > 0.0f ? 1.0f : -1.0f) * scriptMoveSpeed_;
            animator_.play("run");
        }
    } else {
        vel_.x = 0.0f;
        if (!scriptIdleAnim_.empty()) {
            animator_.play(scriptIdleAnim_);
        }
    }
    applyPhysicsAndMapCollision(dt, tileMap, false);
    animator_.update(dt);
}

void Entity::applyPhysicsAndMapCollision(float dt, TileMap* tileMap, bool dropThrough) {
    constexpr float kGravity = 680.0f;
    constexpr float kMaxFall = 360.0f;
    vel_.y = std::min(kMaxFall, vel_.y + kGravity * dt);

    Rect box = bounds();
    Vec2 stepVel = vel_ * dt;
    if (tileMap) {
        tileMap->resolveHorizontal(box, stepVel);
        if (stepVel.x == 0.0f) vel_.x = 0.0f;
        grounded_ = tileMap->resolveVertical(box, stepVel, dropThrough);
        if (stepVel.y == 0.0f) vel_.y = 0.0f;
    } else {
        box.x += stepVel.x;
        box.y += stepVel.y;
    }
    pos_ = {box.x, box.y};
}

void Entity::onHurt(int damage, float postureDmg, Vec2 knockback,
                    bool /*breaksGuard*/, WorldContext& world) {
    if (!alive_) return;
    hp_ = std::max(0, hp_ - damage);
    posture_ = std::min(maxPosture_, posture_ + postureDmg);
    postureRegenDelay_ = 2.0f;
    vel_.x = knockback.x;
    vel_.y = std::min(vel_.y, knockback.y);
    hitFlashTimer_ = 0.14f;

    if (world.particles) {
        world.particles->spawnBloodBurst(center(), knockback, 12);
    }
    if (hp_ <= 0) {
        alive_ = false;
        staggered_ = false;
        animator_.play("death", true);
    } else if (posture_ >= maxPosture_) {
        staggered_ = true;
        staggerTimer_ = 2.5f;
        posture_ = maxPosture_;
        animator_.play("stagger", true);
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
    }
}

void Entity::onBlocked(float chipPosture, Vec2 knockback, WorldContext& world) {
    posture_ = std::min(maxPosture_, posture_ + chipPosture);
    postureRegenDelay_ = 1.6f;
    vel_.x = knockback.x * 0.45f;
    if (world.particles) {
        world.particles->spawnHitSparks(center(), facing_, {255, 220, 130, 255});
    }
    if (world.audio) {
        world.audio->playSound("assets/audio/sfx_block.wav");
    }
}

void Entity::onParried(Entity* /*defender*/, float posturePenalty, WorldContext& world) {
    posture_ = std::min(maxPosture_, posture_ + posturePenalty);
    postureRegenDelay_ = 2.4f;
    hitFlashTimer_ = 0.12f;
    if (posture_ >= maxPosture_) {
        staggered_ = true;
        staggerTimer_ = 2.6f;
        posture_ = maxPosture_;
        animator_.play("stagger", true);
        if (world.audio) world.audio->playSound("assets/audio/sfx_guard_break.wav");
    } else {
        animator_.play("hurt", true);
    }
}

void Entity::onExecuted(int damage, WorldContext& world) {
    hp_ = std::max(0, hp_ - damage);
    staggered_ = false;
    posture_ = 0.0f;
    hitFlashTimer_ = 0.2f;
    if (world.particles) {
        world.particles->spawnBloodBurst(center(), {static_cast<float>(facing_) * -1.0f, -0.5f}, 26);
        world.particles->spawnShockwaveRing(center(), 30.0f, {255, 65, 80, 240}, 0.28f);
    }
    if (hp_ <= 0) {
        alive_ = false;
        animator_.play("death", true);
    }
}

void Entity::update(float dt, WorldContext& world) {
    if (hitFlashTimer_ > 0.0f) hitFlashTimer_ = std::max(0.0f, hitFlashTimer_ - dt);
    if (invincibleTimer_ > 0.0f) invincibleTimer_ = std::max(0.0f, invincibleTimer_ - dt);

    if (postureRegenDelay_ > 0.0f) {
        postureRegenDelay_ -= dt;
    } else if (!staggered_ && alive_ && posture_ > 0.0f) {
        posture_ = std::max(0.0f, posture_ - 16.0f * dt);
    }

    if (staggered_ && alive_) {
        staggerTimer_ -= dt;
        if (staggerTimer_ <= 0.0f) {
            staggered_ = false;
            posture_ = maxPosture_ * 0.35f;
        }
    }

    if (scriptedControl_) {
        updateScriptedBehavior(dt, world.tileMap);
    }
}

void Entity::renderSprite(SDL_Renderer* renderer, const Camera2D& camera, Color tintOverride) const {
    if (!renderer || !spriteSheet_) return;
    SDL_Rect src = animator_.currentSourceRect();
    int cellW = src.w;
    int cellH = src.h;

    // Anchor bottom-center of sprite frame to bottom-center of collision box
    float drawX = pos_.x + size_.x * 0.5f - cellW * 0.5f;
    float drawY = pos_.y + size_.y - static_cast<float>(cellH - spriteFootOffsetY_);
    Rect worldR{drawX, drawY, static_cast<float>(cellW), static_cast<float>(cellH)};
    SDL_Rect dst = camera.worldRectToScreen(worldR);

    if (hitFlashTimer_ > 0.0f) {
        SDL_SetTextureColorMod(spriteSheet_.get(), 255, 110, 110);
    } else {
        SDL_SetTextureColorMod(spriteSheet_.get(), tintOverride.r, tintOverride.g, tintOverride.b);
    }
    SDL_SetTextureAlphaMod(spriteSheet_.get(), tintOverride.a);

    SDL_RendererFlip flip = (facing_ == Direction::Left) ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    SDL_RenderCopyEx(renderer, spriteSheet_.get(), &src, &dst, 0.0, nullptr, flip);

    SDL_SetTextureColorMod(spriteSheet_.get(), 255, 255, 255);
    SDL_SetTextureAlphaMod(spriteSheet_.get(), 255);
}

void Entity::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    renderSprite(renderer, camera);
}

} // namespace kurokiri
