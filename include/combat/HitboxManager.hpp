#pragma once

#include "core/Types.hpp"
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace kurokiri {

class Entity;

struct AttackFrameData {
    int damage = 15;
    float postureDamage = 25.0f;
    float chipPostureOnBlock = 15.0f;
    float knockbackX = 95.0f;
    float knockbackY = -45.0f;
    bool parryable = true;
    bool breaksGuard = false;
    bool isHeavy = false;
    bool isIaijutsu = false;
    bool isRiposte = false;
    bool isExecution = false;
    float hitstopSec = 0.045f;
    float shakeTrauma = 0.25f;
};

struct ActiveHitbox {
    uint32_t attackId = 0;
    Entity* owner = nullptr;
    bool isPlayerAttack = false;
    Rect box{};
    Direction dir = Direction::Right;
    AttackFrameData data{};
    std::vector<Entity*> hitTargets;

    bool hasHit(const Entity* target) const;
    void markHit(Entity* target);
};

class HitboxManager {
public:
    uint32_t nextAttackId();
    void clear();

    ActiveHitbox& addHitbox(uint32_t attackId, Entity* owner, bool isPlayerAttack,
                            const Rect& box, Direction dir, const AttackFrameData& data);

    bool hasHit(uint32_t attackId, const Entity* target) const;
    void markHit(uint32_t attackId, Entity* target);

    const std::vector<ActiveHitbox>& activeHitboxes() const { return hitboxes_; }
    std::vector<ActiveHitbox>& activeHitboxes() { return hitboxes_; }

private:
    uint32_t counter_ = 1;
    std::vector<ActiveHitbox> hitboxes_;
    std::unordered_map<uint32_t, std::vector<Entity*>> hitHistory_;
};

} // namespace kurokiri
