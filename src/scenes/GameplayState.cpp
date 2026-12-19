#include "scenes/GameplayState.hpp"

#include "core/AudioManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "entities/EnemyArchetypes.hpp"
#include "entities/NPC.hpp"
#include "graphics/BitmapFont.hpp"
#include "scenes/CombatGuide.hpp"
#include "scenes/FlashbackState.hpp"
#include "scenes/GameOverState.hpp"
#include "scenes/PauseState.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/ShopState.hpp"
#include "scenes/VictoryState.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace kurokiri {

GameplayState::GameplayState(std::string chapterPath)
    : chapterPath_(std::move(chapterPath)) {}

void GameplayState::onEnter(Engine& engine) {
    loadChapter(engine);
    onChapterLoaded(engine);
}

void GameplayState::onExit(Engine& engine) {
    engine.input().setActionFilter(false);
}

void GameplayState::loadChapter(Engine& engine) {
    if (!ChapterData::loadFromFile(chapterPath_, chapter_)) {
        chapter_.title = "FALLBACK";
        chapter_.theme = ChapterTheme::Alley;
    }

    tileMap_.loadTileset(engine.resources(), "assets/tiles/tileset_master.png");
    tileMap_.buildFromRows(chapter_.mapRows, chapter_.theme);

    bg_.loadTheme(engine.resources(), chapter_.theme);
    bg_.setAtmosphereTint({0, 0, 0, 0});

    particles_.clear();
    hitboxes_.clear();
    projectiles_.clear();
    entities_.clear();
    activeBoss_ = nullptr;

    director_.init(engine.resources());
    director_.resetOverlays();

    rainIntensity_ = chapter_.rainIntensity;
    sakuraIntensity_ = chapter_.sakuraIntensity;
    emberIntensity_ = chapter_.emberIntensity;

    player_ = Player();
    player_.init(engine.resources(), chapter_.youngFlashback);
    player_.syncProgression(engine.progression());
    player_.setPosition(chapter_.playerSpawn);
    checkpointPos_ = chapter_.playerSpawn;
    floatingTexts_.clear();
    nearShrine_ = false;
    tutorialProgress_.assign(chapter_.tutorials.size(), TutorialProgress{});

    for (const auto& sp : chapter_.spawns) {
        std::unique_ptr<Entity> ent;
        if (sp.type == "thug" || sp.type == "sparrer" || sp.type == "blocker") {
            auto e = std::make_unique<FootSoldier>();
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            e->setPatrolRange(sp.patrolRange);
            if (chapter_.youngFlashback) e->setFlashbackWeakened();
            else if (sp.type == "sparrer") e->setTutorialSparrer(false);
            else if (sp.type == "blocker") e->setTutorialSparrer(true);
            ent = std::move(e);
        } else if (sp.type.rfind("doll_", 0) == 0) {
            std::string role = sp.type.substr(5);
            auto e = std::make_unique<TrainingDoll>(role);
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            ent = std::move(e);
        } else if (sp.type == "archer") {
            auto e = std::make_unique<RangedEnemy>(false);
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            e->setPatrolRange(sp.patrolRange);
            ent = std::move(e);
        } else if (sp.type == "gunner") {
            auto e = std::make_unique<RangedEnemy>(true);
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            e->setPatrolRange(sp.patrolRange);
            ent = std::move(e);
        } else if (sp.type == "brute") {
            auto e = std::make_unique<ArmoredBrute>();
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            e->setPatrolRange(sp.patrolRange);
            ent = std::move(e);
        } else if (sp.type == "assassin") {
            auto e = std::make_unique<DualAssassin>();
            e->init(engine.resources());
            e->setSpawnAnchor({sp.x, sp.y});
            e->setPatrolRange(sp.patrolRange);
            ent = std::move(e);
        } else if (sp.type.rfind("boss_", 0) == 0) {
            EnemyArchetype bt = EnemyArchetype::BossGoro;
            if (sp.type == "boss_tatsuya") bt = EnemyArchetype::BossTatsuya;
            else if (sp.type == "boss_jin") bt = EnemyArchetype::BossJin;
            else if (sp.type == "boss_kagero") bt = EnemyArchetype::BossKagero;
            else if (sp.type == "boss_kuma") bt = EnemyArchetype::BossKuma;
            else if (sp.type == "boss_daichi") bt = EnemyArchetype::BossDaichi;
            else if (sp.type == "boss_tetsuo") bt = EnemyArchetype::BossTetsuo;
            else if (sp.type == "boss_akane") bt = EnemyArchetype::BossAkane;
            else if (sp.type == "boss_kurogane") bt = EnemyArchetype::BossKurogane;
            auto b = std::make_unique<Boss>(bt);
            b->init(engine.resources());
            b->setSpawnAnchor({sp.x, sp.y});
            b->setPatrolRange(0.0f);
            b->setScriptedControl(true); // Boss stands poised until arena trigger/cutscene!
            activeBoss_ = b.get();
            ent = std::move(b);
        } else if (sp.type == "npc_renjiro") {
            auto n = std::make_unique<NPC>(sp.id.empty() ? "renjiro" : sp.id,
                                           "assets/sprites/npc_renjiro.png");
            n->init(engine.resources());
            n->setPosition({sp.x, sp.y});
            n->setScriptedControl(true);
            ent = std::move(n);
        }

        if (ent) {
            if (!sp.id.empty()) ent->setId(sp.id);
            ent->setFacing(sp.facing);
            entities_.push_back(std::move(ent));
        }
    }

    camera_.setBounds({0.0f, 0.0f, tileMap_.worldWidth(), tileMap_.worldHeight()});
    camera_.setManualControl(false);
    camera_.snapTo({player_.center().x, player_.center().y - 18.0f});

    bossTriggered_ = false;
    bossDefeated_ = false;
    outroStarted_ = false;
    gameOverPushed_ = false;
    deathDelayTimer_ = 0.0f;
    victoryDelayTimer_ = 0.0f;
    bossRewardBannerTimer_ = 0.0f;
    postureInfographicTimer_ = 0.0f;
    hasPendingMoveUnlock_ = false;
    bossRewardHeadline_.clear();
    bossRewardDetail_.clear();
    hitstopTimer_ = 0.0f;
    timeScale_ = 1.0f;
    wrongKeyFlashTimer_ = 0.0f;
    slowMoRetryTimer_ = 0.0f;
    guidedPrompt_ = GuidedPrompt{};
    activeSequenceDoll_ = nullptr;
    guidedPrologueDone_ = false;
    comboStep_ = 0;
    guardStep_ = 0;
    parryStep_ = 0;
    dodgeStep_ = 0;
    kunaiStep_ = 0;
    iaijutsuStep_ = 0;
    engine.input().setActionFilter(false);

    engine.audio().playMusic(chapter_.musicPath);
    if (!chapter_.ambientPath.empty()) {
        engine.audio().startAmbient(chapter_.ambientPath, 0.42f);
    } else {
        engine.audio().stopAmbient();
    }
    engine.stats().highestChapterUnlocked = std::max(engine.stats().highestChapterUnlocked, chapter_.index);
}

void GameplayState::onChapterLoaded(Engine& engine) {
    if (!chapter_.introCutscenePath.empty()) {
        startCutsceneFromFile(engine, chapter_.introCutscenePath);
    }
}

void GameplayState::onBossArenaReached(Engine& engine) {
    bossTriggered_ = true;
    hitboxes_.clear();
    projectiles_.clear();

    // Seal out any non-boss enemies so stragglers cannot bleed into the boss duel
    for (auto& e : entities_) {
        if (!e || e->isBoss() || !e->isEnemy()) continue;
        if (auto* en = dynamic_cast<Enemy*>(e.get())) {
            en->retreatOutsideArena(chapter_.arenaMinX - 8.0f);
        }
    }
    particles_.spawnShockwaveRing({chapter_.arenaMinX, 224.0f}, 36.0f, {255, 70, 85, 220}, 0.35f);

    camera_.setBounds({chapter_.arenaMinX, 0.0f,
                       chapter_.arenaMaxX - chapter_.arenaMinX, tileMap_.worldHeight()});
    if (!chapter_.bossCutscenePath.empty()) {
        startCutsceneFromFile(engine, chapter_.bossCutscenePath);
    } else if (activeBoss_) {
        activeBoss_->setScriptedControl(false);
        engine.audio().playMusic(chapter_.bossMusicPath);
    }
}

void GameplayState::startCutsceneFromFile(Engine& engine, const std::string& path) {
    if (director_.startScriptFile(engine.resources().resolvePath(path), makeCutsceneContext(engine))) {
        player_.setScriptedControl(true);
        hitboxes_.clear();
        projectiles_.clear();
    }
}

Entity* GameplayState::findEntityById(const std::string& id) const {
    if (id == "player") return const_cast<Player*>(&player_);
    for (const auto& e : entities_) {
        if (e && e->id() == id) return e.get();
    }
    return nullptr;
}

CutsceneContext GameplayState::makeCutsceneContext(Engine& engine) {
    CutsceneContext ctx;
    ctx.camera = &camera_;
    ctx.audio = &engine.audio();
    ctx.input = &engine.input();
    ctx.resources = &engine.resources();
    ctx.weather = {&rainIntensity_, &sakuraIntensity_, &emberIntensity_, &bg_};
    ctx.findEntity = [this](const std::string& id) { return findEntityById(id); };
    return ctx;
}

WorldContext GameplayState::makeWorldContext(Engine& engine) {
    WorldContext w;
    w.tileMap = &tileMap_;
    w.particles = &particles_;
    w.camera = &camera_;
    w.audio = &engine.audio();
    w.resources = &engine.resources();
    w.hitboxes = &hitboxes_;
    w.input = director_.isActive() ? nullptr : &engine.input();
    w.player = &player_;
    w.progression = &engine.progression();
    w.hitstopTimer = &hitstopTimer_;
    w.isTutorialChapter = chapter_.isTutorial;
    w.spawnProjectile = [this, &engine](ProjectileKind kind, Vec2 pos, Vec2 vel,
                                          int dmg, float postureDmg, bool fromPlayer) {
        if (bossTriggered_ && !bossDefeated_ &&
            (pos.x < chapter_.arenaMinX + 1.0f || pos.x > chapter_.arenaMaxX - 1.0f)) {
            return;
        }
        projectiles_.emplace_back(kind, pos, vel, dmg, postureDmg, fromPlayer, &engine.resources());
    };
    w.triggerCutscene = [this, &engine](const std::string& /*id*/) {
        if (!chapter_.midBossCutscenePath.empty()) {
            startCutsceneFromFile(engine, chapter_.midBossCutscenePath);
        }
    };
    w.onExecutionComplete = [this, &engine](bool killed, Entity* victim) {
        ++engine.stats().totalExecutions;
        recordTutorialEvent(engine, "execute");
        if (killed && (!victim || !victim->isBoss())) {
            ++engine.stats().totalKills;
            player_.addKunai(1);
            if (chapter_.isTutorial) {
                floatingTexts_.push_back({{player_.center().x, player_.position().y - 18.0f},
                                          {0.0f, -26.0f}, "EXECUTED! (PRACTICE)",
                                          {255, 110, 120, 255}, 0.95f, 0.95f});
                return;
            }
            int ryo = 12;
            if (auto* en = dynamic_cast<Enemy*>(victim)) {
                ryo = en->ryoReward() + 4;
            }
            engine.progression().ryo += ryo;
            floatingTexts_.push_back({{player_.center().x, player_.position().y - 18.0f},
                                      {0.0f, -26.0f},
                                      "EXECUTED +" + std::to_string(ryo) + " RYO",
                                      {255, 110, 120, 255}, 0.95f, 0.95f});
        } else if (killed && victim && victim->isBoss()) {
            ++engine.stats().totalKills;
        }
    };
    w.spawnFloatingText = [this](Vec2 pos, const std::string& text, Color col) {
        floatingTexts_.push_back({pos, {0.0f, -24.0f}, text, col, 0.85f, 0.85f});
    };
    w.onTutorialEvent = [this, &engine](const std::string& ev) {
        recordTutorialEvent(engine, ev);
    };
    w.findRangedTarget = [this](Vec2 origin, Direction facing, bool preferHigh, Vec2& outTarget) -> bool {
        float dir = (facing == Direction::Right) ? 1.0f : -1.0f;
        float bestScore = 1e9f;
        bool found = false;
        for (const auto& ePtr : entities_) {
            if (!ePtr || !ePtr->isAlive() || !ePtr->isEnemy()) continue;
            Vec2 tc = ePtr->center();
            float dx = (tc.x - origin.x) * dir;
            float dy = tc.y - origin.y;
            if (dx < -16.0f || dx > 290.0f || std::abs(dy) > 150.0f) continue;
            if (preferHigh && dy > -14.0f) continue;
            float dist = std::hypot(std::max(0.0f, dx), dy);
            // Slightly favor elevated archers/gunners when not strictly blocked by a closer ground target
            float score = dist - (dy < -24.0f ? 28.0f : 0.0f);
            if (score < bestScore) {
                bestScore = score;
                outTarget = tc;
                found = true;
            }
        }
        return found;
    };
    return w;
}

void GameplayState::recordTutorialEvent(Engine& engine, const std::string& eventName) {
    if (chapter_.tutorials.empty()) return;
    float px = player_.center().x;
    for (std::size_t i = 0; i < chapter_.tutorials.size(); ++i) {
        const auto& td = chapter_.tutorials[i];
        auto& prog = tutorialProgress_[i];
        if (prog.completed || td.goalEvent != eventName) continue;
        // Count when inside (or slightly near) the lesson bay
        if (px >= td.minX - 64.0f && px <= td.maxX + 64.0f) {
            ++prog.count;
            if (prog.count >= td.targetCount) {
                prog.completed = true;
                engine.progression().ryo += td.rewardRyo;
                floatingTexts_.push_back({{player_.center().x, player_.position().y - 24.0f},
                                          {0.0f, -22.0f},
                                          "TRIAL MASTERED! +" + std::to_string(td.rewardRyo) + " RYO",
                                          {125, 245, 195, 255}, 1.25f, 1.25f});
                engine.audio().playSound("assets/audio/sfx_heal.wav", 0.7f);
            }
        }
    }
}

void GameplayState::respawnAtCheckpoint(Engine& engine) {
    Vec2 savedCheckpoint = checkpointPos_;
    if (bossTriggered_ && activeBoss_ && activeBoss_->isAlive()) {
        // Reset boss fight cleanly if player died inside boss arena while preserving shrine checkpoint
        loadChapter(engine);
        checkpointPos_ = savedCheckpoint;
    }

    player_.resetForRespawn(checkpointPos_);
    projectiles_.clear();
    hitboxes_.clear();
    gameOverPushed_ = false;
    deathDelayTimer_ = 0.0f;

    camera_.setBounds({0.0f, 0.0f, tileMap_.worldWidth(), tileMap_.worldHeight()});
    camera_.snapTo({player_.center().x, player_.center().y - 18.0f});
}

void GameplayState::handleInput(Engine& engine) {
    if (director_.isActive() || guidedPrompt_.active) return;

    if (engine.input().justPressed(GameAction::Pause)) {
        engine.scenes().pushState(std::make_unique<PauseState>());
        return;
    }
    if (!chapter_.youngFlashback && nearShrine_ && engine.input().justPressed(GameAction::OpenShop)) {
        recordTutorialEvent(engine, "shop");
        engine.scenes().pushState(std::make_unique<ShopState>());
        return;
    }
    if (engine.input().justPressed(GameAction::ToggleControlsHelp)) {
        showControlsOverlay_ = !showControlsOverlay_;
    }
}

void GameplayState::updateCheckpoints(Engine& engine) {
    if (checkpointBannerTimer_ > 0.0f) checkpointBannerTimer_ -= FIXED_DT;
    nearShrine_ = false;
    Vec2 pc = player_.center();
    for (auto& prop : tileMap_.props()) {
        if (prop.kind == "shrine") {
            if (std::abs(pc.x - prop.worldPos.x) < 28.0f && std::abs(pc.y - player_.bounds().bottom()) < 28.0f) {
                nearShrine_ = true;
                if (!prop.activated) {
                    prop.activated = true;
                    checkpointPos_ = {prop.worldPos.x - player_.size().x * 0.5f, prop.worldPos.y - player_.size().y - 2.0f};
                    player_.restoreFullAtCheckpoint();
                    checkpointBannerTimer_ = 2.0f;
                    particles_.spawnShockwaveRing({prop.worldPos.x, prop.worldPos.y - 8.0f}, 24.0f,
                                                  {125, 249, 255, 230}, 0.35f);
                    engine.audio().playSound("assets/audio/sfx_heal.wav");
                }
            }
        }
    }
}

void GameplayState::updateGuidedSlowMo(Engine& engine, float dt) {
    guidedAnimClock_ += dt;
    if (wrongKeyFlashTimer_ > 0.0f) {
        wrongKeyFlashTimer_ = std::max(0.0f, wrongKeyFlashTimer_ - dt);
    }
    if (slowMoRetryTimer_ > 0.0f) {
        slowMoRetryTimer_ = std::max(0.0f, slowMoRetryTimer_ - dt);
    }

    if (director_.isActive() || !player_.isAlive()) {
        timeScale_ = 1.0f;
        guidedPrompt_.active = false;
        hasPendingMoveUnlock_ = false;
        engine.input().setActionFilter(false);
        return;
    }

    // Keep player safe during Dojo doll practice
    if (chapter_.isTutorial && player_.hp() < 25) {
        player_.healDirect(40);
    }

    auto triggerPrompt = [&](GameAction req, GameAction alt, const std::string& badge,
                             const std::string& title, const std::string& hint,
                             Vec2 focus, Color col, Enemy* src) {
        guidedPrompt_.active = true;
        guidedPrompt_.requiredAction = req;
        guidedPrompt_.altAction = alt;
        guidedPrompt_.keyBadge = badge;
        guidedPrompt_.title = title;
        guidedPrompt_.hint = hint;
        guidedPrompt_.focusWorldPos = focus;
        guidedPrompt_.accentColor = col;
        guidedPrompt_.sourceEnemy = src;
        wrongKeyFlashTimer_ = 0.0f;
        timeScale_ = 0.0f;
        engine.input().setActionFilter(true, req, alt);
        engine.audio().playSound("assets/audio/sfx_glint.wav", 0.55f);
    };

    if (guidedPrompt_.active) {
        timeScale_ = 0.0f;
        // Reject wrong keys with subtle visual feedback
        if (engine.input().anyFilteredActionJustPressed()) {
            wrongKeyFlashTimer_ = 0.35f;
            engine.audio().playSound("assets/audio/sfx_ui_move.wav", 0.45f);
        }

        bool pressed = engine.input().justPressed(guidedPrompt_.requiredAction) ||
                       (guidedPrompt_.altAction != GameAction::Count &&
                        engine.input().justPressed(guidedPrompt_.altAction));
        if (pressed) {
            GameAction completedAction = guidedPrompt_.requiredAction;
            Enemy* src = guidedPrompt_.sourceEnemy;
            guidedPrompt_.active = false;
            wrongKeyFlashTimer_ = 0.0f;
            engine.input().setActionFilter(false);
            particles_.spawnShockwaveRing(guidedPrompt_.focusWorldPos, 28.0f, guidedPrompt_.accentColor, 0.25f);

            // Auto-orient Kenji toward the Doll so guided strikes & parries always face cleanly
            if (src) {
                player_.setFacing(src->center().x >= player_.center().x ? Direction::Right : Direction::Left);
            }

            auto grantMove = [&](CombatMoveBit moveBit, const std::string& label) {
                if (engine.progression().learnMove(moveBit)) {
                    floatingTexts_.push_back({{player_.center().x, player_.position().y - 24.0f},
                                              {0.0f, -22.0f},
                                              "SCROLL UPDATED [F1]: " + label,
                                              {125, 245, 255, 255}, 1.35f, 1.35f});
                }
            };

            if (chapter_.youngFlashback) {
                guidedPrologueDone_ = true;
                grantMove(CombatMoveBit::LightSlash, "LIGHT SLASH");
                timeScale_ = 1.0f;
                return;
            }

            if (completedAction == GameAction::OpenShop) {
                timeScale_ = 1.0f;
                engine.scenes().pushState(std::make_unique<ShopState>());
                return;
            }

            if (hasPendingMoveUnlock_) {
                hasPendingMoveUnlock_ = false;
                const char* moveName = "NEW TECHNIQUE";
                if (pendingMoveUnlock_ == CombatMoveBit::KunaiThrow) moveName = "KUNAI THROW";
                else if (pendingMoveUnlock_ == CombatMoveBit::IaijutsuDash) moveName = "IAIJUTSU";
                else if (pendingMoveUnlock_ == CombatMoveBit::DodgeDash) moveName = "SHADOW DODGE";
                else if (pendingMoveUnlock_ == CombatMoveBit::UnblockableEvade) moveName = "RED EVADE & PLUNGE";
                grantMove(pendingMoveUnlock_, moveName);
                timeScale_ = 1.0f;
                return;
            }

            // Advance multi-step Doll sequences and keep slow-mo active until final step!
            if (src && src->dollRole() == "combo") {
                activeSequenceDoll_ = src;
                ++comboStep_;
                player_.forceQueueCombo();
                if (comboStep_ >= 3) {
                    src->setFirstRoundGuidedDone(true);
                    grantMove(CombatMoveBit::TripleCombo, "TRIPLE COMBO");
                    activeSequenceDoll_ = nullptr;
                    timeScale_ = 1.0f;
                } else {
                    timeScale_ = 0.38f;
                }
            } else if (src && src->dollRole() == "guard") {
                activeSequenceDoll_ = src;
                ++guardStep_;
                if (guardStep_ >= 2) {
                    src->setFirstRoundGuidedDone(true);
                    grantMove(CombatMoveBit::HeavyBreak, "HEAVY & POSTURE");
                    postureInfographicTimer_ = 7.0f;
                    activeSequenceDoll_ = nullptr;
                    timeScale_ = 1.0f;
                } else {
                    timeScale_ = 0.35f;
                }
            } else if (src && src->dollRole() == "parry") {
                activeSequenceDoll_ = src;
                ++parryStep_;
                if (parryStep_ >= 3) {
                    src->setFirstRoundGuidedDone(true);
                    grantMove(CombatMoveBit::ParryRiposte, "PARRY & EXECUTE");
                    postureInfographicTimer_ = 5.0f;
                    activeSequenceDoll_ = nullptr;
                    timeScale_ = 1.0f;
                } else {
                    timeScale_ = (parryStep_ == 1) ? 0.80f : 0.45f;
                }
            } else if (src && src->dollRole() == "unblockable") {
                activeSequenceDoll_ = src;
                ++dodgeStep_;
                if (dodgeStep_ >= 2) {
                    src->setFirstRoundGuidedDone(true);
                    grantMove(CombatMoveBit::UnblockableEvade, "RED EVADE & PLUNGE");
                    activeSequenceDoll_ = nullptr;
                    timeScale_ = 1.0f;
                } else {
                    timeScale_ = 0.36f;
                }
            } else if (src && src->dollRole() == "kunai") {
                activeSequenceDoll_ = src;
                ++kunaiStep_;
                player_.forceQueueCombo();
                if (kunaiStep_ >= 2) {
                    src->setFirstRoundGuidedDone(true);
                    grantMove(CombatMoveBit::KunaiThrow, "KUNAI THROW");
                    activeSequenceDoll_ = nullptr;
                    timeScale_ = 1.0f;
                } else {
                    timeScale_ = 0.40f;
                }
            } else if (src && src->dollRole() == "iaijutsu") {
                ++iaijutsuStep_;
                src->setFirstRoundGuidedDone(true);
                grantMove(CombatMoveBit::IaijutsuDash, "IAIJUTSU");
                activeSequenceDoll_ = nullptr;
                timeScale_ = 1.0f;
            } else {
                timeScale_ = 1.0f;
            }
        }
        return;
    }

    // Prologue Pre-Level: Slow down and teach Single Light Slash [J / Z] on first soldier
    if (chapter_.youngFlashback) {
        if (!guidedPrologueDone_) {
            Vec2 pc = player_.center();
            for (const auto& ePtr : entities_) {
                if (!ePtr || !ePtr->isAlive() || !ePtr->isEnemy()) continue;
                float dx = std::abs(ePtr->center().x - pc.x);
                if (dx < 130.0f) {
                    timeScale_ = math::lerp(timeScale_, 0.25f, math::clamp(dt * 10.0f, 0.0f, 1.0f));
                    if (dx < 58.0f) {
                        triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                                      "LIGHT SLASH (1/1)", "Press [J / Z] to strike the syndicate soldier!",
                                      ePtr->center(), {225, 235, 255, 255}, nullptr);
                    }
                    return;
                }
            }
        }
        timeScale_ = 1.0f;
        return;
    }

    // Mistake Detection & Doll Sequence Reset (keeps slowdown active on retry!)
    bool playerTookDamage = player_.consumeRecentDamage();
    WorldContext dummyWorld = makeWorldContext(engine);

    auto failAndResetDoll = [&](Enemy* doll, const std::string& msg) {
        if (!doll) return;
        doll->resetDollForRetry(&dummyWorld);
        // If player is standing right on top of spawnAnchor, place Doll slightly ahead within bay
        if (std::abs(player_.center().x - doll->center().x) < 42.0f) {
            float offset = (player_.center().x <= doll->center().x) ? 46.0f : -46.0f;
            Vec2 np = doll->position();
            np.x += offset;
            doll->setPosition(np);
        }
        doll->setFirstRoundGuidedDone(false);
        activeSequenceDoll_ = nullptr;
        slowMoRetryTimer_ = 0.85f;
        floatingTexts_.push_back({{doll->center().x, doll->position().y - 18.0f},
                                  {0.0f, -22.0f}, msg, {255, 110, 100, 255}, 1.15f, 1.15f});
    };

    if (activeSequenceDoll_) {
        const std::string& role = activeSequenceDoll_->dollRole();
        if (role == "combo" && comboStep_ > 0 && comboStep_ < 3) {
            if (playerTookDamage || (player_.state() != PlayerState::Light1 &&
                                     player_.state() != PlayerState::Light2 &&
                                     player_.state() != PlayerState::Light3)) {
                comboStep_ = 0;
                failAndResetDoll(activeSequenceDoll_, "COMBO DROPPED! TRY AGAIN");
                return;
            }
        } else if (role == "guard" && guardStep_ == 1) {
            if (playerTookDamage || (player_.state() != PlayerState::Heavy &&
                                     player_.state() != PlayerState::PlungeFall &&
                                     player_.state() != PlayerState::PlungeImpact &&
                                     !activeSequenceDoll_->isStaggered() &&
                                     activeSequenceDoll_->aiState() != EnemyAIState::Hurt)) {
                guardStep_ = 0;
                failAndResetDoll(activeSequenceDoll_, "MISSED! BREAK GUARD AGAIN");
                return;
            }
        } else if (role == "parry" && parryStep_ > 0 && parryStep_ < 3) {
            if (playerTookDamage ||
                (parryStep_ == 1 && activeSequenceDoll_->aiState() == EnemyAIState::Recover && !player_.canRiposte()) ||
                (parryStep_ == 2 && player_.state() != PlayerState::Riposte &&
                 !activeSequenceDoll_->isStaggered() &&
                 player_.executableTarget() == nullptr && hitstopTimer_ <= 0.0f)) {
                parryStep_ = 0;
                failAndResetDoll(activeSequenceDoll_, "TIMING MISSED! RETRY PARRY");
                return;
            }
        } else if (role == "unblockable" && dodgeStep_ == 1) {
            if (playerTookDamage) {
                dodgeStep_ = 0;
                failAndResetDoll(activeSequenceDoll_, "HIT BY SLAM! DODGE AGAIN");
                return;
            }
        } else if (role == "kunai" && kunaiStep_ == 1) {
            if (playerTookDamage || (player_.state() != PlayerState::ThrowKunai &&
                                     player_.state() != PlayerState::Light3)) {
                player_.addKunai(1);
                kunaiStep_ = 0;
                failAndResetDoll(activeSequenceDoll_, "MISSED CHASE! RETRY KUNAI");
                return;
            }
        }
    }

    // Sub-step freeze triggers for in-progress multi-step sequences!
    if (activeSequenceDoll_) {
        const std::string& role = activeSequenceDoll_->dollRole();
        if (role == "combo") {
            if (comboStep_ == 1 && player_.state() == PlayerState::Light1 && player_.stateTimer() >= 0.13f) {
                triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                              "TRIPLE COMBO (2/3)", "Chain Strike 2! Press [J / Z] NOW!",
                              activeSequenceDoll_->center(), {185, 225, 255, 255}, activeSequenceDoll_);
                return;
            }
            if (comboStep_ == 2 && player_.state() == PlayerState::Light2 && player_.stateTimer() >= 0.13f) {
                triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                              "TRIPLE COMBO (3/3)", "Finishing Strike! Press [J / Z] ONCE MORE!",
                              activeSequenceDoll_->center(), {255, 195, 120, 255}, activeSequenceDoll_);
                return;
            }
            timeScale_ = 0.38f;
            return;
        }
        if (role == "guard" && guardStep_ == 1) {
            if (hitstopTimer_ <= 0.0f &&
                (activeSequenceDoll_->isStaggered() || activeSequenceDoll_->aiState() == EnemyAIState::Hurt)) {
                if (player_.state() == PlayerState::Idle ||
                    (player_.state() == PlayerState::Heavy && player_.stateTimer() >= 0.42f)) {
                    if (player_.state() == PlayerState::Heavy) {
                        // Allow follow-up slash cleanly as Heavy completes
                        timeScale_ = 0.35f;
                        return;
                    }
                    triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                                  "PUNISH BREAK (2/2)", "Guard shattered! Press [J / Z] to strike!",
                                  activeSequenceDoll_->center(), {255, 215, 115, 255}, activeSequenceDoll_);
                    return;
                }
            }
            timeScale_ = 0.35f;
            return;
        }
        if (role == "parry") {
            if (parryStep_ == 1 && player_.canRiposte() && hitstopTimer_ <= 0.0f) {
                triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                              "FLASH RIPOSTE (2/3)", "Parry landed! Press [J / Z] to Counter-Slash!",
                              player_.center(), {255, 225, 115, 255}, activeSequenceDoll_);
                return;
            }
            if (parryStep_ == 2 &&
                (player_.executableTarget() == activeSequenceDoll_ || activeSequenceDoll_->isStaggered()) &&
                hitstopTimer_ <= 0.0f) {
                player_.setExecutableTarget(activeSequenceDoll_);
                triggerPrompt(GameAction::Execute, GameAction::LightAttack, "F / J",
                              "EXECUTION FINISHER (3/3)", "Posture broken! Press [F] to Execute!",
                              activeSequenceDoll_->center(), {255, 80, 95, 255}, activeSequenceDoll_);
                return;
            }
            timeScale_ = (parryStep_ == 1) ? 0.80f : 0.45f;
            return;
        }
        if (role == "unblockable" && dodgeStep_ == 1 && player_.state() == PlayerState::Idle) {
            player_.setFacing(activeSequenceDoll_->center().x >= player_.center().x ? Direction::Right : Direction::Left);
            triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                          "COUNTER STRIKE (2/2)", "Clean evade! Press [J / Z] to punish!",
                          activeSequenceDoll_->center(), {255, 215, 115, 255}, activeSequenceDoll_);
            return;
        }
        if (role == "kunai" && kunaiStep_ == 1 &&
            player_.state() == PlayerState::ThrowKunai && player_.stateTimer() >= 0.05f) {
            triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                          "CHASE SLICE (2/2)", "Kunai thrown! Press [J / Z] to lunge in!",
                          activeSequenceDoll_->center(), {125, 245, 255, 255}, activeSequenceDoll_);
            return;
        }
    }

    if (!chapter_.youngFlashback && !engine.progression().shrineTutorialDone && nearShrine_) {
        engine.progression().shrineTutorialDone = true;
        triggerPrompt(GameAction::OpenShop, GameAction::Count, "B / T",
                      "BLACKSMITH SHRINE", "Press [B / T] to inspect Swords & Upgrades!",
                      player_.center(), {125, 249, 255, 255}, nullptr);
        return;
    }

    // First-round slow-down as Dolls approach / telegraph!
    float desiredScale = (slowMoRetryTimer_ > 0.0f) ? 0.30f : 1.0f;
    Vec2 pc = player_.center();

    for (const auto& ePtr : entities_) {
        auto* en = dynamic_cast<Enemy*>(ePtr.get());
        if (!en || !en->isAlive() || !en->isTrainingDoll() || en->isFirstRoundGuidedDone()) continue;

        float dx = std::abs(en->center().x - pc.x);
        float dy = std::abs(en->center().y - pc.y);
        if (dy > 60.0f) continue;

        const std::string& role = en->dollRole();
        if (role == "combo" && comboStep_ == 0) {
            if (dx < 120.0f) desiredScale = std::min(desiredScale, 0.28f);
            if (dx <= 38.0f) {
                triggerPrompt(GameAction::LightAttack, GameAction::Count, "J / Z",
                              "TRIPLE COMBO (1/3)", "Press [J / Z] three times! Strike 1:",
                              en->center(), {185, 225, 255, 255}, en);
                return;
            }
        } else if (role == "guard" && guardStep_ == 0) {
            if (dx < 120.0f) desiredScale = std::min(desiredScale, 0.28f);
            if (en->aiState() == EnemyAIState::Block && dx <= 42.0f) {
                triggerPrompt(GameAction::HeavyAttack, GameAction::Count, "K / X",
                              "BREAK GUARD (1/2)", "Light hits bounce off! Press [K / X] Heavy Slash!",
                              en->center(), {255, 175, 70, 255}, en);
                return;
            }
        } else if (role == "parry" && parryStep_ == 0) {
            if (dx < 125.0f && (en->aiState() == EnemyAIState::Approach || en->aiState() == EnemyAIState::Windup)) {
                desiredScale = std::min(desiredScale, 0.25f);
            }
            if (en->aiState() == EnemyAIState::Windup && en->windupProgress() >= 0.85f && dx <= 46.0f) {
                triggerPrompt(GameAction::ParryBlock, GameAction::Count, "L / C",
                              "GOLD GLINT: PARRY (1/3)", "Tap [L / C] RIGHT NOW to deflect!",
                              en->center(), {255, 215, 95, 255}, en);
                return;
            }
            if (playerTookDamage && dx < 95.0f) {
                failAndResetDoll(en, "HIT! WATCH GOLD GLINT");
                return;
            }
        } else if (role == "unblockable" && dodgeStep_ == 0) {
            if (dx < 125.0f && (en->aiState() == EnemyAIState::Approach || en->aiState() == EnemyAIState::Windup)) {
                desiredScale = std::min(desiredScale, 0.26f);
            }
            if (en->aiState() == EnemyAIState::Windup && en->windupProgress() >= 0.72f && dx <= 44.0f) {
                triggerPrompt(GameAction::Dash, GameAction::Count, "SHIFT / V",
                              "RED GLINT: DODGE! (1/2)", "Unblockable! Press [SHIFT] to dodge through!",
                              en->center(), {255, 75, 85, 255}, en);
                return;
            }
            if (playerTookDamage && dx < 95.0f) {
                failAndResetDoll(en, "CRUSHED! DODGE RED GLINT");
                return;
            }
        } else if (role == "kunai" && kunaiStep_ == 0) {
            if (dx < 190.0f && en->aiState() == EnemyAIState::Windup) {
                desiredScale = std::min(desiredScale, 0.24f);
                if (en->windupProgress() >= 0.35f) {
                    triggerPrompt(GameAction::ThrowKunai, GameAction::Count, "Q / U",
                                  "KUNAI INTERRUPT (1/2)", "Press [Q / U] to throw Kunai & interrupt!",
                                  en->center(), {125, 245, 255, 255}, en);
                    return;
                }
            }
        } else if (role == "iaijutsu" && iaijutsuStep_ == 0) {
            if (dx < 130.0f) desiredScale = std::min(desiredScale, 0.28f);
            if (dx <= 84.0f) {
                triggerPrompt(GameAction::Iaijutsu, GameAction::Count, "E / I",
                              "IAIJUTSU DRAW (1/1)", "Press [E / I] to dash-slash straight through!",
                              en->center(), {215, 145, 255, 255}, en);
                return;
            }
        }
    }

    // Later-stage live combat slow-down lessons against real enemies (no dolls!)
    if (!chapter_.isTutorial && !chapter_.youngFlashback) {
        const auto& prog = engine.progression();
        for (const auto& ePtr : entities_) {
            auto* en = dynamic_cast<Enemy*>(ePtr.get());
            if (!en || !en->isAlive() || en->isTrainingDoll()) continue;

            float dx = std::abs(en->center().x - pc.x);
            float dy = std::abs(en->center().y - pc.y);

            if (chapter_.id == "ch1" && !prog.hasMove(CombatMoveBit::KunaiThrow) &&
                en->archetype() == EnemyArchetype::Archer && player_.kunaiCount() > 0 && dx < 190.0f) {
                desiredScale = std::min(desiredScale, 0.28f);
                if (dx <= 155.0f) {
                    pendingMoveUnlock_ = CombatMoveBit::KunaiThrow;
                    hasPendingMoveUnlock_ = true;
                    triggerPrompt(GameAction::ThrowKunai, GameAction::Count, "Q / U",
                                  "ROOFTOP ARCHER: KUNAI", "Elevated foe! Press [Q / U] to throw aimed Kunai!",
                                  en->center(), {125, 245, 255, 255}, en);
                    return;
                }
            } else if (chapter_.id == "ch2" && !prog.hasMove(CombatMoveBit::IaijutsuDash) &&
                       en->archetype() == EnemyArchetype::FootSoldier && player_.isGrounded() &&
                       player_.stamina() >= 28.0f && dx < 115.0f && dy <= 48.0f) {
                desiredScale = std::min(desiredScale, 0.28f);
                if (dx <= 74.0f) {
                    pendingMoveUnlock_ = CombatMoveBit::IaijutsuDash;
                    hasPendingMoveUnlock_ = true;
                    triggerPrompt(GameAction::Iaijutsu, GameAction::Count, "E / I",
                                  "IAIJUTSU QUICK-DRAW", "Press [E / I] to sheath dash-slash through guards!",
                                  en->center(), {215, 145, 255, 255}, en);
                    return;
                }
            } else if (chapter_.id == "ch3" && !prog.hasMove(CombatMoveBit::DodgeDash) &&
                       en->archetype() == EnemyArchetype::DualAssassin &&
                       player_.stamina() >= 24.0f && dx < 105.0f && dy <= 50.0f) {
                desiredScale = std::min(desiredScale, 0.26f);
                if (en->aiState() == EnemyAIState::Windup || dx <= 54.0f) {
                    pendingMoveUnlock_ = CombatMoveBit::DodgeDash;
                    hasPendingMoveUnlock_ = true;
                    triggerPrompt(GameAction::Dash, GameAction::Count, "SHIFT / V",
                                  "SHADOW DODGE DASH", "Swift Assassin! Press [SHIFT / V] to dodge with i-frames!",
                                  en->center(), {125, 220, 255, 255}, en);
                    return;
                }
            } else if (chapter_.id == "ch4" && !prog.hasMove(CombatMoveBit::UnblockableEvade) &&
                       en->aiState() == EnemyAIState::Windup && en->isAttackUnblockable() &&
                       player_.stamina() >= 24.0f && dx < 95.0f && dy <= 52.0f) {
                desiredScale = std::min(desiredScale, 0.26f);
                if (en->windupProgress() >= 0.55f && dx <= 76.0f) {
                    pendingMoveUnlock_ = CombatMoveBit::UnblockableEvade;
                    hasPendingMoveUnlock_ = true;
                    triggerPrompt(GameAction::Dash, GameAction::Count, "SHIFT / V",
                                  "RED GLINT: EVADE!", "Red slashes break Guard! [SHIFT] to evade or Jump+[K] Plunge!",
                                  en->center(), {255, 75, 85, 255}, en);
                    return;
                }
            }
        }
    }

    timeScale_ = math::lerp(timeScale_, desiredScale, math::clamp(dt * 10.0f, 0.0f, 1.0f));
}

void GameplayState::update(Engine& engine, float dt) {
    int restartMode = engine.scenes().consumePendingRestartMode();
    if (restartMode == 1) {
        respawnAtCheckpoint(engine);
        return;
    } else if (restartMode == 2) {
        loadChapter(engine);
        onChapterLoaded(engine);
        return;
    } else if (restartMode == 3) {
        player_.syncProgression(engine.progression());
        player_.refillSupplies();
    } else if (restartMode == 4) {
        player_.syncProgression(engine.progression());
    }

    updateGuidedSlowMo(engine, dt);

    if (guidedPrompt_.active) {
        // Keep camera & shimmer alive while world freezes waiting for key press
        camera_.update(dt);
        particles_.update(dt * 0.08f);
        return;
    }

    float simDt = dt * timeScale_;

    if (!director_.isActive()) {
        engine.stats().totalTimeSec += dt;
    }

    auto cctx = makeCutsceneContext(engine);
    bool wasCutscene = director_.isActive();
    director_.update(dt, cctx);
    if (wasCutscene && !director_.isActive()) {
        if (bossTriggered_ && activeBoss_ && activeBoss_->isAlive()) {
            activeBoss_->setScriptedControl(false);
            engine.audio().playMusic(chapter_.bossMusicPath);
        }
    }

    bg_.update(simDt);
    tileMap_.update(simDt);
    camera_.update(dt);

    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::max(0.0f, hitstopTimer_ - dt);
        particles_.update(dt * 0.35f);
        return;
    }

    WorldContext world = makeWorldContext(engine);

    player_.update(simDt, world);
    for (auto& e : entities_) {
        if (!e) continue;
        if (bossTriggered_ && !bossDefeated_ && !e->isBoss() && e->isEnemy()) {
            // Keep non-boss units outside the sealed boss arena during active boss combat
            if (auto* en = dynamic_cast<Enemy*>(e.get())) {
                if (en->bounds().right() > chapter_.arenaMinX - 8.0f) {
                    en->retreatOutsideArena(chapter_.arenaMinX - 8.0f);
                }
            }
            continue;
        }
        if (!director_.isActive() || e->isScripted()) {
            e->update(simDt, world);
        }
    }

    if (bossTriggered_ && !bossDefeated_) {
        Vec2 pp = player_.position();
        pp.x = math::clamp(pp.x, chapter_.arenaMinX + 4.0f, chapter_.arenaMaxX - player_.size().x - 4.0f);
        player_.setPosition(pp);
    }

    for (auto& p : projectiles_) {
        p.update(simDt, world);
        Vec2 pc = p.bounds().center();
        if (bossTriggered_ && !bossDefeated_ && p.isActive() &&
            (pc.x <= chapter_.arenaMinX + 2.0f || pc.x >= chapter_.arenaMaxX - 2.0f)) {
            particles_.spawnHitSparks(pc,
                                      p.velocity().x >= 0.0f ? Direction::Left : Direction::Right,
                                      {255, 95, 110, 240});
            p.deactivate();
        }
    }
    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const Projectile& p) { return !p.isActive(); }),
        projectiles_.end()
    );

    if (!director_.isActive()) {
        combat_.resolve(player_, entities_, projectiles_, world, engine.stats());
        updateCheckpoints(engine);
    }

    if (!director_.isActive()) {
        camera_.follow(player_.center(), player_.facing(), dt);
    }

    particles_.emitWeather(camera_.visibleWorldRect(), rainIntensity_, sakuraIntensity_, emberIntensity_, simDt);
    particles_.update(simDt);

    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos += ft.vel * dt;
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end()
    );

    // Trigger Boss Arena confrontation
    if (!bossTriggered_ && !director_.isActive() && player_.position().x >= chapter_.bossTriggerX) {
        onBossArenaReached(engine);
    }

    // Handle Player Death -> GameOverState
    if (!player_.isAlive() && !gameOverPushed_ && !director_.isActive()) {
        deathDelayTimer_ += dt;
        if (deathDelayTimer_ >= 1.15f) {
            gameOverPushed_ = true;
            engine.scenes().pushState(std::make_unique<GameOverState>());
        }
    }

    if (bossRewardBannerTimer_ > 0.0f) {
        bossRewardBannerTimer_ = std::max(0.0f, bossRewardBannerTimer_ - dt);
    }
    if (postureInfographicTimer_ > 0.0f) {
        postureInfographicTimer_ = std::max(0.0f, postureInfographicTimer_ - dt);
    }

    // Handle Boss Defeat -> Award Boss Bounty & Relic -> Outro Cutscene -> Next Chapter / Victory
    if (activeBoss_ && !activeBoss_->isAlive() && !bossDefeated_) {
        bossDefeated_ = true;
        victoryDelayTimer_ = 0.0f;
        engine.audio().stopMusic(600);

        const BossRewardSpec& rewardSpec = getBossRewardSpec(activeBoss_->archetype());
        bool relicNew = false;
        int ryoEarned = applyBossReward(activeBoss_->archetype(), engine.progression(), &relicNew);
        player_.syncProgression(engine.progression());
        player_.refillSupplies();
        player_.healDirect(40);

        bossRewardBannerTimer_ = 2.6f;
        bossRewardHeadline_ = activeBoss_->displayName() + " VANQUISHED!";
        bossRewardDetail_ = "+" + std::to_string(ryoEarned) + " RYO  |  " +
                            (relicNew ? std::string(rewardSpec.relicLabel) : std::string("SUPPLIES REFILLED"));
        particles_.spawnShockwaveRing(activeBoss_->center(), 48.0f, {255, 215, 110, 240}, 0.45f);
        engine.audio().playSound("assets/audio/sfx_heal.wav", 0.9f);
    }

    if (bossDefeated_) {
        victoryDelayTimer_ += dt;
        if (!outroStarted_ && victoryDelayTimer_ >= 2.6f) {
            outroStarted_ = true;
            if (!chapter_.outroCutscenePath.empty()) {
                startCutsceneFromFile(engine, chapter_.outroCutscenePath);
            }
        }
        if (outroStarted_ && !director_.isActive()) {
            if (!chapter_.nextChapterPath.empty()) {
                engine.scenes().changeState(std::make_unique<GameplayState>(chapter_.nextChapterPath));
            } else {
                engine.scenes().changeState(std::make_unique<VictoryState>());
            }
        }
    }
}

void GameplayState::renderPostWorldOverlay(Engine& /*engine*/, SDL_Renderer* /*renderer*/) {}

void GameplayState::render(Engine& engine, SDL_Renderer* renderer) {
    bg_.render(renderer, camera_);
    tileMap_.render(renderer, camera_);

    for (const auto& e : entities_) {
        if (e) e->render(renderer, camera_);
    }
    player_.render(renderer, camera_);

    for (const auto& p : projectiles_) {
        p.render(renderer, camera_);
    }

    // Visual Crimson Ward Seal at Western Boss Arena Gate during active Boss Battle
    if (bossTriggered_ && !bossDefeated_) {
        Vec2 gateTop = camera_.worldToScreen({chapter_.arenaMinX, 0.0f});
        Vec2 gateBot = camera_.worldToScreen({chapter_.arenaMinX, tileMap_.worldHeight()});
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        uint8_t alpha = static_cast<uint8_t>(145 + 65 * std::sin(guidedAnimClock_ * 7.0f));
        SDL_SetRenderDrawColor(renderer, 225, 45, 65, alpha);
        SDL_RenderDrawLine(renderer, static_cast<int>(gateTop.x), static_cast<int>(gateTop.y),
                           static_cast<int>(gateBot.x), static_cast<int>(gateBot.y));
        SDL_SetRenderDrawColor(renderer, 255, 145, 130, static_cast<uint8_t>(alpha / 2));
        SDL_RenderDrawLine(renderer, static_cast<int>(gateTop.x) + 1, static_cast<int>(gateTop.y),
                           static_cast<int>(gateBot.x) + 1, static_cast<int>(gateBot.y));
    }

    particles_.render(renderer, camera_);

    for (const auto& ft : floatingTexts_) {
        Vec2 sp = camera_.worldToScreen(ft.pos);
        uint8_t a = static_cast<uint8_t>(math::clamp(ft.life / ft.maxLife, 0.0f, 1.0f) * 255.0f);
        Color col{ft.color.r, ft.color.g, ft.color.b, a};
        engine.font().drawText(renderer, ft.text, static_cast<int>(sp.x), static_cast<int>(sp.y),
                               col, 1, TextAlign::Center);
    }

    renderPostWorldOverlay(engine, renderer);

    if (!director_.isActive()) {
        renderHUD(engine, renderer);
        renderGuidedPrompt(engine, renderer);
    }
    director_.render(renderer, engine.font());
}

void GameplayState::renderGuidedPrompt(Engine& engine, SDL_Renderer* renderer) const {
    if (!guidedPrompt_.active) return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    // Subtle slow-motion focus dim
    SDL_SetRenderDrawColor(renderer, 6, 8, 16, 105);
    SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
    SDL_RenderFillRect(renderer, &full);

    // Pulsing focus ring around target actor / glint in world space
    Vec2 sp = camera_.worldToScreen(guidedPrompt_.focusWorldPos);
    float pulse = 20.0f + 5.0f * std::sin(guidedAnimClock_ * 8.0f);
    SDL_SetRenderDrawColor(renderer, guidedPrompt_.accentColor.r, guidedPrompt_.accentColor.g,
                           guidedPrompt_.accentColor.b, 235);
    constexpr int kSegs = 24;
    for (int i = 0; i < kSegs; ++i) {
        float a0 = (i / static_cast<float>(kSegs)) * 6.283185f;
        float a1 = ((i + 1) / static_cast<float>(kSegs)) * 6.283185f;
        SDL_RenderDrawLine(renderer,
            static_cast<int>(sp.x + std::cos(a0) * pulse),
            static_cast<int>(sp.y + std::sin(a0) * pulse),
            static_cast<int>(sp.x + std::cos(a1) * pulse),
            static_cast<int>(sp.y + std::sin(a1) * pulse));
    }

    // Focused key-prompt card placed in lower-center (not top of screen!)
    Color borderCol = (wrongKeyFlashTimer_ > 0.0f) ? Color{255, 75, 85, 255} : guidedPrompt_.accentColor;
    int boxW = 290;
    int boxH = 44;
    int boxX = (VIRTUAL_WIDTH - boxW) / 2;
    int boxY = VIRTUAL_HEIGHT - 64;
    SDL_SetRenderDrawColor(renderer, 12, 12, 22, 238);
    SDL_Rect card{boxX, boxY, boxW, boxH};
    SDL_RenderFillRect(renderer, &card);
    SDL_SetRenderDrawColor(renderer, borderCol.r, borderCol.g, borderCol.b, 255);
    SDL_RenderDrawRect(renderer, &card);

    // Highlighted Key Badge on left side of card
    SDL_Rect keyBox{boxX + 6, boxY + 7, 66, 30};
    SDL_SetRenderDrawColor(renderer, borderCol.r, borderCol.g, borderCol.b, 48);
    SDL_RenderFillRect(renderer, &keyBox);
    SDL_SetRenderDrawColor(renderer, borderCol.r, borderCol.g, borderCol.b, 255);
    SDL_RenderDrawRect(renderer, &keyBox);

    const auto& font = engine.font();
    font.drawText(renderer, guidedPrompt_.keyBadge, keyBox.x + keyBox.w / 2, keyBox.y + 11,
                  {255, 255, 255, 255}, 1, TextAlign::Center);
    font.drawText(renderer, guidedPrompt_.title, boxX + 80, boxY + 7, borderCol, 1);
    std::string shownHint = (wrongKeyFlashTimer_ > 0.0f)
        ? ("WRONG KEY! Press [" + guidedPrompt_.keyBadge + "] only.")
        : guidedPrompt_.hint;
    font.drawWrapped(renderer, shownHint, boxX + 80, boxY + 19, boxW - 86,
                     (wrongKeyFlashTimer_ > 0.0f) ? Color{255, 130, 135, 255} : Color{235, 238, 248, 255}, 1);
}

void GameplayState::renderHUD(Engine& engine, SDL_Renderer* renderer) const {
    const auto& font = engine.font();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Top-left Player Status Panel
    SDL_Rect frame{8, 8, 152, 42};
    SDL_SetRenderDrawColor(renderer, 10, 9, 16, 200);
    SDL_RenderFillRect(renderer, &frame);
    SDL_SetRenderDrawColor(renderer, 90, 82, 105, 220);
    SDL_RenderDrawRect(renderer, &frame);

    // HP Bar
    float hpFrac = static_cast<float>(player_.hp()) / std::max(1, player_.maxHp());
    SDL_Rect hpBg{13, 12, 98, 7};
    SDL_SetRenderDrawColor(renderer, 38, 14, 20, 255);
    SDL_RenderFillRect(renderer, &hpBg);
    SDL_Rect hpFill{13, 12, static_cast<int>(98 * hpFrac), 7};
    SDL_SetRenderDrawColor(renderer, 208, 38, 56, 255);
    SDL_RenderFillRect(renderer, &hpFill);

    // Posture Bar
    float postFrac = math::clamp(player_.posture() / std::max(1.0f, player_.maxPosture()), 0.0f, 1.0f);
    SDL_Rect postBg{13, 21, 98, 4};
    SDL_SetRenderDrawColor(renderer, 34, 28, 16, 255);
    SDL_RenderFillRect(renderer, &postBg);
    SDL_Rect postFill{13, 21, static_cast<int>(98 * postFrac), 4};
    SDL_SetRenderDrawColor(renderer, 245, 190, 65, 255);
    SDL_RenderFillRect(renderer, &postFill);

    // Stamina Bar
    float stamFrac = math::clamp(player_.stamina() / std::max(1.0f, player_.maxStamina()), 0.0f, 1.0f);
    SDL_Rect stamBg{13, 27, 98, 4};
    SDL_SetRenderDrawColor(renderer, 16, 26, 36, 255);
    SDL_RenderFillRect(renderer, &stamBg);
    SDL_Rect stamFill{13, 27, static_cast<int>(98 * stamFrac), 4};
    SDL_SetRenderDrawColor(renderer, 110, 220, 245, 255);
    SDL_RenderFillRect(renderer, &stamFill);

    // Sword & Ryo line inside HUD panel
    const auto& prog = engine.progression();
    const SwordSpec& sw = prog.activeSword();
    font.drawText(renderer, sw.name, 13, 36, sw.trailColor, 1);

    char gBuf[24];
    std::snprintf(gBuf, sizeof(gBuf), "H:%d", player_.healCharges());
    font.drawText(renderer, gBuf, 116, 12, {125, 245, 185, 255}, 1);

    if (!player_.isYoungMode()) {
        std::snprintf(gBuf, sizeof(gBuf), "Q:%d", player_.kunaiCount());
        font.drawText(renderer, gBuf, 116, 23, {165, 230, 255, 255}, 1);
    }

    char ryoBuf[32];
    std::snprintf(ryoBuf, sizeof(ryoBuf), "RYO:%d", prog.ryo);
    font.drawText(renderer, ryoBuf, 116, 36, {255, 215, 105, 255}, 1);

    // Chapter label
    font.drawText(renderer, chapter_.title, 10, 54, {205, 195, 175, 200}, 1);

    if (player_.canRiposte()) {
        font.drawText(renderer, "RIPOSTE READY! [J]", VIRTUAL_WIDTH / 2, 18,
                      {255, 230, 110, 255}, 1, TextAlign::Center);
    }

    if (nearShrine_ && !chapter_.youngFlashback) {
        font.drawText(renderer, "[B / T] BLACKSMITH ARMORY (SHOP)", VIRTUAL_WIDTH / 2, VIRTUAL_HEIGHT - 28,
                      {255, 220, 125, 255}, 1, TextAlign::Center);
    }

    // Top-right Combo & Controls hint
    if (player_.comboCounter() > 1) {
        char cBuf[32];
        std::snprintf(cBuf, sizeof(cBuf), "%d HIT", player_.comboCounter());
        font.drawText(renderer, cBuf, VIRTUAL_WIDTH - 12, 12, {255, 215, 95, 255}, 2, TextAlign::Right);
    }
    font.drawText(renderer, "[F1] Controls  [ESC] Pause", VIRTUAL_WIDTH - 10, VIRTUAL_HEIGHT - 12,
                  {185, 190, 208, 170}, 1, TextAlign::Right);

    // Execution Prompt over Staggered Target
    if (Entity* target = player_.executableTarget()) {
        Vec2 sp = camera_.worldToScreen({target->center().x, target->position().y - 34.0f});
        font.drawText(renderer, "[F / J] EXECUTE!", static_cast<int>(sp.x), static_cast<int>(sp.y),
                      {255, 80, 95, 255}, 1, TextAlign::Center);
    }

    // Checkpoint Activated Banner
    if (checkpointBannerTimer_ > 0.0f) {
        font.drawText(renderer, "SHRINE ATTUNED - PROGRESS SAVED", VIRTUAL_WIDTH / 2, 34,
                      {125, 249, 255, 255}, 1, TextAlign::Center);
    }

    // Boss Defeat Reward Banner
    if (bossRewardBannerTimer_ > 0.0f) {
        SDL_Rect panel{VIRTUAL_WIDTH / 2 - 155, 62, 310, 42};
        SDL_SetRenderDrawColor(renderer, 14, 11, 20, 228);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 255, 205, 95, 255);
        SDL_RenderDrawRect(renderer, &panel);

        font.drawText(renderer, bossRewardHeadline_, VIRTUAL_WIDTH / 2, 70,
                      {255, 220, 115, 255}, 1, TextAlign::Center);
        font.drawText(renderer, bossRewardDetail_, VIRTUAL_WIDTH / 2, 85,
                      {145, 245, 195, 255}, 1, TextAlign::Center);
    }

    // Boss Health & Posture Bar (bottom center)
    if (bossTriggered_ && activeBoss_ && activeBoss_->isAlive()) {
        int bw = 240;
        int bx = (VIRTUAL_WIDTH - bw) / 2;
        int by = VIRTUAL_HEIGHT - 34;

        font.drawText(renderer, activeBoss_->displayName() + " - " + activeBoss_->subtitle(),
                      VIRTUAL_WIDTH / 2, by - 12, {255, 220, 145, 255}, 1, TextAlign::Center);

        SDL_Rect bFrame{bx - 2, by - 2, bw + 4, 15};
        SDL_SetRenderDrawColor(renderer, 12, 10, 16, 220);
        SDL_RenderFillRect(renderer, &bFrame);
        SDL_SetRenderDrawColor(renderer, 185, 145, 85, 255);
        SDL_RenderDrawRect(renderer, &bFrame);

        float bhp = static_cast<float>(activeBoss_->hp()) / std::max(1, activeBoss_->maxHp());
        SDL_Rect bhpR{bx, by, static_cast<int>(bw * bhp), 7};
        SDL_SetRenderDrawColor(renderer, 195, 28, 48, 255);
        SDL_RenderFillRect(renderer, &bhpR);

        float bp = math::clamp(activeBoss_->posture() / std::max(1.0f, activeBoss_->maxPosture()), 0.0f, 1.0f);
        SDL_Rect bpR{bx, by + 8, static_cast<int>(bw * bp), 3};
        SDL_SetRenderDrawColor(renderer, 255, 205, 75, 255);
        SDL_RenderFillRect(renderer, &bpR);
    }

    // Live Posture Bar Infographic Toast (after first Heavy Break / Parry mastery)
    if (postureInfographicTimer_ > 0.0f && !showControlsOverlay_) {
        CombatGuide::renderPostureInfographic(font, renderer, VIRTUAL_WIDTH - 344, 52, 336);
    }

    // Dynamic Samurai Scroll Controls Overlay ([F1])
    if (showControlsOverlay_) {
        CombatGuide::render(engine, renderer, "[F1] CLOSE SCROLL");
    }
}

} // namespace kurokiri
