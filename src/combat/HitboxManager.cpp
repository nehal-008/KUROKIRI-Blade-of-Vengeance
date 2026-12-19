#include "combat/HitboxManager.hpp"

#include <algorithm>

namespace kurokiri {

bool ActiveHitbox::hasHit(const Entity* target) const {
    return std::find(hitTargets.begin(), hitTargets.end(), target) != hitTargets.end();
}

void ActiveHitbox::markHit(Entity* target) {
    hitTargets.push_back(target);
}

uint32_t HitboxManager::nextAttackId() {
    if (hitHistory_.size() > 64) {
        // Prune old attack IDs well behind active counter
        for (auto it = hitHistory_.begin(); it != hitHistory_.end();) {
            if (it->first + 32 < counter_) it = hitHistory_.erase(it);
            else ++it;
        }
    }
    return counter_++;
}

bool HitboxManager::hasHit(uint32_t attackId, const Entity* target) const {
    auto it = hitHistory_.find(attackId);
    if (it == hitHistory_.end()) return false;
    return std::find(it->second.begin(), it->second.end(), target) != it->second.end();
}

void HitboxManager::markHit(uint32_t attackId, Entity* target) {
    hitHistory_[attackId].push_back(target);
}

void HitboxManager::clear() {
    hitboxes_.clear();
}

ActiveHitbox& HitboxManager::addHitbox(uint32_t attackId, Entity* owner, bool isPlayerAttack,
                                       const Rect& box, Direction dir, const AttackFrameData& data) {
    ActiveHitbox hb;
    hb.attackId = attackId;
    hb.owner = owner;
    hb.isPlayerAttack = isPlayerAttack;
    hb.box = box;
    hb.dir = dir;
    hb.data = data;
    hitboxes_.push_back(std::move(hb));
    return hitboxes_.back();
}

} // namespace kurokiri
