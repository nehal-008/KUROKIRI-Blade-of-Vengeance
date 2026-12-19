#include "entities/NPC.hpp"

namespace kurokiri {

NPC::NPC(const std::string& entityId, const std::string& spritePath)
    : spritePath_(spritePath) {
    id_ = entityId;
    size_ = {14.0f, 30.0f};
    maxHp_ = hp_ = 100;
}

void NPC::init(ResourceManager& resources) {
    spriteSheet_ = resources.loadTexture(spritePath_);
    int cw = 64, ch = 48;
    animator_.addClip({"idle", 0, 0, 4, 0.18f, true, cw, ch});
    animator_.addClip({"run", 1, 0, 6, 0.10f, true, cw, ch});
    animator_.addClip({"windup", 2, 0, 3, 0.12f, false, cw, ch});
    animator_.addClip({"attack", 3, 0, 4, 0.08f, false, cw, ch});
    animator_.addClip({"block", 4, 0, 2, 0.12f, false, cw, ch});
    animator_.addClip({"hurt", 5, 0, 2, 0.12f, false, cw, ch});
    animator_.addClip({"stagger", 5, 0, 3, 0.16f, true, cw, ch});
    animator_.addClip({"death", 6, 0, 4, 0.16f, false, cw, ch});
    animator_.play("idle", true);
}

void NPC::update(float dt, WorldContext& world) {
    Entity::update(dt, world);
    if (!scriptedControl_) {
        applyPhysicsAndMapCollision(dt, world.tileMap, false);
        animator_.update(dt);
    }
}

} // namespace kurokiri
