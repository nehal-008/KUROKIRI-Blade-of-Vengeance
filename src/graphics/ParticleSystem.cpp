#include "graphics/ParticleSystem.hpp"

#include <cmath>

namespace kurokiri {

ParticleSystem::ParticleSystem(std::size_t capacity) : pool_(capacity) {}

void ParticleSystem::clear() {
    for (auto& p : pool_) p.active = false;
    rainAccumulator_ = 0.0f;
}

float ParticleSystem::nextFloat() {
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return static_cast<float>(rngState_ & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float ParticleSystem::rangeFloat(float lo, float hi) {
    return lo + (hi - lo) * nextFloat();
}

Particle* ParticleSystem::alloc() {
    const std::size_t n = pool_.size();
    for (std::size_t i = 0; i < n; ++i) {
        std::size_t idx = (cursor_ + i) % n;
        if (!pool_[idx].active) {
            cursor_ = (idx + 1) % n;
            pool_[idx] = Particle{};
            pool_[idx].active = true;
            return &pool_[idx];
        }
    }
    Particle& p = pool_[cursor_];
    cursor_ = (cursor_ + 1) % n;
    p = Particle{};
    p.active = true;
    return &p;
}

void ParticleSystem::spawnParrySparks(Vec2 pos, Direction dir) {
    spawnShockwaveRing(pos, 26.0f, {255, 228, 120, 240}, 0.22f);
    spawnSlashLine({pos.x - 12, pos.y - 12}, {24, 24}, {255, 255, 255, 245}, 0.14f);
    spawnSlashLine({pos.x + 12, pos.y - 12}, {-24, 24}, {255, 215, 90, 245}, 0.14f);

    float baseDir = (dir == Direction::Right) ? 1.0f : -1.0f;
    for (int i = 0; i < 20; ++i) {
        Particle* p = alloc();
        p->kind = ParticleKind::Spark;
        p->pos = pos;
        float ang = rangeFloat(-2.6f, 2.6f);
        float spd = rangeFloat(95.0f, 260.0f);
        p->vel = {std::cos(ang) * spd + baseDir * 40.0f, std::sin(ang) * spd - 45.0f};
        p->gravity = 420.0f;
        p->maxLife = p->life = rangeFloat(0.18f, 0.42f);
        p->size = rangeFloat(1.2f, 2.5f);
        p->color = (i % 3 == 0) ? Color{255, 255, 255, 255} : Color{255, 205, 85, 255};
    }
}

void ParticleSystem::spawnHitSparks(Vec2 pos, Direction dir, Color col) {
    float sign = (dir == Direction::Right) ? 1.0f : -1.0f;
    for (int i = 0; i < 10; ++i) {
        Particle* p = alloc();
        p->kind = ParticleKind::Spark;
        p->pos = pos;
        p->vel = {sign * rangeFloat(50.0f, 175.0f), rangeFloat(-110.0f, 65.0f)};
        p->gravity = 320.0f;
        p->maxLife = p->life = rangeFloat(0.14f, 0.30f);
        p->size = rangeFloat(1.0f, 2.0f);
        p->color = col;
    }
}

void ParticleSystem::spawnBloodBurst(Vec2 pos, Vec2 dir, int count) {
    Vec2 nd = dir.normalized();
    if (nd.lengthSq() < 0.01f) nd = {1.0f, -0.3f};
    for (int i = 0; i < count; ++i) {
        Particle* p = alloc();
        p->kind = ParticleKind::Blood;
        p->pos = pos;
        float spd = rangeFloat(60.0f, 210.0f);
        p->vel = {
            nd.x * spd + rangeFloat(-55.0f, 55.0f),
            nd.y * spd + rangeFloat(-120.0f, 20.0f)
        };
        p->gravity = 460.0f;
        p->maxLife = p->life = rangeFloat(0.26f, 0.55f);
        p->size = rangeFloat(1.5f, 3.2f);
        p->color = (i % 4 == 0) ? Color{235, 55, 70, 255} : Color{175, 22, 36, 255};
    }
}

void ParticleSystem::spawnDust(Vec2 pos, int count, float spread) {
    for (int i = 0; i < count; ++i) {
        Particle* p = alloc();
        p->kind = ParticleKind::Dust;
        p->pos = {pos.x + rangeFloat(-6.0f, 6.0f), pos.y};
        p->vel = {rangeFloat(-spread, spread), rangeFloat(-32.0f, -6.0f)};
        p->gravity = -15.0f;
        p->maxLife = p->life = rangeFloat(0.22f, 0.45f);
        p->size = rangeFloat(2.0f, 4.5f);
        p->color = {180, 185, 205, 165};
    }
}

void ParticleSystem::spawnEmberBurst(Vec2 pos, int count) {
    for (int i = 0; i < count; ++i) {
        Particle* p = alloc();
        p->kind = ParticleKind::Ember;
        p->pos = pos;
        p->vel = {rangeFloat(-70.0f, 70.0f), rangeFloat(-130.0f, -35.0f)};
        p->gravity = -40.0f;
        p->maxLife = p->life = rangeFloat(0.35f, 0.85f);
        p->size = rangeFloat(1.5f, 2.8f);
        p->phase = rangeFloat(0.0f, 6.28f);
        p->color = (i % 2 == 0) ? Color{255, 145, 45, 255} : Color{255, 75, 55, 255};
    }
}

void ParticleSystem::spawnShockwaveRing(Vec2 pos, float maxRadius, Color color, float life) {
    Particle* p = alloc();
    p->kind = ParticleKind::Ring;
    p->pos = pos;
    p->size = maxRadius;
    p->maxLife = p->life = life;
    p->color = color;
}

void ParticleSystem::spawnSlashLine(Vec2 pos, Vec2 endOffset, Color color, float life) {
    Particle* p = alloc();
    p->kind = ParticleKind::SlashLine;
    p->pos = pos;
    p->endOffset = endOffset;
    p->maxLife = p->life = life;
    p->color = color;
}

void ParticleSystem::spawnAfterimage(TexturePtr tex, const SDL_Rect& srcRect, Vec2 topLeftWorld,
                                     bool flipX, Color tint, float life) {
    Particle* p = alloc();
    p->kind = ParticleKind::Afterimage;
    p->pos = topLeftWorld;
    p->texture = std::move(tex);
    p->srcRect = srcRect;
    p->flipX = flipX;
    p->color = tint;
    p->maxLife = p->life = life;
}

void ParticleSystem::emitWeather(const Rect& viewRect, float rainIntensity, float sakuraIntensity,
                                 float emberIntensity, float dt) {
    if (rainIntensity > 0.01f) {
        rainAccumulator_ += rainIntensity * 220.0f * dt;
        int drops = static_cast<int>(rainAccumulator_);
        rainAccumulator_ -= static_cast<float>(drops);
        for (int i = 0; i < drops; ++i) {
            Particle* p = alloc();
            p->kind = ParticleKind::Rain;
            p->pos = {rangeFloat(viewRect.x - 40.0f, viewRect.right() + 60.0f), viewRect.y - 8.0f};
            p->vel = {-75.0f, rangeFloat(290.0f, 390.0f)};
            p->maxLife = p->life = 0.85f;
            p->size = rangeFloat(7.0f, 12.0f);
            p->color = {160, 195, 235, 130};
        }
    } else {
        rainAccumulator_ = 0.0f;
    }
    if (sakuraIntensity > 0.01f && nextFloat() < sakuraIntensity * 24.0f * dt) {
        Particle* p = alloc();
        p->kind = ParticleKind::Sakura;
        p->pos = {rangeFloat(viewRect.x, viewRect.right() + 60.0f), viewRect.y - 6.0f};
        p->vel = {rangeFloat(-32.0f, -12.0f), rangeFloat(22.0f, 44.0f)};
        p->phase = rangeFloat(0.0f, 6.28f);
        p->maxLife = p->life = rangeFloat(3.5f, 6.5f);
        p->size = rangeFloat(2.0f, 3.0f);
        p->color = (nextFloat() < 0.5f) ? Color{255, 183, 197, 230} : Color{255, 143, 163, 210};
    }
    if (emberIntensity > 0.01f && nextFloat() < emberIntensity * 38.0f * dt) {
        Particle* p = alloc();
        p->kind = ParticleKind::Ember;
        p->pos = {rangeFloat(viewRect.x, viewRect.right()), viewRect.bottom() + 4.0f};
        p->vel = {rangeFloat(-18.0f, 18.0f), rangeFloat(-55.0f, -25.0f)};
        p->phase = rangeFloat(0.0f, 6.28f);
        p->maxLife = p->life = rangeFloat(2.2f, 4.2f);
        p->size = rangeFloat(1.4f, 2.5f);
        p->color = (nextFloat() < 0.6f) ? Color{255, 145, 55, 220} : Color{255, 75, 60, 210};
    }
}

void ParticleSystem::update(float dt) {
    for (auto& p : pool_) {
        if (!p.active) continue;
        p.life -= dt;
        if (p.life <= 0.0f) {
            p.active = false;
            p.texture.reset();
            continue;
        }
        if (p.kind == ParticleKind::Sakura) {
            p.phase += dt * 4.2f;
            p.pos.x += (p.vel.x + std::sin(p.phase) * 16.0f) * dt;
            p.pos.y += p.vel.y * dt;
        } else if (p.kind == ParticleKind::Ember) {
            p.phase += dt * 5.0f;
            p.vel.y += p.gravity * dt;
            p.pos.x += (p.vel.x + std::sin(p.phase) * 12.0f) * dt;
            p.pos.y += p.vel.y * dt;
        } else {
            p.vel.y += p.gravity * dt;
            p.pos += p.vel * dt;
        }
    }
}

void ParticleSystem::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    if (!renderer) return;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    float z = camera.zoom();

    for (const auto& p : pool_) {
        if (!p.active) continue;
        float t = math::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        uint8_t alpha = static_cast<uint8_t>(p.color.a * t);
        Vec2 sp = camera.worldToScreen(p.pos);

        if (p.kind == ParticleKind::Afterimage && p.texture) {
            SDL_SetTextureColorMod(p.texture.get(), p.color.r, p.color.g, p.color.b);
            SDL_SetTextureAlphaMod(p.texture.get(), alpha);
            SDL_Rect dst{
                static_cast<int>(std::round(sp.x)),
                static_cast<int>(std::round(sp.y)),
                static_cast<int>(std::ceil(p.srcRect.w * z)),
                static_cast<int>(std::ceil(p.srcRect.h * z))
            };
            SDL_RenderCopyEx(renderer, p.texture.get(), &p.srcRect, &dst, 0.0, nullptr,
                             p.flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
            SDL_SetTextureColorMod(p.texture.get(), 255, 255, 255);
            SDL_SetTextureAlphaMod(p.texture.get(), 255);
            continue;
        }

        SDL_SetRenderDrawColor(renderer, p.color.r, p.color.g, p.color.b, alpha);

        if (p.kind == ParticleKind::Rain) {
            int dx = static_cast<int>(-2.0f * z);
            int dy = static_cast<int>(p.size * z);
            SDL_RenderDrawLine(renderer, static_cast<int>(sp.x), static_cast<int>(sp.y),
                               static_cast<int>(sp.x) + dx, static_cast<int>(sp.y) + dy);
        } else if (p.kind == ParticleKind::SlashLine) {
            Vec2 ep = camera.worldToScreen(p.pos + p.endOffset);
            SDL_RenderDrawLine(renderer, static_cast<int>(sp.x), static_cast<int>(sp.y),
                               static_cast<int>(ep.x), static_cast<int>(ep.y));
        } else if (p.kind == ParticleKind::Ring) {
            float r = p.size * (1.0f - t * 0.7f) * z;
            constexpr int kSegs = 24;
            for (int i = 0; i < kSegs; ++i) {
                float a0 = (i / static_cast<float>(kSegs)) * 6.283185f;
                float a1 = ((i + 1) / static_cast<float>(kSegs)) * 6.283185f;
                SDL_RenderDrawLine(
                    renderer,
                    static_cast<int>(sp.x + std::cos(a0) * r),
                    static_cast<int>(sp.y + std::sin(a0) * r),
                    static_cast<int>(sp.x + std::cos(a1) * r),
                    static_cast<int>(sp.y + std::sin(a1) * r)
                );
            }
        } else if (p.kind == ParticleKind::Spark) {
            Vec2 tail = camera.worldToScreen(p.pos - p.vel * 0.025f);
            SDL_RenderDrawLine(renderer, static_cast<int>(sp.x), static_cast<int>(sp.y),
                               static_cast<int>(tail.x), static_cast<int>(tail.y));
        } else {
            int sz = std::max(1, static_cast<int>(std::round(p.size * z)));
            SDL_Rect r{static_cast<int>(sp.x - sz * 0.5f), static_cast<int>(sp.y - sz * 0.5f), sz, sz};
            SDL_RenderFillRect(renderer, &r);
        }
    }
}

std::size_t ParticleSystem::activeCount() const {
    std::size_t count = 0;
    for (const auto& p : pool_) {
        if (p.active) ++count;
    }
    return count;
}

} // namespace kurokiri
