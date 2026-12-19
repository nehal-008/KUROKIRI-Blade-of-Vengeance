#pragma once

#include "combat/HitboxManager.hpp"
#include "core/Types.hpp"
#include "world/WorldContext.hpp"
#include <memory>
#include <vector>

namespace kurokiri {

class Entity;
class Player;
class Projectile;

class CombatSystem {
public:
    void resolve(Player& player,
                 std::vector<std::unique_ptr<Entity>>& entities,
                 std::vector<Projectile>& projectiles,
                 WorldContext& world,
                 CampaignStats& stats);

    Entity* findExecutableTarget(const Player& player,
                                 const std::vector<std::unique_ptr<Entity>>& entities) const;

private:
    void resolveHitboxes(Player& player,
                         std::vector<std::unique_ptr<Entity>>& entities,
                         WorldContext& world,
                         CampaignStats& stats);

    void resolveProjectiles(Player& player,
                            std::vector<std::unique_ptr<Entity>>& entities,
                            std::vector<Projectile>& projectiles,
                            WorldContext& world,
                            CampaignStats& stats);
};

} // namespace kurokiri
