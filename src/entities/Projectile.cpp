#include "entities/Projectile.hpp"

#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include <cmath>

namespace kurokiri {

Projectile::Projectile(ProjectileKind kind, Vec2 pos, Vec2 vel, int damage, float postureDmg,
                       bool fromPlayer, ResourceManager* resources)
    : kind_(kind), pos_(pos), vel_(vel), damage_(damage),
      postureDmg_(postureDmg), fromPlayer_(fromPlayer) {
    if (resources) {
        effectsTex_ = resources->loadTexture("assets/sprites/effects_projectiles.png");
    }
    if (kind == ProjectileKind::CrimsonWave) {
        life_ = 2.2f;
    }
}

void Projectile::reflect(Vec2 newVel, bool nowFromPlayer) {
    vel_ = newVel;
    fromPlayer_ = nowFromPlayer;
    damage_ = static_cast<int>(damage_ * 1.6f);
    postureDmg_ *= 2.0f;
    life_ = 2.5f;
}

Rect Projectile::bounds() const {
    if (kind_ == ProjectileKind::CrimsonWave) {
        return {pos_.x - 8.0f, pos_.y - 13.0f, 16.0f, 26.0f};
    }
    return {pos_.x - 6.0f, pos_.y - 4.0f, 12.0f, 8.0f};
}

void Projectile::update(float dt, WorldContext& world) {
    if (!active_) return;
    life_ -= dt;
    animTimer_ += dt;
    if (life_ <= 0.0f) {
        active_ = false;
        return;
    }
    pos_ += vel_ * dt;

    if (kind_ == ProjectileKind::CrimsonWave && world.particles && animTimer_ > 0.03f) {
        world.particles->spawnEmberBurst(pos_, 1);
    }

    if (world.tileMap && kind_ != ProjectileKind::CrimsonWave) {
        if (world.tileMap->tileTypeAtWorld(pos_) == TileType::Solid) {
            if (world.particles) {
                world.particles->spawnHitSparks(pos_, vel_.x >= 0 ? Direction::Left : Direction::Right,
                                                {220, 225, 240, 255});
            }
            active_ = false;
        }
    }
}

void Projectile::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    if (!active_ || !renderer || !effectsTex_) return;

    int col = 0;
    if (kind_ == ProjectileKind::Arrow) col = 0;
    else if (kind_ == ProjectileKind::Bullet) col = 1;
    else if (kind_ == ProjectileKind::Kunai) col = 2;
    else if (kind_ == ProjectileKind::CrimsonWave) col = 3 + (static_cast<int>(animTimer_ * 14.0f) % 3);

    SDL_Rect src{col * 32, 0, 32, 32};
    Rect worldR{pos_.x - 16.0f, pos_.y - 16.0f, 32.0f, 32.0f};
    SDL_Rect dst = camera.worldRectToScreen(worldR);
    SDL_RendererFlip flip = (vel_.x < 0.0f) ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    double angleDeg = 0.0;
    if (kind_ != ProjectileKind::CrimsonWave && (std::abs(vel_.x) > 1.0f || std::abs(vel_.y) > 1.0f)) {
        angleDeg = std::atan2(vel_.y, std::max(1.0f, std::abs(vel_.x))) * (180.0 / 3.14159265) *
                   (vel_.x < 0.0f ? -1.0 : 1.0);
    }
    if (fromPlayer_) {
        if (kind_ == ProjectileKind::CrimsonWave) {
            SDL_SetTextureColorMod(effectsTex_.get(), 200, 145, 255);
        } else {
            SDL_SetTextureColorMod(effectsTex_.get(), 140, 245, 255);
        }
    }
    SDL_RenderCopyEx(renderer, effectsTex_.get(), &src, &dst, angleDeg, nullptr, flip);
    SDL_SetTextureColorMod(effectsTex_.get(), 255, 255, 255);
}

} // namespace kurokiri
