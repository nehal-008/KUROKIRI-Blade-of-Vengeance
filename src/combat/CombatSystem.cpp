#include "combat/CombatSystem.hpp"

#include "core/AudioManager.hpp"
#include "entities/Enemy.hpp"
#include "entities/Entity.hpp"
#include "entities/Player.hpp"
#include "entities/Projectile.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParticleSystem.hpp"
#include <cmath>

namespace kurokiri {

namespace {

void rewardKill(Player& player, Entity* target, WorldContext& world, CampaignStats& stats) {
    ++stats.totalKills;
    if (!player.isYoungMode()) {
        player.addKunai(1);
    }
    if (world.isTutorialChapter || (target && target->isBoss())) {
        // Dojo training targets award no Ryo; Boss bounties are awarded cleanly on boss victory
        return;
    }
    int ryo = 10;
    if (auto* en = dynamic_cast<Enemy*>(target)) {
        ryo = en->ryoReward();
    }
    if (ryo <= 0) return;
    if (world.progression) {
        world.progression->ryo += ryo;
    }
    if (world.spawnFloatingText) {
        world.spawnFloatingText({target->center().x, target->position().y - 18.0f},
                                "+" + std::to_string(ryo) + " RYO", {255, 215, 105, 255});
    }
}

} // namespace

Entity* CombatSystem::findExecutableTarget(const Player& player,
                                           const std::vector<std::unique_ptr<Entity>>& entities) const {
    if (!player.isAlive() || player.isYoungMode()) return nullptr;
    Entity* best = nullptr;
    float bestDist = 46.0f;
    Vec2 pc = player.center();

    for (const auto& e : entities) {
        if (!e || !e->isAlive() || !e->isEnemy() || !e->isStaggered()) continue;
        float dx = std::abs(e->center().x - pc.x);
        float dy = std::abs(e->center().y - pc.y);
        if (dx <= bestDist && dy <= 34.0f) {
            bestDist = dx;
            best = e.get();
        }
    }
    return best;
}

void CombatSystem::resolve(Player& player,
                           std::vector<std::unique_ptr<Entity>>& entities,
                           std::vector<Projectile>& projectiles,
                           WorldContext& world,
                           CampaignStats& stats) {
    resolveHitboxes(player, entities, world, stats);
    resolveProjectiles(player, entities, projectiles, world, stats);
    if (world.hitboxes) {
        world.hitboxes->clear();
    }
    player.setExecutableTarget(findExecutableTarget(player, entities));
}

void CombatSystem::resolveHitboxes(Player& player,
                                   std::vector<std::unique_ptr<Entity>>& entities,
                                   WorldContext& world,
                                   CampaignStats& stats) {
    if (!world.hitboxes) return;
    auto& hitboxes = world.hitboxes->activeHitboxes();

    float parryPosturePenalty = 48.0f;
    int riposteHeal = 0;
    Color trailCol{255, 220, 140, 255};
    if (world.progression) {
        const SwordSpec& sw = world.progression->activeSword();
        parryPosturePenalty += sw.parryPostureBonus;
        riposteHeal = sw.lifestealOnFinish;
        trailCol = sw.trailColor;
    }

    for (auto& hb : hitboxes) {
        if (hb.isPlayerAttack) {
            for (auto& ePtr : entities) {
                Entity* target = ePtr.get();
                if (!target || !target->isAlive() || !target->isEnemy()) continue;
                if (target->isInvincible() || world.hitboxes->hasHit(hb.attackId, target)) continue;
                if (!hb.box.intersects(target->getHurtbox())) continue;

                world.hitboxes->markHit(hb.attackId, target);
                Vec2 clashPos{(hb.box.center().x + target->center().x) * 0.5f, target->center().y - 4.0f};
                Vec2 kb{hb.data.knockbackX, hb.data.knockbackY};

                if (target->isBlocking(hb.dir) && !hb.data.breaksGuard) {
                    target->onBlocked(hb.data.chipPostureOnBlock, kb, world);
                    world.requestHitstop(0.03f);
                } else {
                    bool wasAlive = target->isAlive();
                    target->onHurt(hb.data.damage, hb.data.postureDamage, kb, hb.data.breaksGuard, world);
                    player.incrementCombo();
                    if (world.onTutorialEvent) {
                        if (hb.data.isRiposte) world.onTutorialEvent("riposte");
                        else if (hb.data.isIaijutsu) world.onTutorialEvent("iaijutsu");
                        else if (hb.data.breaksGuard) world.onTutorialEvent("heavy");
                    }
                    if (hb.data.isIaijutsu) {
                        if (world.spawnFloatingText) {
                            world.spawnFloatingText({target->center().x, target->position().y - 18.0f},
                                                    "IAIJUTSU!", {125, 245, 255, 255});
                        }
                        if (world.particles) {
                            world.particles->spawnShockwaveRing(clashPos, 30.0f, {125, 245, 255, 235}, 0.28f);
                        }
                    } else if (hb.data.isHeavy || hb.data.isRiposte) {
                        player.addFocus(14.0f);
                    } else if (!hb.data.isExecution) {
                        player.addFocus(6.0f);
                    }
                    if (hb.data.isRiposte && riposteHeal > 0) {
                        player.healDirect(riposteHeal);
                        if (world.spawnFloatingText) {
                            world.spawnFloatingText({player.center().x, player.position().y - 12.0f},
                                                    "+" + std::to_string(riposteHeal) + " HP", {120, 245, 185, 255});
                        }
                    }
                    world.requestHitstop(hb.data.hitstopSec);
                    if (world.camera) world.camera->addTrauma(hb.data.shakeTrauma);
                    if (world.particles) {
                        world.particles->spawnHitSparks(clashPos, hb.dir,
                            hb.data.isIaijutsu ? Color{120, 245, 255, 255} : trailCol);
                    }
                    if (world.audio) world.audio->playSound("assets/audio/sfx_hit.wav");
                    if (wasAlive && !target->isAlive()) {
                        rewardKill(player, target, world, stats);
                    }
                }
            }
        } else {
            if (!player.isAlive() || world.hitboxes->hasHit(hb.attackId, &player)) continue;
            if (!hb.box.intersects(player.getHurtbox())) continue;

            bool pointBlankGuard = (player.state() == PlayerState::Guard && !player.isYoungMode() &&
                                    hb.owner && std::abs(hb.owner->center().x - player.center().x) < 18.0f);
            bool validGuardAngle = player.isBlocking(hb.dir) || pointBlankGuard;

            if (hb.data.parryable && player.isInParryWindow() && validGuardAngle) {
                world.hitboxes->markHit(hb.attackId, &player);
                Vec2 clashPos{(player.center().x + hb.box.center().x) * 0.5f, player.center().y - 4.0f};
                ++stats.totalParries;
                if (world.progression && !world.isTutorialChapter) world.progression->ryo += 2;
                player.onSuccessfulParry(world);
                if (world.onTutorialEvent) world.onTutorialEvent("parry");
                if (world.spawnFloatingText) {
                    world.spawnFloatingText({player.center().x, player.position().y - 16.0f},
                                            "PARRY!", {255, 225, 115, 255});
                }
                if (world.particles) {
                    world.particles->spawnParrySparks(clashPos, player.facing());
                }
                if (hb.owner) {
                    hb.owner->onParried(&player, parryPosturePenalty, world);
                }
                continue;
            }

            if (player.isInvincible()) continue;

            world.hitboxes->markHit(hb.attackId, &player);
            Vec2 kb{hb.data.knockbackX, hb.data.knockbackY};

            if (!hb.data.breaksGuard && validGuardAngle) {
                player.onBlocked(hb.data.chipPostureOnBlock, kb, world);
                world.requestHitstop(0.03f);
            } else {
                int prevHp = player.hp();
                player.onHurt(hb.data.damage, hb.data.postureDamage, kb, hb.data.breaksGuard, world);
                stats.damageTaken += std::max(0, prevHp - player.hp());
                world.requestHitstop(hb.data.hitstopSec);
                if (!player.isAlive()) {
                    ++stats.totalDeaths;
                }
            }
        }
    }
}

void CombatSystem::resolveProjectiles(Player& player,
                                      std::vector<std::unique_ptr<Entity>>& entities,
                                      std::vector<Projectile>& projectiles,
                                      WorldContext& world,
                                      CampaignStats& stats) {
    for (auto& proj : projectiles) {
        if (!proj.isActive()) continue;
        Rect pBox = proj.bounds();

        if (proj.isFromPlayer()) {
            for (auto& ePtr : entities) {
                Entity* target = ePtr.get();
                if (!target || !target->isAlive() || !target->isEnemy()) continue;
                if (pBox.intersects(target->getHurtbox())) {
                    bool wasAlive = target->isAlive();
                    float dirSign = (proj.velocity().x >= 0.0f) ? 1.0f : -1.0f;
                    if (auto* en = dynamic_cast<Enemy*>(target)) {
                        en->onHitByProjectile(proj.damage(), proj.postureDamage(),
                                              {dirSign * 65.0f, -20.0f}, world);
                    } else {
                        target->onHurt(proj.damage(), proj.postureDamage(),
                                       {dirSign * 65.0f, -20.0f}, false, world);
                    }
                    player.incrementCombo();
                    if (world.onTutorialEvent && proj.kind() == ProjectileKind::Kunai) {
                        world.onTutorialEvent("kunai");
                    }
                    proj.deactivate();
                    if (world.particles) {
                        world.particles->spawnHitSparks(target->center(),
                            dirSign >= 0 ? Direction::Right : Direction::Left, {140, 245, 255, 255});
                    }
                    if (world.audio) world.audio->playSound("assets/audio/sfx_hit.wav", 0.85f);
                    if (wasAlive && !target->isAlive()) {
                        rewardKill(player, target, world, stats);
                    }
                    break;
                }
            }
        } else {
            if (!player.isAlive()) continue;
            if (!pBox.intersects(player.getHurtbox())) continue;

            Direction incomingDir = (proj.velocity().x >= 0.0f) ? Direction::Right : Direction::Left;
            if (player.isInParryWindow() && player.isBlocking(incomingDir)) {
                ++stats.totalParries;
                if (world.progression && !world.isTutorialChapter) world.progression->ryo += 2;
                player.onSuccessfulParry(world);
                if (world.onTutorialEvent) world.onTutorialEvent("parry");
                proj.reflect({-proj.velocity().x * 1.45f, -proj.velocity().y * 1.45f}, true);
                if (world.spawnFloatingText) {
                    world.spawnFloatingText({player.center().x, player.position().y - 16.0f},
                                            "DEFLECT!", {125, 245, 255, 255});
                }
                if (world.particles) {
                    world.particles->spawnParrySparks(player.center(), player.facing());
                }
            } else if (player.isInvincible()) {
                continue;
            } else if (player.isBlocking(incomingDir) && proj.kind() != ProjectileKind::CrimsonWave) {
                player.onBlocked(proj.postureDamage() * 0.7f,
                                 {(proj.velocity().x >= 0 ? 1.0f : -1.0f) * 60.0f, 0.0f}, world);
                proj.deactivate();
            } else {
                int prevHp = player.hp();
                player.onHurt(proj.damage(), proj.postureDamage(),
                              {(proj.velocity().x >= 0 ? 1.0f : -1.0f) * 90.0f, -35.0f},
                              proj.kind() == ProjectileKind::CrimsonWave, world);
                stats.damageTaken += std::max(0, prevHp - player.hp());
                proj.deactivate();
                if (!player.isAlive()) ++stats.totalDeaths;
            }
        }
    }
}

} // namespace kurokiri
