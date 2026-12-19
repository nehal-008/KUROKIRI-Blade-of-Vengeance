#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "graphics/Camera2D.hpp"
#include "world/WorldContext.hpp"
#include <SDL2/SDL.h>

namespace kurokiri {

enum class ProjectileKind {
    Arrow,
    Bullet,
    Kunai,
    CrimsonWave
};

class Projectile {
public:
    Projectile(ProjectileKind kind, Vec2 pos, Vec2 vel, int damage, float postureDmg,
               bool fromPlayer, ResourceManager* resources);

    void update(float dt, WorldContext& world);
    void render(SDL_Renderer* renderer, const Camera2D& camera) const;

    bool isActive() const { return active_; }
    void deactivate() { active_ = false; }
    bool isFromPlayer() const { return fromPlayer_; }
    void reflect(Vec2 newVel, bool nowFromPlayer);

    Rect bounds() const;
    ProjectileKind kind() const { return kind_; }
    int damage() const { return damage_; }
    float postureDamage() const { return postureDmg_; }
    Vec2 velocity() const { return vel_; }

private:
    ProjectileKind kind_;
    Vec2 pos_{};
    Vec2 vel_{};
    int damage_ = 12;
    float postureDmg_ = 20.0f;
    bool fromPlayer_ = false;
    bool active_ = true;
    float life_ = 3.5f;
    float animTimer_ = 0.0f;
    TexturePtr effectsTex_;
};

} // namespace kurokiri
