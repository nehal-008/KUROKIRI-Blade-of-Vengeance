#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "graphics/Camera2D.hpp"
#include <SDL2/SDL.h>
#include <vector>

namespace kurokiri {

enum class ParticleKind {
    Spark,
    Blood,
    Dust,
    Rain,
    Sakura,
    Ember,
    Ring,
    SlashLine,
    Afterimage
};

struct Particle {
    bool active = false;
    ParticleKind kind = ParticleKind::Dust;
    Vec2 pos{};
    Vec2 vel{};
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 2.0f;
    float gravity = 0.0f;
    float phase = 0.0f;
    Color color{};

    // For Afterimage or SlashLine
    TexturePtr texture;
    SDL_Rect srcRect{};
    bool flipX = false;
    Vec2 endOffset{};
};

class ParticleSystem {
public:
    explicit ParticleSystem(std::size_t capacity = 1200);

    void clear();
    void update(float dt);
    void render(SDL_Renderer* renderer, const Camera2D& camera) const;

    void spawnParrySparks(Vec2 pos, Direction dir);
    void spawnHitSparks(Vec2 pos, Direction dir, Color col = {255, 210, 120, 255});
    void spawnBloodBurst(Vec2 pos, Vec2 dir, int count = 14);
    void spawnDust(Vec2 pos, int count = 6, float spread = 45.0f);
    void spawnEmberBurst(Vec2 pos, int count = 12);
    void spawnShockwaveRing(Vec2 pos, float maxRadius, Color color, float life = 0.25f);
    void spawnSlashLine(Vec2 pos, Vec2 endOffset, Color color, float life = 0.14f);
    void spawnAfterimage(TexturePtr tex, const SDL_Rect& srcRect, Vec2 topLeftWorld,
                         bool flipX, Color tint, float life = 0.22f);

    void emitWeather(const Rect& viewRect, float rainIntensity, float sakuraIntensity,
                     float emberIntensity, float dt);

    std::size_t activeCount() const;

private:
    Particle* alloc();

    std::vector<Particle> pool_;
    std::size_t cursor_ = 0;
    uint32_t rngState_ = 0x12345678u;
    float rainAccumulator_ = 0.0f;
    float nextFloat();
    float rangeFloat(float lo, float hi);
};

} // namespace kurokiri
