#include "combat/CombatSystem.hpp"
#include "combat/HitboxManager.hpp"
#include "core/Engine.hpp"
#include "core/InputManager.hpp"
#include "core/Json.hpp"
#include "cutscene/CutsceneDirector.hpp"
#include "entities/Boss.hpp"
#include "entities/EnemyArchetypes.hpp"
#include "entities/Player.hpp"
#include "entities/Projectile.hpp"
#include "graphics/BitmapFont.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include "scenes/CombatGuide.hpp"
#include "scenes/FlashbackState.hpp"
#include "scenes/GameplayState.hpp"
#include "scenes/PauseState.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/ShopState.hpp"
#include "scenes/TitleState.hpp"
#include "world/ChapterData.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

namespace fs = std::filesystem;
using namespace kurokiri;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        std::exit(1);
    }
}

static void testCampaignDataAndCutsceneAssets() {
    std::cout << "Running testCampaignDataAndCutsceneAssets...\n";
    const auto& chapters = ChapterData::campaignChapterPaths();
    check(chapters.size() == 10, "Expected 10 sequential campaign chapters (Prologue + Tutorial + 8 Chapters)");

    for (const auto& chPath : chapters) {
        check(fs::exists(chPath), ("Missing chapter file: " + chPath).c_str());
        ChapterData cd;
        check(ChapterData::loadFromFile(chPath, cd), ("Failed to parse chapter: " + chPath).c_str());
        check(!cd.mapRows.empty(), "Chapter mapRows must not be empty");
        check(cd.mapRows[0].size() >= 100, "Chapters should be lengthened (>=100 tiles)");
        std::size_t rowLen = cd.mapRows[0].size();
        for (const auto& row : cd.mapRows) {
            check(row.size() == rowLen, ("Inconsistent map row width in " + chPath).c_str());
        }
        check(fs::exists(cd.musicPath), ("Missing music file: " + cd.musicPath).c_str());
        if (!cd.ambientPath.empty()) {
            check(fs::exists(cd.ambientPath), ("Missing ambient file: " + cd.ambientPath).c_str());
        }

        for (const std::string& csPath : {cd.introCutscenePath, cd.bossCutscenePath,
                                          cd.midBossCutscenePath, cd.outroCutscenePath}) {
            if (csPath.empty()) continue;
            check(fs::exists(csPath), ("Missing cutscene file: " + csPath).c_str());
            CutsceneDirector dir;
            check(dir.loadScriptFile(csPath), ("Failed to parse cutscene: " + csPath).c_str());
            check(dir.actionCount() > 0, "Cutscene must have actions");
        }
    }

    // Verify Interactive Tutorial Dojo has 4 core Training Dolls + Master Tatsuya (and no dolls in later chapters)
    ChapterData tut;
    check(ChapterData::loadFromFile("data/chapters/tutorial_dojo.json", tut), "Load tutorial_dojo.json");
    check(tut.isTutorial && tut.spawns.size() == 5 && tut.tutorials.empty(),
          "Tutorial Dojo must contain 4 core Training Dolls + Hermit Tatsuya without top text boxes");

    for (std::size_t idx = 2; idx < chapters.size(); ++idx) {
        ChapterData later;
        check(ChapterData::loadFromFile(chapters[idx], later), "Load later chapter");
        for (const auto& sp : later.spawns) {
            check(sp.type.rfind("doll_", 0) != 0, "Later stages must contain zero Training Dolls");
        }
    }
}

static void testTileMapCollisionsAndHazards() {
    std::cout << "Running testTileMapCollisionsAndHazards...\n";
    TileMap map;
    map.buildFromRows({
        "..........",
        "..........",
        "....==....",
        "..........",
        "###^^#####"
    }, ChapterTheme::Fortress);

    Rect box{16.0f, 32.0f, 14.0f, 30.0f};
    Vec2 vel{0.0f, 12.0f};
    bool grounded = map.resolveVertical(box, vel, false);
    check(grounded, "Player box should land on solid floor at row 4 (y=64)");
    check(std::abs(box.bottom() - 64.0f) < 0.05f, "Player box bottom should align to y=64");

    // Check one-way platform landing at row 2 (y=32)
    Rect upperBox{70.0f, 1.0f, 14.0f, 30.0f}; // bottom = 31 <= 32
    Vec2 upperVel{0.0f, 4.0f};
    bool landedOneWay = map.resolveVertical(upperBox, upperVel, false);
    check(landedOneWay, "Should land on one-way platform at y=32");

    // Drop through one-way
    upperVel = {0.0f, 4.0f};
    bool dropped = map.resolveVertical(upperBox, upperVel, true);
    check(!dropped, "Drop-through should pass through one-way platform");

    // Hazard spikes overlap at col 3,4 row 4 (x=48..80, y=64..80)
    Rect spikeBox{52.0f, 40.0f, 14.0f, 30.0f};
    TileType hz = TileType::Empty;
    check(map.overlapsHazard(spikeBox, &hz) && hz == TileType::HazardSpikes,
          "Should detect spike hazard overlap");
}

static void testCombatParryPostureExecutionAndReflection() {
    std::cout << "Running testCombatParryPostureExecutionAndReflection...\n";
    TileMap floorMap;
    floorMap.buildFromRows({
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "####################"
    }, ChapterTheme::Alley);

    Player player;
    player.setPosition({100.0f, 210.0f});
    player.setFacing(Direction::Right);

    auto enemy = std::make_unique<FootSoldier>();
    enemy->setSpawnAnchor({128.0f, 210.0f});
    enemy->setFacing(Direction::Left);

    std::vector<std::unique_ptr<Entity>> entities;
    entities.push_back(std::move(enemy));

    std::vector<Projectile> projectiles;
    HitboxManager hitboxes;
    ParticleSystem particles(128);
    Camera2D camera;
    InputManager input;
    CampaignStats stats;
    float hitstop = 0.0f;

    WorldContext world;
    world.tileMap = &floorMap;
    world.hitboxes = &hitboxes;
    world.particles = &particles;
    world.camera = &camera;
    world.input = &input;
    world.player = &player;
    world.hitstopTimer = &hitstop;

    // 1. Trigger Player Guard -> enters 165ms Perfect Parry window
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    check(player.isBlocking(Direction::Left), "Player facing Right should block attack moving Left");
    check(player.isInParryWindow(), "Player should be in Perfect Parry window");

    // 2. Enemy strikes Player -> should trigger Perfect Parry, 0 HP damage, +1 parry stat!
    uint32_t atkId = hitboxes.nextAttackId();
    AttackFrameData enemySwing{18, 25.0f, 15.0f, -80.0f, -30.0f, true, false, false, false, false, false, 0.05f, 0.25f};
    hitboxes.addHitbox(atkId, entities[0].get(), false, {102.0f, 210.0f, 26.0f, 28.0f}, Direction::Left, enemySwing);

    CombatSystem combat;
    combat.resolve(player, entities, projectiles, world, stats);

    check(player.hp() == player.maxHp(), "Perfect parry must negate all HP damage");
    check(stats.totalParries == 1, "Perfect parry must increment stats.totalParries");
    check(player.canRiposte(), "Perfect parry must open Flash Riposte window");
    check(hitstop > 0.05f, "Perfect parry must trigger hitstop");
    check(entities[0]->posture() >= 48.0f, "Perfect parry must damage attacker posture");

    // 3. Second parry breaks FootSoldier's 75 max posture -> Staggered -> Executable!
    input.setVirtualAction(GameAction::ParryBlock, false);
    input.beginFrame();
    player.update(FIXED_DT, world);
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    check(player.isInParryWindow(), "Re-tapping block refreshes parry window");

    hitboxes.addHitbox(hitboxes.nextAttackId(), entities[0].get(), false,
                       {102.0f, 210.0f, 26.0f, 28.0f}, Direction::Left, enemySwing);
    combat.resolve(player, entities, projectiles, world, stats);
    check(entities[0]->isStaggered(), "Second parry should break enemy posture into Staggered state");
    check(player.executableTarget() == entities[0].get(), "Staggered nearby enemy must be executable");

    // 3b. Execute the staggered enemy!
    world.onExecutionComplete = [&](bool killed, Entity*) {
        ++stats.totalExecutions;
        if (killed) ++stats.totalKills;
    };
    input.setVirtualAction(GameAction::ParryBlock, false);
    input.setVirtualAction(GameAction::Execute, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    for (int i = 0; i < 15; ++i) {
        player.update(FIXED_DT, world);
    }
    check(!entities[0]->isAlive(), "Execution finisher should kill staggered foot soldier");
    check(stats.totalExecutions == 1 && stats.totalKills == 1, "Execution should update stats");

    // 4. Projectile Reflection on Perfect Parry
    input.setVirtualAction(GameAction::Execute, false);
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    for (int i = 0; i < 20; ++i) player.update(FIXED_DT, world);
    input.setVirtualAction(GameAction::ParryBlock, false);
    input.beginFrame();
    player.update(FIXED_DT, world);
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    player.update(FIXED_DT, world);

    projectiles.emplace_back(ProjectileKind::Arrow, Vec2{110.0f, 222.0f}, Vec2{-200.0f, 0.0f},
                             14, 18.0f, false, nullptr);
    combat.resolve(player, entities, projectiles, world, stats);
    check(projectiles[0].isFromPlayer(), "Parrying projectile must reflect it as player-owned");
    check(projectiles[0].velocity().x > 0.0f, "Reflected projectile must reverse horizontal direction");
    projectiles.clear();

    // 5. Boss 3-phase transition verification (620 HP Kurogane)
    Boss kurogane(EnemyArchetype::BossKurogane);
    kurogane.setSpawnAnchor({400.0f, 202.0f});
    check(kurogane.maxHp() == 620, "Upgraded Lord Kurogane must have 620 max HP");
    check(kurogane.phase() == 1 && kurogane.maxPhases() == 3, "Lord Kurogane starts in Phase 1 of 3");
    kurogane.onHurt(250, 10.0f, {0, 0}, false, world); // drops below 65%
    check(kurogane.phase() == 2, "Lord Kurogane transitions to Phase 2 at <=65% HP");
    kurogane.onHurt(240, 10.0f, {0, 0}, false, world); // drops below 28%
    check(kurogane.phase() == 3, "Lord Kurogane transitions to Phase 3 at <=28% HP");
}

static void testKunaiRiposteShopAndReactiveEnemyAI() {
    std::cout << "Running testKunaiRiposteShopAndReactiveEnemyAI...\n";
    TileMap floorMap;
    floorMap.buildFromRows({
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "################################"
    }, ChapterTheme::Alley);

    PlayerProgression prog;
    prog.ryo = 500;
    // Locked Tengu-Kiri (needs Ch. 7 clear) & Kunai Pouch (needs KunaiThrow) must fail without spending Ryo
    check(!ShopState::tryPurchaseOrEquip(4, prog) && prog.ryo == 500 &&
              prog.equippedSword == SwordId::Murasame,
          "Locked Tengu-Kiri must be rejected without spending Ryo");
    check(!ShopState::tryPurchaseOrEquip(5, prog) && prog.ryo == 500 &&
              prog.kunaiLevel == 0,
          "Locked Kunai Pouch must be rejected without spending Ryo");
    // Unlock progression, then purchase & equip Tengu-Kiri (index 4, cost 320) + Kunai Pouch (index 5, cost 75)
    prog.highestChapterIndex = 9;
    prog.learnMove(CombatMoveBit::KunaiThrow);
    check(ShopState::tryPurchaseOrEquip(4, prog), "Should buy and equip Tengu-Kiri");
    check(prog.equippedSword == SwordId::TenguKiri && prog.ryo == 180, "Tengu-Kiri should deduct 320 Ryo");
    check(ShopState::tryPurchaseOrEquip(5, prog), "Should buy Kunai Pouch upgrade");
    check(prog.maxKunai() == 9 && prog.ryo == 105, "Kunai Pouch should increase max kunai to 9");

    Player player;
    player.syncProgression(prog);
    player.refillSupplies();
    check(player.kunaiCount() == 9, "Player should start with upgraded 9 Kunai");
    player.setPosition({100.0f, 210.0f});
    player.setFacing(Direction::Right);

    auto soldier = std::make_unique<FootSoldier>();
    soldier->setSpawnAnchor({170.0f, 210.0f});
    soldier->setFacing(Direction::Left);
    std::vector<std::unique_ptr<Entity>> entities;
    entities.push_back(std::move(soldier));

    std::vector<Projectile> projectiles2;
    HitboxManager hitboxes;
    ParticleSystem particles(128);
    Camera2D camera;
    InputManager input;
    float hitstop = 0.0f;

    WorldContext world;
    world.tileMap = &floorMap;
    world.hitboxes = &hitboxes;
    world.particles = &particles;
    world.camera = &camera;
    world.input = &input;
    world.player = &player;
    world.progression = &prog;
    world.hitstopTimer = &hitstop;
    world.spawnProjectile = [&](ProjectileKind k, Vec2 pos, Vec2 vel, int dmg, float pdmg, bool fp) {
        projectiles2.emplace_back(k, pos, vel, dmg, pdmg, fp, nullptr);
    };

    // 1. Throw Kunai
    input.setVirtualAction(GameAction::ThrowKunai, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    for (int i = 0; i < 6; ++i) {
        input.beginFrame();
        player.update(FIXED_DT, world);
    }
    check(player.kunaiCount() == 8, "Throwing Kunai should consume 1 Kunai");
    check(projectiles2.size() == 1 && projectiles2[0].kind() == ProjectileKind::Kunai && projectiles2[0].isFromPlayer(),
          "ThrowKunai should spawn fast player-owned Kunai projectile");
    projectiles2.clear();

    // 2. Tengu-Kiri Iaijutsu emits shockwave projectile (requires unlocked Focus & 2 blocks)!
    prog.focusUnlocked = true;
    player.syncProgression(prog);
    player.ensureFocusBlocks(2);
    input.setVirtualAction(GameAction::ThrowKunai, false);
    for (int i = 0; i < 15; ++i) { input.beginFrame(); player.update(FIXED_DT, world); }
    input.setVirtualAction(GameAction::Iaijutsu, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    input.setVirtualAction(GameAction::Iaijutsu, false);
    for (int i = 0; i < 28; ++i) {
        input.beginFrame();
        player.update(FIXED_DT, world);
    }
    check(!projectiles2.empty() && projectiles2[0].kind() == ProjectileKind::CrimsonWave && projectiles2[0].isFromPlayer(),
          "Tengu-Kiri Iaijutsu should emit piercing player shockwave projectile");
    projectiles2.clear();

    // 3. Reactive enemy anti-spam counter after 3 consecutive light hits
    Enemy* en = static_cast<Enemy*>(entities[0].get());
    for (int h = 0; h < 3; ++h) {
        en->onHurt(10, 8.0f, {0, 0}, false, world);
    }
    check(en->aiState() == EnemyAIState::Block, "FootSoldier should raise reactive block/counter on 3rd spam hit");

    // 4. Flash Riposte triggers right after Perfect Parry
    player.onSuccessfulParry(world);
    check(player.canRiposte(), "Riposte window should be active");
    input.setVirtualAction(GameAction::LightAttack, true);
    input.beginFrame();
    player.update(FIXED_DT, world);
    check(player.state() == PlayerState::Riposte, "LightAttack during Riposte window must execute Flash Riposte");

    // 5. TrainingDoll infinite revival & role AI verification
    TrainingDoll guardDoll("guard");
    guardDoll.setSpawnAnchor({220.0f, 210.0f});
    player.setPosition({175.0f, 210.0f});
    for (int i = 0; i < 6; ++i) {
        guardDoll.update(FIXED_DT, world);
    }
    check(guardDoll.aiState() == EnemyAIState::Block, "Guard TrainingDoll should block when player approaches");

    guardDoll.onHurt(200, 0.0f, {0, 0}, true, world);
    check(!guardDoll.isAlive(), "Guard TrainingDoll can be killed for practice");
    for (int i = 0; i < 70; ++i) { // > 1.0s revive timer
        guardDoll.update(FIXED_DT, world);
    }
    check(guardDoll.isAlive() && guardDoll.hp() == guardDoll.maxHp(),
          "TrainingDoll must automatically revive with full HP for infinite practice");

    TrainingDoll unblockDoll("unblockable");
    unblockDoll.setSpawnAnchor({205.0f, 210.0f});
    for (int i = 0; i < 20; ++i) {
        unblockDoll.update(FIXED_DT, world);
    }
    check(unblockDoll.aiState() == EnemyAIState::Windup && unblockDoll.isAttackUnblockable(),
          "Unblockable TrainingDoll should wind up red-glint unblockable strike");

    // 5b. TrainingDoll stays tethered inside its bay even if player walks far away
    TrainingDoll tetheredDoll("combo");
    tetheredDoll.setSpawnAnchor({340.0f, 210.0f});
    player.setPosition({720.0f, 210.0f});
    for (int i = 0; i < 180; ++i) {
        tetheredDoll.update(FIXED_DT, world);
    }
    check(std::abs(tetheredDoll.position().x - 340.0f) <= 90.0f,
          "TrainingDoll must stay tethered inside its Dojo bay");

    // 5c. Anti-spam verification: Light combo stamina cost + Parry-mash shrinking window + Brute Poise
    Player antiSpamPlayer;
    antiSpamPlayer.setPosition({100.0f, 210.0f});
    float startStamina = antiSpamPlayer.stamina();
    input.setActionFilter(false);
    input.setVirtualAction(GameAction::LightAttack, false);
    input.beginFrame();
    input.setVirtualAction(GameAction::LightAttack, true);
    input.beginFrame();
    antiSpamPlayer.update(FIXED_DT, world);
    input.setVirtualAction(GameAction::LightAttack, false);
    check(antiSpamPlayer.state() == PlayerState::Light1 && antiSpamPlayer.stamina() < startStamina,
          "LightAttack must consume stamina to prevent infinite spam");

    // Parry mashing without deflecting shrinks parry window!
    for (int i = 0; i < 30; ++i) { input.beginFrame(); antiSpamPlayer.update(FIXED_DT, world); }
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    antiSpamPlayer.update(FIXED_DT, world);
    float firstWindow = antiSpamPlayer.currentParryWindow();
    input.setVirtualAction(GameAction::ParryBlock, false);
    input.beginFrame();
    antiSpamPlayer.update(FIXED_DT, world); // empty release -> parryMashCount = 1
    input.setVirtualAction(GameAction::ParryBlock, true);
    input.beginFrame();
    antiSpamPlayer.update(FIXED_DT, world);
    float secondWindow = antiSpamPlayer.currentParryWindow();
    check(secondWindow < firstWindow, "Mashing Parry empty must shrink parry window");

    // ArmoredBrute resists flinch during Approach
    ArmoredBrute brute;
    brute.setSpawnAnchor({240.0f, 202.0f});
    antiSpamPlayer.setPosition({140.0f, 210.0f});
    world.player = &antiSpamPlayer;
    for (int i = 0; i < 5; ++i) brute.update(FIXED_DT, world);
    check(brute.aiState() == EnemyAIState::Approach, "Brute should be approaching");
    brute.onHurt(12, 10.0f, {50.0f, 0.0f}, false, world);
    check(brute.aiState() == EnemyAIState::Approach, "ArmoredBrute must resist light-spam flinching while approaching");

    // 6. Strict InputManager key-gating filter
    InputManager filteredIn;
    filteredIn.setActionFilter(true, GameAction::LightAttack);
    filteredIn.setVirtualAction(GameAction::HeavyAttack, true);
    filteredIn.beginFrame();
    check(!filteredIn.justPressed(GameAction::HeavyAttack) && !filteredIn.hasBuffered(GameAction::HeavyAttack),
          "Filtered wrong key (HeavyAttack) must be ignored");
    check(filteredIn.anyFilteredActionJustPressed(), "Should detect wrong key press for visual warning");
    filteredIn.setVirtualAction(GameAction::LightAttack, true);
    filteredIn.beginFrame();
    check(filteredIn.justPressed(GameAction::LightAttack), "Allowed key (LightAttack) must pass through filter");
    filteredIn.setActionFilter(false);
}

static void testGuidedSlowMoPrologueAndTripleCombo() {
    std::cout << "Running testGuidedSlowMoPrologueAndTripleCombo...\n";
    Engine engine;
    check(engine.init("Kurokiri Guided Test", 480, 270, true), "Init headless engine for guided test");

    // 1. Prologue Flashback: Slow-mo teaches single Light Slash [J]
    auto fb = std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json");
    FlashbackState* fbPtr = fb.get();
    engine.scenes().pushState(std::move(fb));
    engine.scenes().applyPending(engine);

    // Skip intro cutscene
    engine.input().setVirtualAction(GameAction::SkipCutscene, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::SkipCutscene, false);
    engine.stepFrame(FIXED_DT);
    check(!fbPtr->director().isActive(), "Prologue intro cutscene should skip");

    // Walk toward fb_thug1 until slow-mo prompt triggers
    engine.input().setVirtualAction(GameAction::MoveRight, true);
    for (int i = 0; i < 320 && !fbPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    engine.input().setVirtualAction(GameAction::MoveRight, false);
    check(fbPtr->isGuidedPromptActive() && fbPtr->guidedRequiredAction() == GameAction::LightAttack,
          "Prologue must slow down and prompt single LightAttack [J]");
    check(fbPtr->currentTimeScale() == 0.0f, "Time must freeze while waiting for prompted key");

    // Wrong key must NOT dismiss prompt or perform HeavyAttack
    engine.input().setVirtualAction(GameAction::HeavyAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::HeavyAttack, false);
    check(fbPtr->isGuidedPromptActive(), "Wrong key must not advance guided prompt");

    // Correct key [J] completes Prologue prompt and executes Light1
    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    check(!fbPtr->isGuidedPromptActive(), "Pressing [J] must complete Prologue Light Slash prompt");
    check(fbPtr->player().state() == PlayerState::Light1, "Young Kenji must execute Light1 immediately");

    // 2. Tutorial Dojo: Doll 1 Triple Combo counts 3 separate [J] objectives!
    auto dojo = std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json");
    GameplayState* dojoPtr = dojo.get();
    engine.scenes().changeState(std::move(dojo));
    engine.scenes().applyPending(engine);

    engine.input().setVirtualAction(GameAction::SkipCutscene, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::SkipCutscene, false);
    engine.stepFrame(FIXED_DT);

    // Approach doll_1 (doll_combo at x=340)
    engine.input().setVirtualAction(GameAction::MoveRight, true);
    for (int i = 0; i < 240 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    engine.input().setVirtualAction(GameAction::MoveRight, false);
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedComboStep() == 0,
          "Doll 1 must start at Triple Combo objective 1/3");

    // Objective 1/3: Press J
    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    check(dojoPtr->guidedComboStep() == 1, "First J should advance comboStep to 1");

    // Run slowed frames until 2/3 prompt triggers
    for (int i = 0; i < 80 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedComboStep() == 1,
          "Should freeze and prompt Triple Combo 2/3");

    // Objective 2/3: Press J
    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    check(dojoPtr->guidedComboStep() == 2, "Second J should advance comboStep to 2");

    // Run slowed frames until 3/3 prompt triggers
    for (int i = 0; i < 80 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedComboStep() == 2,
          "Should freeze and prompt Triple Combo 3/3");

    // Objective 3/3: Press J -> chains into Light3!
    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    for (int i = 0; i < 40 && dojoPtr->player().state() != PlayerState::Light3; ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->guidedComboStep() == 3 && dojoPtr->currentTimeScale() == 1.0f,
          "Third J must complete Triple Combo sequence and restore 1.0x time");
    check(dojoPtr->player().state() == PlayerState::Light3,
          "Triple Combo must seamlessly chain into Light3 finisher");

    // Objective Doll 2: Heavy Slash reaches doll_guard (at x=720) and breaks guard cleanly!
    engine.input().setVirtualAction(GameAction::MoveRight, true);
    for (int i = 0; i < 360 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    engine.input().setVirtualAction(GameAction::MoveRight, false);
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::HeavyAttack,
          "Doll 2 (doll_guard) must prompt HeavyAttack [K] within true reach");

    engine.input().setVirtualAction(GameAction::HeavyAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::HeavyAttack, false);
    check(dojoPtr->guidedGuardStep() == 1, "Pressing K must advance guardStep to 1");

    // Wait for Heavy slash to strike & stagger doll_guard -> Punish Break (2/2) prompts [J]
    for (int i = 0; i < 120 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::LightAttack &&
          dojoPtr->guidedGuardStep() == 1,
          "Heavy Slash must reach doll_guard, shatter its guard, and prompt Punish Break (2/2)");

    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    check(dojoPtr->guidedGuardStep() == 2 && dojoPtr->currentTimeScale() == 1.0f,
          "Pressing J must complete Heavy Guard-Break sequence without resetting player");

    // Objective Doll 3: doll_parry (x=1140) — 1-frame Tap Parry -> Flash Riposte -> Execution!
    for (int i = 0; i < 40; ++i) engine.stepFrame(FIXED_DT); // finish Light1 cooldown
    for (int i = 0; i < 420 && !dojoPtr->isGuidedPromptActive(); ++i) {
        // Approach to duel range and hold facing doll_parry rather than sprinting past its back
        bool keepMoving = dojoPtr->player().center().x < 1108.0f;
        engine.input().setVirtualAction(GameAction::MoveRight, keepMoving);
        engine.stepFrame(FIXED_DT);
    }
    engine.input().setVirtualAction(GameAction::MoveRight, false);
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::ParryBlock,
          "Doll 3 (doll_parry) must slow down on gold glint and prompt ParryBlock [L / C]");

    // Single 1-frame tap & immediate release must still commit the parry window and deflect doll_parry!
    engine.input().setVirtualAction(GameAction::ParryBlock, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::ParryBlock, false);
    check(dojoPtr->guidedParryStep() == 1, "Tap L must advance parryStep to 1");

    for (int i = 0; i < 120 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::LightAttack &&
          dojoPtr->guidedParryStep() == 1,
          "1-frame tap parry must deflect doll_parry and prompt Flash Riposte (2/3)");

    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    check(dojoPtr->guidedParryStep() == 2, "Pressing J on Flash Riposte must advance parryStep to 2");

    for (int i = 0; i < 120 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::Execute &&
          dojoPtr->guidedParryStep() == 2,
          "Flash Riposte must stagger doll_parry and prompt Execution Finisher (3/3)");

    // Objective 3/3 (Dojo): Execution finishes doll_parry cleanly, with ZERO Ryo from dolls/parries!
    int dojoStartRyo = engine.progression().ryo;
    engine.input().setVirtualAction(GameAction::Execute, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Execute, false);
    for (int i = 0; i < 30; ++i) engine.stepFrame(FIXED_DT);
    check(dojoPtr->guidedParryStep() == 3 && dojoPtr->currentTimeScale() == 1.0f,
          "Execution Finisher must complete doll_parry sequence cleanly");
    check(engine.progression().ryo == dojoStartRyo,
          "Dojo Training Dolls, parries, and executions must grant 0 Ryo");

    // Objective Doll 4: doll_unblockable (x=1560) — teaches Red Glint Dodge [Shift / V] -> Counter Strike [J / Z]!
    for (int i = 0; i < 420 && !dojoPtr->isGuidedPromptActive(); ++i) {
        // Approach to duel range and hold facing doll_unblockable rather than sprinting past its back
        bool keepMoving = dojoPtr->player().center().x < 1528.0f;
        engine.input().setVirtualAction(GameAction::MoveRight, keepMoving);
        engine.stepFrame(FIXED_DT);
    }
    engine.input().setVirtualAction(GameAction::MoveRight, false);
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::Dash,
          "Doll 4 (doll_unblockable) must slow down on red glint and prompt Dash [Shift / V]");

    engine.input().setVirtualAction(GameAction::Dash, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Dash, false);
    check(dojoPtr->guidedDodgeStep() == 1, "Pressing Shift on Red Glint must advance dodgeStep to 1");

    for (int i = 0; i < 120 && !dojoPtr->isGuidedPromptActive(); ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::LightAttack &&
          dojoPtr->guidedDodgeStep() == 1,
          "After dodging Red Glint, Doll 4 must prompt Counter Strike (2/2) [J / Z]");

    engine.input().setVirtualAction(GameAction::LightAttack, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::LightAttack, false);
    for (int i = 0; i < 20; ++i) engine.stepFrame(FIXED_DT);
    check(dojoPtr->guidedDodgeStep() == 2 && dojoPtr->currentTimeScale() == 1.0f &&
          engine.progression().hasMove(CombatMoveBit::UnblockableEvade),
          "Counter Strike must complete doll_unblockable and unlock UnblockableEvade in scroll");
    check(engine.progression().ryo == dojoStartRyo,
          "Doll 4 must also grant 0 Ryo in Dojo");

    // Verify Hermit Tatsuya (Dojo Sensei boss) STILL grants full boss reward (+80 Ryo & +10 Max HP)!
    Entity* tatsuya = nullptr;
    for (const auto& e : dojoPtr->entities()) {
        if (e && e->isBoss()) { tatsuya = e.get(); break; }
    }
    check(tatsuya != nullptr, "Dojo must spawn Sensei Hermit Tatsuya");
    WorldContext tw;
    tatsuya->onHurt(9999, 0.0f, {0, 0}, true, tw);
    engine.stepFrame(FIXED_DT);
    check(engine.progression().ryo == dojoStartRyo + 80 && dojoPtr->player().maxHp() == 110,
          "Sensei Hermit Tatsuya fight in Dojo must still grant Boss Bounty (+80 Ryo & +10 Max HP)");

    engine.shutdown();
}

static void testTapParryFootSoldierAndElevatedRangedReach() {
    std::cout << "Running testTapParryFootSoldierAndElevatedRangedReach...\n";
    TileMap floorMap;
    floorMap.buildFromRows({
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        "........................................",
        ".............======.....................",
        "........................................",
        "........................................",
        "........................................",
        "########################################"
    }, ChapterTheme::Alley);

    // Test elevated Archer shooting downward & 1-frame Tap Deflection sending arrow back up!
    {
        Player pArc;
        pArc.setPosition({110.0f, 210.0f});
        pArc.setFacing(Direction::Right);

        auto arch = std::make_unique<RangedEnemy>(false);
        arch->setSpawnAnchor({240.0f, 146.0f});
        arch->setFacing(Direction::Left);
        std::vector<std::unique_ptr<Entity>> solo;
        solo.push_back(std::move(arch));

        HitboxManager hb;
        ParticleSystem pt(128);
        Camera2D cam;
        InputManager in;
        CombatSystem combat;
        CampaignStats stats;
        std::vector<Projectile> projs;
        float hs = 0.0f;
        WorldContext w;
        w.tileMap = &floorMap;
        w.hitboxes = &hb;
        w.particles = &pt;
        w.camera = &cam;
        w.input = &in;
        w.player = &pArc;
        w.hitstopTimer = &hs;
        w.spawnProjectile = [&](ProjectileKind k, Vec2 pos, Vec2 vel, int dmg, float pdmg, bool fp) {
            projs.emplace_back(k, pos, vel, dmg, pdmg, fp, nullptr);
        };

        Enemy* aPtr = static_cast<Enemy*>(solo[0].get());
        for (int i = 0; i < 60 && projs.empty(); ++i) {
            in.beginFrame();
            pArc.update(FIXED_DT, w);
            aPtr->update(FIXED_DT, w);
        }
        check(!projs.empty(), "Elevated Archer must fire at grounded player");
        check(projs[0].velocity().x < 0.0f && projs[0].velocity().y > 0.0f,
              "Elevated Archer must aim downward toward grounded player");

        // Tap Parry right before the angled arrow arrives -> must reflect UP & RIGHT back toward rooftop!
        for (int i = 0; i < 60; ++i) {
            if (!projs.empty() && projs[0].bounds().right() <= pArc.getHurtbox().right() + 18.0f &&
                pArc.state() != PlayerState::Guard) {
                in.setVirtualAction(GameAction::ParryBlock, true);
                in.beginFrame();
                pArc.update(FIXED_DT, w);
                in.setVirtualAction(GameAction::ParryBlock, false);
            } else {
                in.beginFrame();
                pArc.update(FIXED_DT, w);
            }
            for (auto& pr : projs) pr.update(FIXED_DT, w);
            combat.resolve(pArc, solo, projs, w, stats);
            if (stats.totalParries > 0) break;
        }
        check(stats.totalParries == 1 && !projs.empty() && projs[0].isFromPlayer() &&
              projs[0].velocity().x > 0.0f && projs[0].velocity().y < 0.0f,
              "Tap Parry must deflect downward rooftop arrow upward back toward archer");
    }

    // Separate FootSoldier tap-parry test (1-frame tap & release!)
    {
        std::vector<std::unique_ptr<Entity>> solo;
        auto fs = std::make_unique<FootSoldier>();
        fs->setSpawnAnchor({154.0f, 210.0f});
        fs->setFacing(Direction::Left);
        solo.push_back(std::move(fs));

        Player p2;
        p2.setPosition({120.0f, 210.0f});
        p2.setFacing(Direction::Right);
        HitboxManager hb;
        ParticleSystem pt(128);
        Camera2D cam;
        InputManager in;
        CombatSystem combat;
        CampaignStats stats;
        std::vector<Projectile> projs;
        float hs = 0.0f;
        WorldContext w;
        w.tileMap = &floorMap;
        w.hitboxes = &hb;
        w.particles = &pt;
        w.camera = &cam;
        w.input = &in;
        w.player = &p2;
        w.hitstopTimer = &hs;

        Enemy* sPtr = static_cast<Enemy*>(solo[0].get());
        for (int i = 0; i < 60 && !(sPtr->aiState() == EnemyAIState::Windup && sPtr->windupProgress() >= 0.85f); ++i) {
            in.beginFrame();
            p2.update(FIXED_DT, w);
            sPtr->update(FIXED_DT, w);
        }
        check(sPtr->aiState() == EnemyAIState::Windup, "FootSoldier must wind up near player");

        // Single 1-frame tap and immediate release!
        in.setVirtualAction(GameAction::ParryBlock, true);
        in.beginFrame();
        p2.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::ParryBlock, false);
        for (int i = 0; i < 20 && stats.totalParries == 0; ++i) {
            in.beginFrame();
            p2.update(FIXED_DT, w);
            sPtr->update(FIXED_DT, w);
            combat.resolve(p2, solo, projs, w, stats);
        }
        check(stats.totalParries == 1 && p2.canRiposte(),
              "1-frame tap parry against FootSoldier must reliably deflect and open Riposte");
        check(p2.hp() == p2.maxHp(), "Successful tap parry against FootSoldier must negate damage");
    }

    // Elevated Archer: aimed Kunai from ground + jump onto row 11 + angled arrow deflection!
    Engine engine;
    check(engine.init("Kurokiri Elevated Reach Test", 480, 270, true), "Init engine for elevated test");
    auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
    GameplayState* ch1Ptr = ch1.get();
    engine.scenes().pushState(std::move(ch1));
    engine.scenes().applyPending(engine);

    engine.input().setVirtualAction(GameAction::SkipCutscene, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::SkipCutscene, false);
    engine.stepFrame(FIXED_DT);

    // Move right under c1_a1 perch (row 11 at cols 38..45 -> x = 608..720, y = 176)
    engine.progression().learnMove(CombatMoveBit::KunaiThrow); // Isolate aimed-kunai physics from Ch1 lesson slow-mo
    ch1Ptr->mutablePlayer().setPosition({510.0f, 210.0f});
    ch1Ptr->mutablePlayer().setFacing(Direction::Right);
    engine.stepFrame(FIXED_DT);

    // Find elevated archer c1_a1
    Entity* archerPtr = nullptr;
    for (const auto& e : ch1Ptr->entities()) {
        if (e && e->id() == "c1_a1") { archerPtr = e.get(); break; }
    }
    check(archerPtr != nullptr && archerPtr->position().y < 160.0f, "c1_a1 must spawn on raised row 11 platform");
    int archerHpBefore = archerPtr->hp();

    // Throw Kunai from ground level — must aim upward and strike c1_a1!
    engine.input().setVirtualAction(GameAction::ThrowKunai, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::ThrowKunai, false);
    for (int i = 0; i < 45 && archerPtr->hp() == archerHpBefore; ++i) {
        engine.stepFrame(FIXED_DT);
    }
    check(archerPtr->hp() < archerHpBefore, "Grounded Kunai must aim up and damage elevated c1_a1 Archer");

    // Jump onto raised row 11 platform (64 px above floor at x = 640)
    ch1Ptr->mutablePlayer().setPosition({640.0f, 210.0f});
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Jump, true);
    bool landedOnPerch = false;
    for (int i = 0; i < 55; ++i) {
        engine.stepFrame(FIXED_DT);
        if (i == 22) engine.input().setVirtualAction(GameAction::Jump, false);
        if (ch1Ptr->player().bounds().bottom() <= 176.5f) {
            landedOnPerch = true;
            break;
        }
    }
    engine.input().setVirtualAction(GameAction::Jump, false);
    check(landedOnPerch, "Player jump must reach raised row 11 (64 px high) archer platforms");

    engine.shutdown();
}

static void testCutsceneDirectorTimelineAndSkip() {
    std::cout << "Running testCutsceneDirectorTimelineAndSkip...\n";
    CutsceneDirector dir;
    Camera2D cam;
    InputManager input;
    Player player;
    player.setPosition({100.0f, 210.0f});

    CutsceneContext ctx;
    ctx.camera = &cam;
    ctx.input = &input;
    ctx.findEntity = [&](const std::string& id) -> Entity* {
        return id == "player" ? &player : nullptr;
    };

    check(dir.loadScriptFile("data/cutscenes/ch1_intro.json"), "Load ch1_intro cutscene");
    JsonValue root;
    JsonParser::parseFile("data/cutscenes/ch1_intro.json", root);
    std::vector<CutsceneAction> acts;
    for (const auto& j : root.get("actions").asArray()) {
        acts.push_back(CutsceneAction::fromJson(j));
    }
    dir.startFromActions(std::move(acts), ctx);
    check(dir.isActive(), "Cutscene should be active after start");

    for (int i = 0; i < 60; ++i) {
        input.beginFrame();
        dir.update(FIXED_DT, ctx);
        cam.update(FIXED_DT);
    }

    // Skip cleanly
    input.setVirtualAction(GameAction::SkipCutscene, true);
    input.beginFrame();
    dir.update(FIXED_DT, ctx);
    check(!dir.isActive(), "Skip should complete cutscene immediately");
    check(dir.letterboxRatio() == 0.0f, "Skip should retract letterbox bars");
    check(!player.isScripted(), "Skip should restore player control");
}

static void testEngineHeadlessCampaignBoot() {
    std::cout << "Running testEngineHeadlessCampaignBoot...\n";
    Engine engine;
    check(engine.init("Kurokiri Test", 480, 270, true), "Engine headless init must succeed");

    // 1. Title screen frames
    engine.scenes().pushState(std::make_unique<TitleState>());
    engine.scenes().applyPending(engine);
    engine.run(15);
    check(!engine.scenes().isEmpty(), "TitleState should remain active");

    // 2. Flashback Prologue state
    engine.scenes().changeState(std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json"));
    engine.scenes().applyPending(engine);
    engine.run(30);
    check(!engine.scenes().isEmpty(), "FlashbackState should run cleanly");

    // 3. Interactive Tutorial Dojo state
    engine.scenes().changeState(std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json"));
    engine.scenes().applyPending(engine);
    engine.run(30);
    check(!engine.scenes().isEmpty(), "Tutorial Dojo GameplayState should run cleanly");

    // 4. Final Sanctum chapter & Lord Kurogane
    engine.scenes().changeState(std::make_unique<GameplayState>("data/chapters/ch8_sanctum.json"));
    engine.scenes().applyPending(engine);
    engine.run(30);
    check(!engine.scenes().isEmpty(), "GameplayState ch8_sanctum should run cleanly");

    engine.shutdown();
}

static void testPauseMenuAudioAndVideoOptions() {
    std::cout << "Running testPauseMenuAudioAndVideoOptions...\n";
    Engine engine;
    check(engine.init("Kurokiri Pause Options Test", 1280, 720, true), "Init engine for pause options test");

    auto tap = [&](GameAction act) {
        engine.input().setVirtualAction(act, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(act, false);
        engine.stepFrame(FIXED_DT);
    };

    engine.scenes().pushState(std::make_unique<GameplayState>("data/chapters/ch1_alleys.json"));
    engine.scenes().applyPending(engine);
    tap(GameAction::SkipCutscene);

    // Pause gameplay -> stack depth 2 with PauseState on top
    tap(GameAction::Pause);
    check(engine.scenes().depth() == 2, "Pausing gameplay must push PauseState onto scene stack");
    auto* pause = dynamic_cast<PauseState*>(engine.scenes().top());
    check(pause != nullptr, "Top scene after Pause must be PauseState");

    // Navigate to item 2 ("AUDIO & VIDEO") and open Options inline
    tap(GameAction::MenuDown);
    tap(GameAction::MenuDown);
    check(pause->selectedIndex() == 2, "MenuDown x2 should highlight AUDIO & VIDEO");
    tap(GameAction::Confirm);
    check(pause->inOptions(), "Confirming AUDIO & VIDEO must open Options inside PauseState");

    float initMaster = engine.audio().masterVolume();
    float initMusic = engine.audio().musicVolume();
    float initSfx = engine.audio().sfxVolume();

    // 0: Master Volume (-0.1f)
    tap(GameAction::MoveLeft);
    check(engine.audio().masterVolume() < initMaster - 0.05f, "Master volume must decrease from pause menu");

    // 1: Music Volume (+0.1f)
    tap(GameAction::MenuDown);
    tap(GameAction::MoveRight);
    check(engine.audio().musicVolume() > initMusic + 0.05f, "Music volume must increase from pause menu");

    // 2: SFX Volume (-0.1f)
    tap(GameAction::MenuDown);
    tap(GameAction::MoveLeft);
    check(engine.audio().sfxVolume() < initSfx - 0.05f, "SFX volume must decrease from pause menu");

    // 3: Fullscreen toggle
    tap(GameAction::MenuDown);
    check(!engine.isFullscreen(), "Fullscreen starts OFF");
    tap(GameAction::Confirm);
    check(engine.isFullscreen(), "Pause Video option must toggle Fullscreen ON");

    // 4: Window Size cycle (should restore windowed and advance preset from 1280x720 -> 1440x810)
    tap(GameAction::MenuDown);
    tap(GameAction::MoveRight);
    check(!engine.isFullscreen() && engine.windowResolutionLabel() == "1440x810",
          "Cycling window resolution must restore windowed mode and update resolution preset");

    // 5: Pixel Scaling (INTEGER toggle)
    tap(GameAction::MenuDown);
    check(!engine.isIntegerScaling(), "Integer scaling starts OFF");
    tap(GameAction::Confirm);
    check(engine.isIntegerScaling(), "Pause Video option must toggle Integer Scaling ON");

    // 6: CRT Scanlines toggle + render path verification
    tap(GameAction::MenuDown);
    check(!engine.scanlinesEnabled(), "Scanlines start OFF");
    tap(GameAction::Confirm);
    check(engine.scanlinesEnabled(), "Pause Video option must toggle CRT Scanlines ON");
    engine.run(2);

    // Esc exits Options back to PauseState, and second Esc resumes gameplay cleanly
    tap(GameAction::Pause);
    check(!pause->inOptions() && engine.scenes().depth() == 2,
          "Pressing Esc inside Pause Options must return to main Pause menu");
    tap(GameAction::Pause);
    check(engine.scenes().depth() == 1 && dynamic_cast<GameplayState*>(engine.scenes().top()) != nullptr,
          "Resuming from Pause must keep adjusted Audio & Video options in active GameplayState");
    check(engine.isIntegerScaling() && engine.scanlinesEnabled(),
          "Video settings toggled while paused must persist in active game");

    engine.shutdown();
}

static void testEnemyBlockCounterAndRebalancedBossRewards() {
    std::cout << "Running testEnemyBlockCounterAndRebalancedBossRewards...\n";
    TileMap floorMap;
    floorMap.buildFromRows({
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "................................",
        "################################"
    }, ChapterTheme::Alley);

    Player player;
    player.setPosition({100.0f, 210.0f});
    player.setFacing(Direction::Right);

    auto soldier = std::make_unique<FootSoldier>();
    soldier->setSpawnAnchor({138.0f, 210.0f});
    soldier->setFacing(Direction::Left);
    Enemy* fs = soldier.get();

    std::vector<std::unique_ptr<Entity>> entities;
    entities.push_back(std::move(soldier));

    std::vector<Projectile> projectiles;
    HitboxManager hitboxes;
    ParticleSystem particles(128);
    Camera2D camera;
    InputManager input;
    PlayerProgression prog;
    CampaignStats stats;
    float hitstop = 0.0f;

    WorldContext world;
    world.tileMap = &floorMap;
    world.hitboxes = &hitboxes;
    world.particles = &particles;
    world.camera = &camera;
    world.input = &input;
    world.player = &player;
    world.progression = &prog;
    world.hitstopTimer = &hitstop;

    CombatSystem combat;

    // 1. FootSoldier proactively raises Block against player's close Light1 and counters when blocked!
    input.setVirtualAction(GameAction::LightAttack, true);
    input.beginFrame();
    player.update(FIXED_DT, world); // starts Light1
    input.setVirtualAction(GameAction::LightAttack, false);
    check(player.isAttackingLight(), "Player must be in Light1");

    // Step until Light1 hitbox connects with FootSoldier's guard
    bool observedBlock = false;
    bool observedCounter = false;
    for (int i = 0; i < 40; ++i) {
        input.beginFrame();
        player.update(FIXED_DT, world);
        fs->update(FIXED_DT, world);
        combat.resolve(player, entities, projectiles, world, stats);
        if (fs->aiState() == EnemyAIState::Block) observedBlock = true;
        if (observedBlock && fs->aiState() == EnemyAIState::Windup) {
            observedCounter = true;
            break;
        }
    }
    check(observedBlock, "FootSoldier must raise guard to block close light attack spam");
    check(observedCounter, "Blocking player's attack must trigger an enemy counter-attack windup");

    // 2. Decreased regular Ryo rewards: FootSoldier awards 10 Ryo on defeat (down from 25)
    int ryoBeforeKill = prog.ryo;
    fs->onHurt(500, 0.0f, {0, 0}, true, world); // Heavy guard-break finish
    // Verify via CombatSystem lethal strike on a fresh soldier:
    auto soldier2 = std::make_unique<FootSoldier>();
    soldier2->setSpawnAnchor({134.0f, 210.0f});
    soldier2->setFacing(Direction::Left);
    soldier2->onHurt(80, 0.0f, {0, 0}, true, world); // drop to 5 HP
    entities.clear();
    entities.push_back(std::move(soldier2));
    AttackFrameData lethal{25, 10.0f, 5.0f, 60.0f, 0.0f, true, true, false, false, false, false, 0.0f, 0.0f};
    hitboxes.addHitbox(hitboxes.nextAttackId(), &player, true, {125.0f, 200.0f, 30.0f, 30.0f}, Direction::Right, lethal);
    combat.resolve(player, entities, projectiles, world, stats);
    check(!entities[0]->isAlive() && prog.ryo - ryoBeforeKill == 10,
          "Normal FootSoldier kill should grant reduced 10 Ryo reward");

    // 3. Real campaign Boss Victory Reward (Goro Sato -> +100 Ryo & +10 MAX HP Iron Crest + refill)!
    Engine engine;
    check(engine.init("Kurokiri Boss Reward Test", 480, 270, true), "Init engine for boss reward test");
    auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
    GameplayState* ch1Ptr = ch1.get();
    engine.scenes().pushState(std::move(ch1));
    engine.scenes().applyPending(engine);

    engine.input().setVirtualAction(GameAction::SkipCutscene, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::SkipCutscene, false);
    engine.stepFrame(FIXED_DT);

    int preBossRyo = engine.progression().ryo;
    int preBossMaxHp = ch1Ptr->player().maxHp();

    // Locate Goro Sato and defeat him inside Ch1
    Entity* goro = nullptr;
    for (const auto& e : ch1Ptr->entities()) {
        if (e && e->isBoss()) { goro = e.get(); break; }
    }
    check(goro != nullptr, "Ch1 must spawn Boss Goro");
    WorldContext gw;
    goro->onHurt(9999, 0.0f, {0, 0}, true, gw);
    check(!goro->isAlive(), "Boss Goro should be defeated");

    engine.stepFrame(FIXED_DT);
    check(engine.progression().ryo == preBossRyo + 100,
          "Defeating Boss Goro must award 100 Ryo boss bounty");
    check(ch1Ptr->player().maxHp() == preBossMaxHp + 10,
          "Defeating Boss Goro must grant +10 Max HP Iron Crest reward");

    // Repeat clear of same boss awards repeat bounty without double-stacking permanent HP relic
    int afterFirstRyo = engine.progression().ryo;
    applyBossReward(EnemyArchetype::BossGoro, engine.progression());
    check(engine.progression().bossHpBonus == 10 && engine.progression().ryo == afterFirstRyo + 50,
          "Repeat clear of same boss grants repeat Ryo without stacking permanent relic");

    engine.shutdown();
}

static void testGrowingCombatGuideAndLaterStageSlowMoLessons() {
    std::cout << "Running testGrowingCombatGuideAndLaterStageSlowMoLessons...\n";

    // 1. Guide physically grows as learnedMovesMask gains moves & renders Posture Infographic
    PlayerProgression prog;
    check(CombatGuide::unlockedEntries(prog).empty(), "Fresh progression starts with 0 unlocked move rows");
    int h0 = CombatGuide::panelHeightFor(prog);
    prog.learnMove(CombatMoveBit::LightSlash);
    int h1 = CombatGuide::panelHeightFor(prog);
    prog.learnMove(CombatMoveBit::TripleCombo);
    prog.learnMove(CombatMoveBit::HeavyBreak);
    prog.learnMove(CombatMoveBit::ParryRiposte);
    int h4 = CombatGuide::panelHeightFor(prog);
    check(h0 < h1 && h1 < h4 && CombatGuide::unlockedEntries(prog).size() == 4,
          "CombatGuide panel height & entry count must grow as moves are learnt");

    Engine engine;
    check(engine.init("Kurokiri Later Stage Guide Test", 480, 270, true), "Init headless engine");
    auto loadNoCutscene = [&](const std::string& path) -> GameplayState* {
        auto st = std::make_unique<GameplayState>(path);
        GameplayState* ptr = st.get();
        engine.scenes().changeState(std::move(st));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);
        return ptr;
    };

    // 2. Ch1 teaches Aimed Kunai [Q / U] via slowdown on real rooftop Archer (no dolls!)
    GameplayState* ch1 = loadNoCutscene("data/chapters/ch1_alleys.json");
    ch1->mutablePlayer().setPosition({515.0f, 210.0f});
    for (int i = 0; i < 15 && !ch1->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
    check(ch1->isGuidedPromptActive() && ch1->guidedRequiredAction() == GameAction::ThrowKunai,
          "Ch1 must trigger slowdown Kunai lesson near real elevated Archer");
    engine.input().setVirtualAction(GameAction::ThrowKunai, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::ThrowKunai, false);
    check(engine.progression().hasMove(CombatMoveBit::KunaiThrow),
          "Pressing Q on Ch1 Archer prompt must unlock Kunai in CombatGuide");

    // 3. Ch2 teaches Iaijutsu [E / I] via slowdown on real FootSoldier
    GameplayState* ch2 = loadNoCutscene("data/chapters/ch2_docks.json");
    ch2->mutablePlayer().setPosition({565.0f, 210.0f});
    for (int i = 0; i < 20 && !ch2->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
    check(ch2->isGuidedPromptActive() && ch2->guidedRequiredAction() == GameAction::Iaijutsu,
          "Ch2 must trigger slowdown Iaijutsu lesson near real Harbor Soldier");
    engine.input().setVirtualAction(GameAction::Iaijutsu, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Iaijutsu, false);
    check(engine.progression().hasMove(CombatMoveBit::IaijutsuDash),
          "Pressing E on Ch2 Soldier prompt must unlock Iaijutsu in CombatGuide");

    // 4. Ch3 teaches Shadow Dodge [Shift / V] via slowdown on real DualAssassin
    GameplayState* ch3 = loadNoCutscene("data/chapters/ch3_market.json");
    ch3->mutablePlayer().setPosition({775.0f, 210.0f});
    for (int i = 0; i < 20 && !ch3->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
    check(ch3->isGuidedPromptActive() && ch3->guidedRequiredAction() == GameAction::Dash,
          "Ch3 must trigger slowdown Dodge Dash lesson against real DualAssassin");
    engine.input().setVirtualAction(GameAction::Dash, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Dash, false);
    check(engine.progression().hasMove(CombatMoveBit::DodgeDash),
          "Pressing Shift on Ch3 Assassin prompt must unlock Shadow Dodge in CombatGuide");

    // 5. Ch4 teaches Red Glint Unblockable Evade & Plunge on ArmoredBrute red slam
    GameplayState* ch4 = loadNoCutscene("data/chapters/ch4_ravine.json");
    Enemy* brute = nullptr;
    for (const auto& e : ch4->entities()) {
        if (e && e->id() == "c4_b1") { brute = static_cast<Enemy*>(e.get()); break; }
    }
    check(brute != nullptr, "Ch4 must spawn ArmoredBrute c4_b1");
    ch4->mutablePlayer().setPosition({480.0f, 210.0f});
    for (int i = 0; i < 420 && !ch4->isGuidedPromptActive(); ++i) {
        // Keep Kenji within melee pressure range until Brute performs its 3rd-swing red slam!
        engine.stepFrame(FIXED_DT);
    }
    check(ch4->isGuidedPromptActive() && ch4->guidedRequiredAction() == GameAction::Dash,
          "Ch4 must trigger slowdown Evade prompt on ArmoredBrute red unblockable slam");
    engine.input().setVirtualAction(GameAction::Dash, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Dash, false);
    check(engine.progression().hasMove(CombatMoveBit::UnblockableEvade),
          "Pressing Shift on Ch4 Brute red slam must unlock UnblockableEvade/Plunge in CombatGuide");

    // Render live F1 guide & verify grown panel height
    engine.input().setVirtualAction(GameAction::ToggleControlsHelp, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::ToggleControlsHelp, false);
    engine.run(2);
    check(CombatGuide::panelHeightFor(engine.progression()) > h0 &&
          engine.progression().hasMove(CombatMoveBit::KunaiThrow) &&
          engine.progression().hasMove(CombatMoveBit::IaijutsuDash) &&
          engine.progression().hasMove(CombatMoveBit::DodgeDash) &&
          engine.progression().hasMove(CombatMoveBit::UnblockableEvade),
          "Learned later-stage moves must expand CombatGuide across campaign chapters");

    engine.shutdown();
}

static void testBossArenaSealAndSingleCheckpointSlowMo() {
    std::cout << "Running testBossArenaSealAndSingleCheckpointSlowMo...\n";
    Engine engine;
    check(engine.init("Kurokiri Boss Seal & Checkpoint Test", 480, 270, true), "Init engine");

    auto skipCutscene = [&]() {
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);
    };

    // 1. First Shrine checkpoint triggers slowdown prompt once; later checkpoints must NOT slow down!
    auto dojo = std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json");
    GameplayState* dojoPtr = dojo.get();
    engine.scenes().pushState(std::move(dojo));
    engine.scenes().applyPending(engine);
    skipCutscene();

    // Walk/move onto Dojo shrine (col 124 -> x = 1992)
    dojoPtr->mutablePlayer().setPosition({1984.0f, 210.0f});
    for (int i = 0; i < 6 && !dojoPtr->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
    check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedRequiredAction() == GameAction::OpenShop,
          "First campaign Shrine must trigger Blacksmith slow-motion prompt once");
    check(engine.progression().shrineTutorialDone, "First Shrine should mark shrineTutorialDone");

    // Open Shop then close Shop cleanly
    engine.input().setVirtualAction(GameAction::OpenShop, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::OpenShop, false);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Pause, true);
    engine.stepFrame(FIXED_DT);
    engine.input().setVirtualAction(GameAction::Pause, false);
    engine.stepFrame(FIXED_DT);

    // Move to Chapter 1 checkpoints (Shrine #1 at col 66 -> x=1056, Shrine #2 at col 128 -> x=2048)
    auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
    GameplayState* ch1Ptr = ch1.get();
    engine.scenes().changeState(std::move(ch1));
    engine.scenes().applyPending(engine);
    skipCutscene();

    ch1Ptr->mutablePlayer().setPosition({1056.0f, 210.0f});
    for (int i = 0; i < 10; ++i) engine.stepFrame(FIXED_DT);
    check(!ch1Ptr->isGuidedPromptActive() && ch1Ptr->currentTimeScale() > 0.95f,
          "Second Shrine checkpoint in Ch1 must NOT slow down or prompt again");

    ch1Ptr->mutablePlayer().setPosition({2048.0f, 210.0f});
    for (int i = 0; i < 10; ++i) engine.stepFrame(FIXED_DT);
    check(!ch1Ptr->isGuidedPromptActive() && ch1Ptr->currentTimeScale() > 0.95f,
          "Third Shrine checkpoint in Ch1 must NOT slow down or prompt again");

    // 2. Boss Arena Seal keeps non-boss enemies and projectiles out of boss fight!
    Entity* straggler = nullptr;
    for (const auto& e : ch1Ptr->entities()) {
        if (e && !e->isBoss() && e->isEnemy() && e->id() == "c1_t6") {
            straggler = e.get();
            break;
        }
    }
    check(straggler != nullptr, "Ch1 must have non-boss soldier c1_t6");
    // Place straggler right past arenaMinX (2120) chasing Kenji right as boss trigger fires (x = 2225)
    straggler->setPosition({2150.0f, 210.0f});
    straggler->setVelocity({90.0f, 0.0f});
    ch1Ptr->mutablePlayer().setPosition({2230.0f, 210.0f});
    engine.stepFrame(FIXED_DT);
    skipCutscene();

    check(ch1Ptr->isBossTriggered(), "Ch1 boss fight must be triggered");
    check(straggler->bounds().right() <= ch1Ptr->chapter().arenaMinX - 8.0f,
          "Boss arena seal must expel non-boss stragglers outside arenaMinX");

    // Try walking straggler back right and check external projectile blocked at arena barrier
    straggler->setVelocity({140.0f, 0.0f});
    for (int i = 0; i < 20; ++i) engine.stepFrame(FIXED_DT);
    check(straggler->bounds().right() <= ch1Ptr->chapter().arenaMinX - 8.0f,
          "Non-boss soldiers must remain sealed outside boss arena during active duel");

    // External arrow fired from outside the arena gate (2105 -> right across 2120 barrier) must shatter!
    ch1Ptr->mutableProjectiles().emplace_back(
        ProjectileKind::Arrow, Vec2{ch1Ptr->chapter().arenaMinX - 10.0f, 222.0f},
        Vec2{300.0f, 0.0f}, 20, 20.0f, false, nullptr);
    for (int i = 0; i < 8; ++i) engine.stepFrame(FIXED_DT);
    check(ch1Ptr->projectiles().empty(),
          "Projectiles crossing sealed boss arena wall must be blocked/destroyed");

    engine.shutdown();
}

static void testBossStaysScriptedBeforeCutsceneTrigger() {
    std::cout << "Running testBossStaysScriptedBeforeCutsceneTrigger...\n";
    Engine engine;
    check(engine.init("Kurokiri Boss Script Test", 480, 270, true), "Init engine");

    auto skipCutscene = [&]() {
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);
    };

    // 1. Prologue Flashback: Lord Kurogane must stay put after intro cutscene even when Young Kenji is in aggroRange
    auto fb = std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json");
    FlashbackState* fbPtr = fb.get();
    engine.scenes().pushState(std::move(fb));
    engine.scenes().applyPending(engine);
    skipCutscene();

    Entity* kurogane = nullptr;
    for (const auto& e : fbPtr->entities()) {
        if (e && e->id() == "boss_kurogane") { kurogane = e.get(); break; }
    }
    check(kurogane != nullptr, "Prologue must spawn boss_kurogane");
    float startX = kurogane->position().x;
    check(kurogane->isScripted(), "boss_kurogane must remain scripted after prologue_intro");

    // Place Young Kenji within aggroRange (1430 - 1150 = 280 <= 360) but before bossTriggerX (1220)
    fbPtr->mutablePlayer().setPosition({1150.0f, 216.0f});
    for (int i = 0; i < 60; ++i) engine.stepFrame(FIXED_DT);
    check(kurogane->isScripted() && std::abs(kurogane->position().x - startX) < 1.0f,
          "boss_kurogane must stay stationary before prologue_tragedy triggers");

    // 2. Normal chapter (Ch1): boss_goro stays scripted after intro, then activates after boss cutscene
    auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
    GameplayState* ch1Ptr = ch1.get();
    engine.scenes().changeState(std::move(ch1));
    engine.scenes().applyPending(engine);
    skipCutscene();

    Entity* goro = nullptr;
    for (const auto& e : ch1Ptr->entities()) {
        if (e && e->id() == "boss_goro") { goro = e.get(); break; }
    }
    check(goro != nullptr && goro->isScripted(), "boss_goro must remain scripted after ch1_intro");

    ch1Ptr->mutablePlayer().setPosition({ch1Ptr->chapter().bossTriggerX + 10.0f, 210.0f});
    engine.stepFrame(FIXED_DT);
    skipCutscene();
    check(ch1Ptr->isBossTriggered() && !goro->isScripted(),
          "boss_goro must activate once ch1 boss cutscene completes");

    engine.shutdown();
}

static void testJsonUnicodeAndPlayerNameFlow() {
    std::cout << "Running testJsonUnicodeAndPlayerNameFlow...\n";

    // 1. JSON \uXXXX decoding must turn em-dashes/smart punctuation into clean ASCII (no "2014" leak)
    JsonValue parsed;
    std::string err;
    const std::string rawJson =
        R"({"a":"Run\u2014remember","b":"Don\u2019t wait\u2026","c":"\u201CHi\u201D \u0041","d":"x \u2014 y"})";
    check(JsonParser::parseString(rawJson, parsed, &err), ("JSON parse failed: " + err).c_str());
    check(parsed.get("a").asString() == "Run - remember", "Em-dash \\u2014 must decode cleanly without spaces glitch");
    check(parsed.get("b").asString() == "Don't wait...", "Smart apostrophe and ellipsis must decode cleanly");
    check(parsed.get("c").asString() == "\"Hi\" A", "Smart quotes and ASCII \\u0041 must decode cleanly");
    check(parsed.get("d").asString() == "x - y", "Spaced em-dash must not emit double spaces");

    // 2. All generated cutscene JSON files must have zero "2014", "\u", or hardcoded "Kenji"/"KENJI"
    for (const auto& entry : fs::directory_iterator("data/cutscenes")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        std::string content;
        JsonValue doc;
        check(JsonParser::parseFile(entry.path().string(), doc, &err),
              ("Cutscene JSON parse failed: " + entry.path().string()).c_str());
        FILE* fp = std::fopen(entry.path().string().c_str(), "rb");
        check(fp != nullptr, "Failed to open cutscene file for raw scan");
        char buf[1024];
        while (std::size_t n = std::fread(buf, 1, sizeof(buf), fp)) content.append(buf, n);
        std::fclose(fp);
        check(content.find("2014") == std::string::npos,
              ("Found stray '2014' in " + entry.path().string()).c_str());
        check(content.find("\\u") == std::string::npos,
              ("Found raw \\u escape in " + entry.path().string()).c_str());
        check(content.find("Kenji") == std::string::npos && content.find("KENJI") == std::string::npos,
              ("Found hardcoded Kenji in " + entry.path().string()).c_str());
    }

    // 3. CutsceneDirector substitutes {PLAYER} and {PLAYER_UPPER} in dialogue speaker and text
    {
        CutsceneDirector dir;
        CutsceneContext ctx;
        ctx.playerName = "Sora";
        CutsceneAction d1;
        d1.type = CutsceneActionType::Dialogue;
        d1.speaker = "MASTER RENJIRO";
        d1.text = "Hold steady, {PLAYER}.";
        CutsceneAction d2;
        d2.type = CutsceneActionType::Dialogue;
        d2.speaker = "YOUNG {PLAYER_UPPER}";
        d2.text = "Yes, Father!";
        dir.startFromActions({d1, d2}, ctx);
        check(dir.activeDialogueSpeaker() == "MASTER RENJIRO" &&
              dir.activeDialogueText() == "Hold steady, Sora.",
              "Dialogue text must substitute {PLAYER} with custom name");

        InputManager in;
        ctx.input = &in;
        in.setVirtualAction(GameAction::AdvanceDialogue, true);
        in.beginFrame();
        dir.update(FIXED_DT, ctx); // completes typewriter reveal
        in.setVirtualAction(GameAction::AdvanceDialogue, false);
        in.beginFrame();
        dir.update(FIXED_DT, ctx);
        in.setVirtualAction(GameAction::AdvanceDialogue, true);
        in.beginFrame();
        dir.update(FIXED_DT, ctx); // advances to dialogue 2
        check(dir.activeDialogueSpeaker() == "YOUNG SORA",
              "Dialogue speaker plate must substitute {PLAYER_UPPER}");

        // Blank player name falls back to "Kenji"
        ctx.playerName = "   ";
        dir.startFromActions({d1}, ctx);
        check(dir.activeDialogueText() == "Hold steady, Kenji.",
              "Blank playerName must fall back to Kenji in cutscenes");
    }

    // 4. TitleState PLAY / SAVE SLOTS -> SlotSelect -> NameEntry -> DifficultySelect -> FlashbackState
    {
        fs::path tmpDir = fs::temp_directory_path() / "kurokiri_name_entry_test";
        std::error_code ec;
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);

        Engine engine;
        engine.saves().setBaseDir(tmpDir.string());
        check(engine.init("Kurokiri Name Entry Test", 480, 270, true), "Init engine");
        engine.scenes().pushState(std::make_unique<TitleState>());
        engine.scenes().applyPending(engine);

        auto tapConfirm = [&]() {
            engine.input().setVirtualAction(GameAction::Confirm, true);
            engine.stepFrame(FIXED_DT);
            engine.input().setVirtualAction(GameAction::Confirm, false);
            engine.stepFrame(FIXED_DT);
        };

        tapConfirm(); // Main -> SlotSelect
        check(!engine.input().isTextInputActive(), "Opening SlotSelect must not activate text input yet");
        tapConfirm(); // Empty Slot 1 -> NameEntry
        check(engine.input().isTextInputActive(), "Selecting empty slot must open NameEntry with text input active");

        auto sendText = [&](const char* s) {
            SDL_Event ev{};
            ev.type = SDL_TEXTINPUT;
            std::strncpy(ev.text.text, s, SDL_TEXTINPUTEVENT_TEXT_SIZE - 1);
            engine.input().processEvent(ev);
        };
        auto sendKey = [&](SDL_Keycode sym) {
            SDL_Event ev{};
            ev.type = SDL_KEYDOWN;
            ev.key.keysym.sym = sym;
            ev.key.repeat = 0;
            engine.input().processEvent(ev);
        };

        sendText("SoraX");
        sendKey(SDLK_BACKSPACE);
        engine.stepFrame(FIXED_DT);
        sendKey(SDLK_ESCAPE);
        engine.stepFrame(FIXED_DT);
        check(!engine.input().isTextInputActive(), "ESC in NameEntry must deactivate text input and return to SlotSelect");
        check(engine.progression().playerName == "Kenji", "Cancelling NameEntry must not overwrite playerName");

        // Re-open NameEntry on empty Slot 1, confirm "Sora", then confirm default Ronin in DifficultySelect
        tapConfirm();
        check(engine.input().isTextInputActive(), "Re-opening NameEntry must activate text input");
        sendText("  SoraX");
        sendKey(SDLK_BACKSPACE);
        sendKey(SDLK_RETURN);
        engine.stepFrame(FIXED_DT);
        check(!engine.input().isTextInputActive(), "Confirming NameEntry must end text input before DifficultySelect");
        tapConfirm(); // DifficultySelect (default Ronin) -> FlashbackState

        check(engine.progression().playerName == "Sora",
              "Chosen player name must persist across startNewCampaign() into FlashbackState");
        check(engine.progression().difficulty == Difficulty::Ronin,
              "Default DifficultySelect choice must be Ronin");
        auto* fb = dynamic_cast<FlashbackState*>(engine.scenes().top());
        check(fb != nullptr, "Confirming DifficultySelect must launch Prologue FlashbackState");

        engine.shutdown();
        fs::remove_all(tmpDir, ec);
    }
}

static void testArenaTeleportClampPhase2EmbersHazardAndParry() {
    std::cout << "Running testArenaTeleportClampPhase2EmbersHazardAndParry...\n";

    TileMap map;
    map.buildFromRows({
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "....................^^^.................................",
        "########################################################"
    }, ChapterTheme::Sanctum);

    // 1. Boss::ShadowBackstab & DualAssassin blink stay inside [arenaMinX, arenaMaxX]
    {
        constexpr float kArenaMin = 400.0f;
        constexpr float kArenaMax = 720.0f;
        ParticleSystem pt(128);
        HitboxManager hb;
        float hs = 0.0f;
        Player p;
        WorldContext w;
        w.tileMap = &map;
        w.particles = &pt;
        w.hitboxes = &hb;
        w.player = &p;
        w.hitstopTimer = &hs;
        w.bossArenaActive = true;
        w.arenaMinX = kArenaMin;
        w.arenaMaxX = kArenaMax;

        struct TestKagero : public Boss {
            TestKagero() : Boss(EnemyArchetype::BossKagero) {}
            using Boss::decideAttackPattern;
        };
        TestKagero kagero;
        kagero.setSpawnAnchor({kArenaMin + 120.0f, 202.0f});
        kagero.onHurt(static_cast<int>(kagero.maxHp() * 0.6f), 0.0f, {0, 0}, true, w);
        check(kagero.phase() == 2, "BossKagero must enter phase 2");

        // Left edge: player facing Right -> ShadowBackstab targets player.center.x - 28 < kArenaMin
        p.setPosition({kArenaMin + 6.0f, 210.0f});
        p.setFacing(Direction::Right);
        kagero.setPosition({kArenaMin + 120.0f, 202.0f});
        bool sawLeftClamp = false;
        for (int i = 0; i < 6; ++i) {
            kagero.decideAttackPattern(w);
            check(kagero.bounds().left() >= kArenaMin + 3.9f &&
                  kagero.bounds().right() <= kArenaMax - 3.9f,
                  "Boss::ShadowBackstab must clamp left teleport inside active sealed arena");
            if (kagero.position().x <= kArenaMin + 4.1f) sawLeftClamp = true;
        }
        check(sawLeftClamp, "Test must trigger Boss::ShadowBackstab against left arena edge");

        // Right edge: player facing Left -> ShadowBackstab targets player.center.x + 28 > kArenaMax
        p.setPosition({kArenaMax - 20.0f, 210.0f});
        p.setFacing(Direction::Left);
        kagero.setPosition({kArenaMax - 120.0f, 202.0f});
        bool sawRightClamp = false;
        for (int i = 0; i < 6; ++i) {
            kagero.decideAttackPattern(w);
            check(kagero.bounds().left() >= kArenaMin + 3.9f &&
                  kagero.bounds().right() <= kArenaMax - 3.9f,
                  "Boss::ShadowBackstab must clamp right teleport inside active sealed arena");
            if (kagero.bounds().right() >= kArenaMax - 4.1f) sawRightClamp = true;
        }
        check(sawRightClamp, "Test must trigger Boss::ShadowBackstab against right arena edge");

        struct TestAssassin : public DualAssassin {
            using DualAssassin::decideAttackPattern;
        };
        TestAssassin assassin;
        p.setPosition({kArenaMin + 6.0f, 210.0f});
        assassin.setPosition({kArenaMin + 120.0f, 212.0f}); // pos_.x > player.x -> targetX = center - 26 < kArenaMin
        bool sawAssassinLeft = false;
        for (int i = 0; i < 6; ++i) {
            assassin.decideAttackPattern(w);
            check(assassin.bounds().left() >= kArenaMin + 3.9f &&
                  assassin.bounds().right() <= kArenaMax - 3.9f,
                  "DualAssassin blink must clamp left teleport inside active sealed arena");
            if (assassin.position().x <= kArenaMin + 4.1f) sawAssassinLeft = true;
        }
        check(sawAssassinLeft, "Test must trigger DualAssassin blink against left arena edge");

        p.setPosition({kArenaMax - 20.0f, 210.0f});
        assassin.setPosition({kArenaMin + 100.0f, 212.0f}); // pos_.x < player.x -> targetX = center + 26 > kArenaMax
        bool sawAssassinRight = false;
        for (int i = 0; i < 6; ++i) {
            assassin.decideAttackPattern(w);
            check(assassin.bounds().left() >= kArenaMin + 3.9f &&
                  assassin.bounds().right() <= kArenaMax - 3.9f,
                  "DualAssassin blink must clamp right teleport inside active sealed arena");
            if (assassin.bounds().right() >= kArenaMax - 4.1f) sawAssassinRight = true;
        }
        check(sawAssassinRight, "Test must trigger DualAssassin blink against right arena edge");
    }

    // 2. BossKurogane phase-2 cutscene trigger ID is "ch8_boss_phase2" and embers are dt-driven
    {
        ParticleSystem pt(128);
        HitboxManager hb;
        float hs = 0.0f;
        std::string triggeredId;
        WorldContext w;
        w.tileMap = &map;
        w.particles = &pt;
        w.hitboxes = &hb;
        w.hitstopTimer = &hs;
        w.triggerCutscene = [&](const std::string& id) { triggeredId = id; };

        Boss kurogane(EnemyArchetype::BossKurogane);
        kurogane.setSpawnAnchor({300.0f, 202.0f});
        kurogane.onHurt(static_cast<int>(kurogane.maxHp() * 0.45f), 0.0f, {0, 0}, true, w);
        check(kurogane.phase() == 2 && triggeredId == "ch8_boss_phase2",
              "BossKurogane phase 2 must trigger 'ch8_boss_phase2'");

        pt.clear();
        // 18 slow-mo ticks of 0.005s = 0.090s (< 0.10s interval) -> zero embers yet
        for (int i = 0; i < 18; ++i) kurogane.update(0.005f, w);
        check(pt.activeCount() == 0,
              "Phase-2 ember spawning must not fire per slow-mo frame before dt interval elapses");
        // Cross 0.10s threshold -> emits exactly 1 ember
        kurogane.update(0.02f, w);
        check(pt.activeCount() == 1,
              "Phase-2 ember spawning must emit exactly 1 ember once dt reaches interval");
    }

    // 3. Hazard knockback pushes player horizontally away from spikes/motion, not straight up
    {
        HitboxManager hb;
        float hs = 0.0f;
        WorldContext w;
        w.tileMap = &map;
        w.hitboxes = &hb;
        w.hitstopTimer = &hs;

        // Moving right onto spikes -> knocked left & up
        Player pr;
        pr.setPosition({318.0f, 210.0f});
        pr.setVelocity({120.0f, 0.0f});
        pr.update(FIXED_DT, w);
        check(pr.velocity().x < 0.0f && pr.velocity().y < 0.0f,
              "Walking right into spikes must knock player left and upward");

        // Moving left onto spikes -> knocked right & up
        Player pl;
        pl.setPosition({354.0f, 210.0f});
        pl.setVelocity({-120.0f, 0.0f});
        pl.update(FIXED_DT, w);
        check(pl.velocity().x > 0.0f && pl.velocity().y < 0.0f,
              "Walking left into spikes must knock player right and upward");

        // Stationary drop near left edge of spike bed (tiles 20..22 -> center 344) -> knocked left & up
        Player pd;
        pd.setPosition({318.0f, 210.0f});
        pd.setVelocity({0.0f, 0.0f});
        pd.update(FIXED_DT, w);
        check(pd.velocity().x < 0.0f && pd.velocity().y < 0.0f,
              "Landing on left edge of spikes must knock player left and upward");
    }

    // 4. Parry mash counter increments at most once per tap+release, while rapid taps still trigger anti-spam
    {
        HitboxManager hb;
        InputManager in;
        float hs = 0.0f;
        WorldContext w;
        w.tileMap = &map;
        w.hitboxes = &hb;
        w.input = &in;
        w.hitstopTimer = &hs;

        Player p;
        p.setPosition({100.0f, 210.0f});
        // Single clean tap + release
        in.setVirtualAction(GameAction::ParryBlock, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::ParryBlock, false);
        for (int i = 0; i < 20 && p.state() == PlayerState::Guard; ++i) {
            in.beginFrame();
            p.update(FIXED_DT, w);
        }
        check(p.state() == PlayerState::Idle && p.parryMashCount() == 1,
              "Single empty parry tap + release must increment parryMashCount_ at most once");

        // Wait for decay to reset
        for (int i = 0; i < 40; ++i) {
            in.beginFrame();
            p.update(FIXED_DT, w);
        }
        check(p.parryMashCount() == 0, "parryMashCount_ must decay back to 0");

        // Re-tap inside Guard then clean release must NOT double-increment to 2
        in.setVirtualAction(GameAction::ParryBlock, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        float w1 = p.currentParryWindow();
        in.setVirtualAction(GameAction::ParryBlock, false);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::ParryBlock, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        float w2 = p.currentParryWindow();
        in.setVirtualAction(GameAction::ParryBlock, false);
        for (int i = 0; i < 20 && p.state() == PlayerState::Guard; ++i) {
            in.beginFrame();
            p.update(FIXED_DT, w);
        }
        check(w2 < w1 && p.parryMashCount() == 1,
              "Rapid re-tap inside Guard must shrink parry window and not double-increment on release");
    }
}

static void testRestartFlagsShopRefillShrineAndChapterSelect() {
    std::cout << "Running testRestartFlagsShopRefillShrineAndChapterSelect...\n";

    // 1. Buying Supply Refill THEN Kunai Pouch (+3) in a single ShopState visit must apply BOTH
    {
        Engine engine;
        check(engine.init("Kurokiri Restart Flags Test", 480, 270, true), "Init engine");
        engine.progression().ryo = 300;
        engine.progression().learnMove(CombatMoveBit::KunaiThrow);
        auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
        GameplayState* ch1Ptr = ch1.get();
        engine.scenes().pushState(std::move(ch1));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);

        // Throw one kunai so player starts below max (5/6)
        engine.input().setVirtualAction(GameAction::ThrowKunai, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::ThrowKunai, false);
        for (int i = 0; i < 15; ++i) engine.stepFrame(FIXED_DT);
        check(ch1Ptr->player().kunaiCount() < ch1Ptr->player().maxKunai(),
              "Player must have spent a kunai before testing refill");

        auto tap = [&](GameAction a) {
            engine.input().setVirtualAction(a, true);
            engine.stepFrame(FIXED_DT);
            engine.input().setVirtualAction(a, false);
            engine.stepFrame(FIXED_DT);
        };

        engine.scenes().pushState(std::make_unique<ShopState>());
        engine.scenes().applyPending(engine);
        // Selected starts at 0 (Murasame); move down to 9 (REFILL KUNAI & GOURD) and buy
        for (int i = 0; i < 9; ++i) tap(GameAction::MenuDown);
        tap(GameAction::Confirm);
        // Move up to 5 (KUNAI POUCH +3 MAX) and buy — must OR with RefillSupplies, not overwrite!
        for (int i = 0; i < 4; ++i) tap(GameAction::MenuUp);
        tap(GameAction::Confirm);
        // Close shop and step gameplay 1 frame
        tap(GameAction::Cancel);
        engine.stepFrame(FIXED_DT);
        check(ch1Ptr->player().maxKunai() == 9 && ch1Ptr->player().kunaiCount() == 9,
              "Buying Supply Refill then Upgrade in one shop visit must apply BOTH sync and refill");

        // 2. Boss-arena retry preserves activated shrines; full chapter restart clears stale HUD flags
        Vec2 shrinePos{};
        bool foundShrine = false;
        for (const auto& pr : ch1Ptr->tileMap().props()) {
            if (pr.kind == "shrine") {
                shrinePos = pr.worldPos;
                foundShrine = true;
                break;
            }
        }
        check(foundShrine, "Ch1 must have at least one shrine prop");
        engine.progression().shrineTutorialDone = true;
        ch1Ptr->mutablePlayer().setPosition({shrinePos.x - 7.0f, shrinePos.y - 30.0f});
        engine.stepFrame(FIXED_DT);
        check(ch1Ptr->checkpointBannerTimer() > 0.0f, "Attuning shrine must trigger banner timer");

        // Toggle controls help overlay on
        tap(GameAction::ToggleControlsHelp);
        check(ch1Ptr->isControlsOverlayVisible(), "F1 must open controls overlay");

        // Enter boss arena, then retry from checkpoint via PauseState (uses PendingRestartFlag::RespawnCheckpoint)
        ch1Ptr->mutablePlayer().setPosition({ch1Ptr->chapter().bossTriggerX + 10.0f, 210.0f});
        engine.stepFrame(FIXED_DT);
        tap(GameAction::SkipCutscene);
        check(ch1Ptr->isBossTriggered(), "Ch1 boss must be triggered before retry test");

        engine.scenes().pushState(std::make_unique<PauseState>());
        engine.scenes().applyPending(engine);
        for (int i = 0; i < 3; ++i) tap(GameAction::MenuDown); // RESTART CHECKPOINT
        tap(GameAction::Confirm);
        engine.stepFrame(FIXED_DT);

        bool shrineStillActive = false;
        for (const auto& pr : ch1Ptr->tileMap().props()) {
            if (pr.kind == "shrine" && std::abs(pr.worldPos.x - shrinePos.x) < 1.0f) {
                shrineStillActive = pr.activated;
                break;
            }
        }
        check(shrineStillActive, "Boss-arena checkpoint retry must preserve activated shrines");
        check(!ch1Ptr->isControlsOverlayVisible() && ch1Ptr->checkpointBannerTimer() == 0.0f,
              "loadChapter during retry/restart must clear showControlsOverlay_ and checkpointBannerTimer_");

        // Full chapter restart via PauseState (PendingRestartFlag::RestartChapter)
        tap(GameAction::ToggleControlsHelp);
        check(ch1Ptr->isControlsOverlayVisible(), "F1 must re-open controls overlay");
        engine.scenes().pushState(std::make_unique<PauseState>());
        engine.scenes().applyPending(engine);
        for (int i = 0; i < 4; ++i) tap(GameAction::MenuDown); // RESTART CHAPTER
        tap(GameAction::Confirm);
        engine.stepFrame(FIXED_DT);
        check(!ch1Ptr->isControlsOverlayVisible() && ch1Ptr->checkpointBannerTimer() == 0.0f,
              "Full chapter restart must clear stale HUD overlay and banner timer");

        // 2b. Boss-arena checkpoint retry also preserves tutorialProgress_
        {
            fs::path tmpChapter = fs::temp_directory_path() / "kurokiri_tutorial_retry_test.json";
            FILE* fp = std::fopen(tmpChapter.string().c_str(), "wb");
            check(fp != nullptr, "Create temp chapter JSON for tutorialProgress retry test");
            const char* jsonText =
                "{"
                "\"id\":\"tut_retry\",\"index\":1,\"title\":\"TUT RETRY\",\"subtitle\":\"Test\","
                "\"theme\":\"dojo\",\"music\":\"assets/audio/bgm_dojo.wav\",\"bossMusic\":\"assets/audio/bgm_boss.wav\","
                "\"ambient\":\"\",\"rain\":0,\"sakura\":0,\"ember\":0,"
                "\"playerSpawn\":{\"x\":48,\"y\":210},"
                "\"introCutscene\":\"\",\"bossCutscene\":\"\",\"outroCutscene\":\"\",\"nextChapter\":\"\","
                "\"bossTriggerX\":240,\"arenaMinX\":200,\"arenaMaxX\":480,"
                "\"mapRows\":["
                "\"################################\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"#..............................#\","
                "\"################################\"],"
                "\"tutorials\":[{\"minX\":0,\"maxX\":200,\"targetCount\":1,\"goalEvent\":\"dodge\",\"rewardRyo\":0}],"
                "\"spawns\":[{\"id\":\"boss_goro\",\"type\":\"boss_goro\",\"x\":340,\"y\":202,\"facing\":\"left\"}]"
                "}";
            std::fwrite(jsonText, 1, std::strlen(jsonText), fp);
            std::fclose(fp);

            struct TestTutState : public GameplayState {
                using GameplayState::GameplayState;
                using GameplayState::recordTutorialEvent;
                using GameplayState::respawnAtCheckpoint;
            };
            auto ts = std::make_unique<TestTutState>(tmpChapter.string());
            TestTutState* tsPtr = ts.get();
            engine.scenes().changeState(std::move(ts));
            engine.scenes().applyPending(engine);
            check(tsPtr->tutorialCount() == 1 && !tsPtr->isTutorialCompleted(0),
                  "Temp chapter must start with 1 incomplete tutorial entry");
            tsPtr->recordTutorialEvent(engine, "dodge");
            check(tsPtr->isTutorialCompleted(0) && tsPtr->tutorialProgressCount(0) == 1,
                  "Tutorial progress must mark completed before boss-arena retry");
            tsPtr->mutablePlayer().setPosition({250.0f, 210.0f});
            engine.stepFrame(FIXED_DT);
            check(tsPtr->isBossTriggered(), "Temp chapter boss must trigger before retry");
            tsPtr->respawnAtCheckpoint(engine);
            check(tsPtr->isTutorialCompleted(0) && tsPtr->tutorialProgressCount(0) == 1,
                  "Boss-arena respawnAtCheckpoint must preserve tutorialProgress_");

            std::error_code ec;
            fs::remove(tmpChapter, ec);
        }

        engine.shutdown();
    }

    // 3. Chapter Select preserves earned swords, upgrades, and learned moves; New Campaign resets them
    {
        Engine engine;
        check(engine.init("Kurokiri Chapter Select Progression Test", 480, 270, true), "Init engine");
        auto& prog = engine.progression();
        prog.unlockedSwords[static_cast<int>(SwordId::Hayabusa)] = true;
        prog.equippedSword = SwordId::Hayabusa;
        prog.damageLevel = 2;
        prog.learnMove(CombatMoveBit::ParryRiposte);

        engine.scenes().pushState(std::make_unique<TitleState>());
        engine.scenes().applyPending(engine);
        auto tap = [&](GameAction a) {
            engine.input().setVirtualAction(a, true);
            engine.stepFrame(FIXED_DT);
            engine.input().setVirtualAction(a, false);
            engine.stepFrame(FIXED_DT);
        };
        // Select CHAPTER SELECT (index 1), then Ch I (index 2)
        tap(GameAction::MenuDown);
        tap(GameAction::Confirm);
        tap(GameAction::MenuDown);
        tap(GameAction::MenuDown);
        tap(GameAction::Confirm);
        check(engine.progression().equippedSword == SwordId::Hayabusa &&
              engine.progression().damageLevel == 2 &&
              engine.progression().hasMove(CombatMoveBit::ParryRiposte),
              "Chapter Select must preserve unlocked swords, upgrades, and learned moves");

        // Return to Title and start a new campaign in an empty slot -> must reset progression
        fs::path tmpDir = fs::temp_directory_path() / "kurokiri_chselect_reset_test";
        std::error_code ec;
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);
        engine.saves().setBaseDir(tmpDir.string());
        engine.scenes().clearAndSet(std::make_unique<TitleState>());
        engine.scenes().applyPending(engine);
        tap(GameAction::Confirm); // Main -> SlotSelect
        tap(GameAction::Confirm); // Empty Slot 1 -> NameEntry
        SDL_Event ret{};
        ret.type = SDL_KEYDOWN;
        ret.key.keysym.sym = SDLK_RETURN;
        ret.key.repeat = 0;
        engine.input().processEvent(ret);
        engine.stepFrame(FIXED_DT); // NameEntry -> DifficultySelect
        tap(GameAction::Confirm);   // DifficultySelect -> FlashbackState
        check(engine.progression().equippedSword == SwordId::Murasame &&
              engine.progression().damageLevel == 0 &&
              !engine.progression().hasMove(CombatMoveBit::ParryRiposte),
              "Starting a new campaign must reset progression stats");

        engine.shutdown();
        fs::remove_all(tmpDir, ec);
    }
}

static void testFontCh7GuidedHotkeysMouseBufferAndRain() {
    std::cout << "Running testFontCh7GuidedHotkeysMouseBufferAndRain...\n";

    // 1. BitmapFont UTF-8 em-dash / smart punctuation normalization & pre-wrapped maxChars stability
    {
        BitmapFont font;
        check(font.measureWidth("A\xE2\x80\x94" "B", 1) == font.measureWidth("A-B", 1),
              "UTF-8 em-dash must measure as single ASCII '-' rather than 3 '?' bytes");
        auto lines = font.wrapText("Run \xE2\x80\x94 don\xE2\x80\x99" "t wait\xE2\x80\xA6", 200, 1);
        check(!lines.empty() && lines[0] == "Run - don't wait...",
              "BitmapFont::wrapText must normalize UTF-8 em-dash, apostrophe, and ellipsis");

        // Render via software SDL surface to verify pre-wrap keeps "BB" on line 1 across increasing maxChars
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, 120, 32, 32, SDL_PIXELFORMAT_ARGB8888);
        check(surf != nullptr, "Create software surface for BitmapFont drawWrapped test");
        SDL_Renderer* swRen = SDL_CreateSoftwareRenderer(surf);
        check(swRen != nullptr, "Create software renderer for BitmapFont drawWrapped test");
        {
            ResourceManager rm(swRen);
            check(font.load(rm, "assets/fonts/pixel_font.png"), "Load pixel_font.png for drawWrapped test");
            auto hasLitPixel = [&](int x0, int y0, int x1, int y1) {
                const auto* px = static_cast<const uint32_t*>(surf->pixels);
                int pitchPx = surf->pitch / 4;
                for (int y = y0; y < y1; ++y) {
                    for (int x = x0; x < x1; ++x) {
                        if ((px[y * pitchPx + x] & 0x00FFFFFFu) != 0u) return true;
                    }
                }
                return false;
            };
            SDL_SetRenderDrawColor(swRen, 0, 0, 0, 255);
            SDL_RenderClear(swRen);
            // "AAAA BBBBBBB" at maxWidthPx=60 wraps to line 0="AAAA" (x=4..28), line 1="BBBBBBB" (y=14..21).
            // At maxChars=7 ("AAAA BB"), "BB" must ALREADY render on line 1, never jumping from line 0.
            font.drawWrapped(swRen, "AAAA BBBBBBB", 4, 4, 60, {255, 255, 255, 255}, 1, 7, false);
            SDL_RenderPresent(swRen);
            check(hasLitPixel(4, 4, 28, 12), "Line 0 must render 'AAAA'");
            check(!hasLitPixel(28, 4, 80, 12), "Line 0 must not render partial 'BB' before wrapping");
            check(hasLitPixel(4, 14, 28, 22), "Line 1 must already render 'BB' at maxChars=7");
        }
        SDL_DestroyRenderer(swRen);
        SDL_FreeSurface(surf);
    }

    // 2. Ch7 campaign BGM and Lady Akane cutscene data match generator
    {
        ChapterData ch7;
        check(ChapterData::loadFromFile("data/chapters/ch7_pagoda.json", ch7), "Load ch7_pagoda.json");
        check(ch7.musicPath == "assets/audio/bgm_boss.wav",
              "Ch7 BGM must match bgm_boss.wav across chapter JSON and generator");

        JsonValue bossDoc, outroDoc;
        std::string err;
        check(JsonParser::parseFile("data/cutscenes/ch7_boss.json", bossDoc, &err), "Parse ch7_boss.json");
        check(JsonParser::parseFile("data/cutscenes/ch7_outro.json", outroDoc, &err), "Parse ch7_outro.json");
        const auto& bActs = bossDoc.get("actions").asArray();
        bool foundAkaneBoss = false;
        for (const auto& a : bActs) {
            if (a.get("type").asString() == "dialogue" && a.get("speaker").asString() == "LADY AKANE") {
                foundAkaneBoss = true;
                std::string t = a.get("text").asString();
                check(t.find("Jin") != std::string::npos && t.find("Kuma") != std::string::npos,
                      "Lady Akane boss monologue must mention Jin and Kuma");
                check(a.get("voice").asString() == "boss", "Lady Akane boss voice remains 'boss'");
            }
        }
        check(foundAkaneBoss, "ch7_boss.json must contain Lady Akane dialogue");
        bool foundAkaneOutro = false;
        for (const auto& a : outroDoc.get("actions").asArray()) {
            if (a.get("type").asString() == "dialogue" && a.get("speaker").asString() == "LADY AKANE") {
                foundAkaneOutro = true;
                check(a.get("voice").asString() == "boss", "Lady Akane outro voice remains 'boss'");
            }
        }
        check(foundAkaneOutro, "ch7_outro.json must contain Lady Akane dialogue");
    }

    // 3. Same-frame mouse button press+release registers cleanly
    {
        InputManager in;
        SDL_Event down{};
        down.type = SDL_MOUSEBUTTONDOWN;
        down.button.button = SDL_BUTTON_LEFT;
        SDL_Event up{};
        up.type = SDL_MOUSEBUTTONUP;
        up.button.button = SDL_BUTTON_LEFT;
        in.processEvent(down);
        in.processEvent(up);
        in.beginFrame();
        check(in.justPressed(GameAction::LightAttack) && in.isDown(GameAction::LightAttack) &&
              in.hasBuffered(GameAction::LightAttack),
              "Same-frame mouse press+release must register justPressed/isDown/buffered");
        in.beginFrame();
        check(in.justReleased(GameAction::LightAttack) && !in.isDown(GameAction::LightAttack),
              "Next frame after same-frame mouse click must register release");
    }

    // 4. Engine::stepFrame preserves freshly pressed input buffer during handleInput/update
    {
        struct BufferProbeState : public GameState {
            bool sawBuffer = false;
            void onEnter(Engine&) override {}
            void onExit(Engine&) override {}
            void handleInput(Engine& e) override {
                sawBuffer = e.input().hasBuffered(GameAction::LightAttack);
            }
            void update(Engine&, float) override {}
            void render(Engine&, SDL_Renderer*) override {}
        };
        Engine engine;
        check(engine.init("Kurokiri Buffer Order Test", 480, 270, true), "Init engine");
        auto probe = std::make_unique<BufferProbeState>();
        BufferProbeState* probePtr = probe.get();
        engine.scenes().pushState(std::move(probe));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::LightAttack, true);
        engine.stepFrame(0.20f); // would expire before handleInput if update(dt) ran too early
        check(probePtr->sawBuffer, "Input buffer must still be valid during handleInput on the press frame");
        check(!engine.input().hasBuffered(GameAction::LightAttack),
              "Input buffer must decay at end of stepFrame");
        engine.shutdown();
    }

    // 5. Slow-mo rain uses fractional accumulator (no unconditional +1 spike)
    {
        ParticleSystem ps(64);
        ps.emitWeather({0.0f, 0.0f, 480.0f, 270.0f}, 0.5f, 0.0f, 0.0f, 0.002f); // 0.22 drops
        check(ps.activeCount() == 0, "Slow-mo rain tick (0.22 expected) must not spike +1 drop");
        for (int i = 0; i < 4; ++i) {
            ps.emitWeather({0.0f, 0.0f, 480.0f, 270.0f}, 0.5f, 0.0f, 0.0f, 0.002f);
        }
        check(ps.activeCount() == 1, "Five slow-mo ticks (1.10 expected) must emit 1 rain drop");
    }

    // 6. ESC (Pause) and F1 (Controls Help) work during active guided prompts
    {
        Engine engine;
        check(engine.init("Kurokiri Guided Hotkeys Test", 480, 270, true), "Init engine");
        auto dojo = std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json");
        GameplayState* dojoPtr = dojo.get();
        engine.scenes().pushState(std::move(dojo));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);

        engine.input().setVirtualAction(GameAction::MoveRight, true);
        for (int i = 0; i < 360 && !dojoPtr->isGuidedPromptActive(); ++i) {
            engine.stepFrame(FIXED_DT);
        }
        engine.input().setVirtualAction(GameAction::MoveRight, false);
        check(dojoPtr->isGuidedPromptActive(), "Must reach active guided prompt on Doll 1");

        engine.input().setVirtualAction(GameAction::ToggleControlsHelp, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::ToggleControlsHelp, false);
        engine.stepFrame(FIXED_DT);
        check(dojoPtr->isControlsOverlayVisible(), "F1 Controls Help must open during guided prompt");

        engine.input().setVirtualAction(GameAction::Pause, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::Pause, false);
        engine.stepFrame(FIXED_DT);
        check(dynamic_cast<PauseState*>(engine.scenes().top()) != nullptr,
              "ESC Pause must open during guided prompt");

        engine.shutdown();
    }
}

static void testPagodaPlatformSpriteAndBossArenasHaveNoPlatforms() {
    std::cout << "Running testPagodaPlatformSpriteAndBossArenasHaveNoPlatforms...\n";

    // 1. Pagoda (Ch7) OneWay platforms must use stone platform tile (4, 3), never fire hazard (3, 3)
    TileMap pagodaMap;
    pagodaMap.buildFromRows({"====", "####"}, ChapterTheme::Pagoda);
    const TileCell& pCell = pagodaMap.cellAt(0, 0);
    check(pCell.type == TileType::OneWay && pCell.atlasCol == 4 && pCell.atlasRow == 3,
          "ChapterTheme::Pagoda OneWay platforms must map to atlas (4, 3), not fire hazard (3, 3)");

    // 2. Every campaign chapter boss arena [arenaMinX, arenaMaxX] must have zero OneWay platforms
    for (const auto& chPath : ChapterData::campaignChapterPaths()) {
        ChapterData ch;
        check(ChapterData::loadFromFile(chPath, ch), ("Load chapter: " + chPath).c_str());
        int minCol = std::max(0, static_cast<int>(ch.arenaMinX) / TILE_SIZE);
        int maxCol = static_cast<int>(ch.arenaMaxX) / TILE_SIZE;
        TileMap map;
        map.buildFromRows(ch.mapRows, ch.theme);
        for (int ty = 0; ty < map.heightTiles(); ++ty) {
            for (int tx = minCol; tx <= maxCol && tx < map.widthTiles(); ++tx) {
                const TileCell& cell = map.cellAt(tx, ty);
                check(cell.type != TileType::OneWay,
                      ("Boss arena in " + chPath + " must not contain OneWay platforms").c_str());
            }
        }
        // Also verify every Pagoda OneWay outside the arena uses (4, 3)
        if (ch.theme == ChapterTheme::Pagoda) {
            int found = 0;
            for (int ty = 0; ty < map.heightTiles(); ++ty) {
                for (int tx = 0; tx < map.widthTiles(); ++tx) {
                    const TileCell& c = map.cellAt(tx, ty);
                    if (c.type == TileType::OneWay) {
                        ++found;
                        check(c.atlasCol == 4 && c.atlasRow == 3,
                              "Every Ch7 Pagoda OneWay tile must use stone platform (4, 3)");
                    }
                }
            }
            check(found > 0, "Ch7 Pagoda must still have non-arena OneWay platforms");
        }
    }
}

static void testSlowMoGatesMidSequenceLockAndAggroRanges() {
    std::cout << "Running testSlowMoGatesMidSequenceLockAndAggroRanges...\n";

    // 1. Slow-mo gates: airborne above doll & facing away must NOT trigger; grounded facing triggers cleanly
    {
        Engine engine;
        check(engine.init("Kurokiri SlowMo Gates Test", 480, 270, true), "Init engine");
        auto dojo = std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json");
        GameplayState* dojoPtr = dojo.get();
        engine.scenes().pushState(std::move(dojo));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);

        // Above doll_1 (x=340, y=210) while airborne
        dojoPtr->mutablePlayer().setPosition({336.0f, 150.0f});
        dojoPtr->mutablePlayer().setFacing(Direction::Right);
        for (int i = 0; i < 6; ++i) engine.stepFrame(FIXED_DT);
        check(!dojoPtr->isGuidedPromptActive(),
              "Airborne player above doll_1 must not trigger slow-mo prompt");

        // Grounded at close range (dx=24) but facing AWAY from doll_1
        dojoPtr->mutablePlayer().setPosition({316.0f, 210.0f});
        dojoPtr->mutablePlayer().setVelocity({0.0f, 0.0f});
        dojoPtr->mutablePlayer().setFacing(Direction::Left);
        for (int i = 0; i < 6; ++i) engine.stepFrame(FIXED_DT);
        check(!dojoPtr->isGuidedPromptActive(),
              "Grounded player facing away from doll_1 must not trigger slow-mo prompt");

        // Grounded and facing TOWARD doll_1 triggers cleanly
        dojoPtr->mutablePlayer().setFacing(Direction::Right);
        for (int i = 0; i < 6 && !dojoPtr->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
        check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedComboStep() == 0,
              "Grounded player facing doll_1 within strike range must trigger prompt 1/3");

        // 2. Mid-sequence input lock between sub-steps (ESC & F1 remain allowed), unlocked on completion
        engine.input().setVirtualAction(GameAction::LightAttack, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::LightAttack, false);
        check(dojoPtr->guidedComboStep() == 1 && !dojoPtr->isGuidedPromptActive(),
              "Step 1/3 should transition into mid-sequence animation");
        check(!engine.input().isActionAllowed(GameAction::MoveLeft) &&
              !engine.input().isActionAllowed(GameAction::Jump) &&
              !engine.input().isActionAllowed(GameAction::HeavyAttack) &&
              engine.input().isActionAllowed(GameAction::Pause) &&
              engine.input().isActionAllowed(GameAction::ToggleControlsHelp),
              "Gameplay inputs must be locked mid-sequence while Pause/F1 stay allowed");

        // Try pressing unrelated keys mid-sequence — must not break combo step
        engine.input().setVirtualAction(GameAction::MoveLeft, true);
        engine.input().setVirtualAction(GameAction::Jump, true);
        engine.input().setVirtualAction(GameAction::HeavyAttack, true);
        for (int i = 0; i < 80 && !dojoPtr->isGuidedPromptActive(); ++i) {
            engine.stepFrame(FIXED_DT);
        }
        engine.input().setVirtualAction(GameAction::MoveLeft, false);
        engine.input().setVirtualAction(GameAction::Jump, false);
        engine.input().setVirtualAction(GameAction::HeavyAttack, false);
        check(dojoPtr->isGuidedPromptActive() && dojoPtr->guidedComboStep() == 1,
              "Blocked inputs mid-sequence must not interrupt reaching step 2/3");

        // Complete 2/3 and 3/3 -> input filter must clear!
        engine.input().setVirtualAction(GameAction::LightAttack, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::LightAttack, false);
        for (int i = 0; i < 80 && !dojoPtr->isGuidedPromptActive(); ++i) engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::LightAttack, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::LightAttack, false);
        check(dojoPtr->guidedComboStep() == 3 &&
              engine.input().isActionAllowed(GameAction::MoveLeft) &&
              engine.input().isActionAllowed(GameAction::MoveRight),
              "Completing multi-step sequence must restore full player input");

        engine.shutdown();
    }

    // 3. Reduced enemy aggro ranges (especially DualAssassin and RangedEnemy)
    {
        TileMap flat;
        flat.buildFromRows({
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "................................................................",
            "################################################################"
        }, ChapterTheme::Alley);

        auto checkAggro = [&](Enemy& e, float farDx, float closeDx, const char* name) {
            float hs = 0.0f;
            Player p;
            WorldContext w;
            w.tileMap = &flat;
            w.player = &p;
            w.hitstopTimer = &hs;
            e.setSpawnAnchor({400.0f, 210.0f});
            p.setPosition({400.0f - farDx, 210.0f});
            e.update(FIXED_DT, w);
            check(e.aiState() == EnemyAIState::Patrol,
                  (std::string(name) + " must not aggro at old long range").c_str());
            p.setPosition({400.0f - closeDx, 210.0f});
            e.update(FIXED_DT, w);
            check(e.aiState() == EnemyAIState::Approach,
                  (std::string(name) + " must aggro once player closes into reduced range").c_str());
        };

        FootSoldier fs;
        checkAggro(fs, 200.0f, 160.0f, "FootSoldier");
        ArmoredBrute brute;
        checkAggro(brute, 200.0f, 160.0f, "ArmoredBrute");
        DualAssassin assassin;
        checkAggro(assassin, 220.0f, 165.0f, "DualAssassin");
        RangedEnemy archer(false);
        checkAggro(archer, 250.0f, 195.0f, "Archer");
        RangedEnemy gunner(true);
        checkAggro(gunner, 250.0f, 195.0f, "Gunner");
    }
}

static void testFocusMeterHealSpotlightAndIaijutsu() {
    std::cout << "Running testFocusMeterHealSpotlightAndIaijutsu...\n";

    TileMap flat;
    flat.buildFromRows({
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "........................................................",
        "########################################################"
    }, ChapterTheme::Alley);

    // 1. Focus starts locked in Prologue & Dojo, unlocks on BossTatsuya defeat, and auto-unlocks in Ch I+
    {
        Engine engine;
        check(engine.init("Kurokiri Focus Unlock Test", 480, 270, true), "Init engine");
        auto fb = std::make_unique<FlashbackState>("data/chapters/prologue_flashback.json");
        FlashbackState* fbPtr = fb.get();
        engine.scenes().pushState(std::move(fb));
        engine.scenes().applyPending(engine);
        check(!engine.progression().focusUnlocked && !fbPtr->player().isFocusUnlocked() &&
              fbPtr->player().focus() == 0.0f,
              "Prologue Young Kenji must have Focus locked/hidden");

        auto dojo = std::make_unique<GameplayState>("data/chapters/tutorial_dojo.json");
        GameplayState* dojoPtr = dojo.get();
        engine.scenes().changeState(std::move(dojo));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);
        check(!engine.progression().focusUnlocked && !dojoPtr->player().isFocusUnlocked(),
              "Dojo must start with Focus locked until Sensei Tatsuya is defeated");

        Entity* tatsuya = nullptr;
        for (const auto& e : dojoPtr->entities()) {
            if (e && e->isBoss()) { tatsuya = e.get(); break; }
        }
        check(tatsuya != nullptr, "Dojo must spawn BossTatsuya");
        WorldContext tw;
        tatsuya->onHurt(9999, 0.0f, {0, 0}, true, tw);
        engine.stepFrame(FIXED_DT);
        check(engine.progression().focusUnlocked && dojoPtr->player().isFocusUnlocked() &&
              dojoPtr->player().focusBlocks() == 1,
              "Defeating Sensei Tatsuya must unlock Focus with 1 ready block");
        engine.shutdown();

        // Direct Chapter Select into Ch I auto-unlocks Focus with 1 filled block
        Engine engine2;
        check(engine2.init("Kurokiri Focus Auto-Unlock Test", 480, 270, true), "Init engine2");
        auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
        GameplayState* ch1Ptr = ch1.get();
        engine2.scenes().pushState(std::move(ch1));
        engine2.scenes().applyPending(engine2);
        check(engine2.progression().focusUnlocked && ch1Ptr->player().isFocusUnlocked() &&
              ch1Ptr->player().focus() == kFocusPerBlock,
              "Loading Ch I+ directly must auto-unlock Focus starting at 1 full block");
        engine2.shutdown();
    }

    // 2. Partial Focus gains (+35 parry, +65 execution, +6/+14 hits), no passive regen, Healing & interruption, Iaijutsu 2-block cost & buff
    {
        HitboxManager hb;
        ParticleSystem pt(128);
        InputManager in;
        CombatSystem combat;
        CampaignStats stats;
        PlayerProgression prog;
        prog.focusUnlocked = true;
        std::vector<Projectile> projs;
        std::vector<std::unique_ptr<Entity>> foes;
        float hs = 0.0f;

        Player p;
        p.syncProgression(prog);
        p.restoreFullAtCheckpoint();
        p.setPosition({100.0f, 210.0f});
        p.setFacing(Direction::Right);
        check(p.focus() == 100.0f && p.maxFocusBlocks() == 2,
              "Unlocked player starts at 1 full block out of 2 max blocks");

        WorldContext w;
        w.tileMap = &flat;
        w.hitboxes = &hb;
        w.particles = &pt;
        w.input = &in;
        w.player = &p;
        w.progression = &prog;
        w.hitstopTimer = &hs;

        // No passive regen
        for (int i = 0; i < 60; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        check(p.focus() == 100.0f, "Focus must not passively regenerate while idle");

        // Perfect parry adds +35 Focus
        p.onSuccessfulParry(w);
        check(std::abs(p.focus() - 135.0f) < 0.01f, "Perfect parry must grant +35 Focus");

        // Light1 hit adds +6 Focus; Heavy hit adds +14 Focus
        auto target = std::make_unique<FootSoldier>();
        target->setSpawnAnchor({128.0f, 210.0f});
        foes.push_back(std::move(target));
        AttackFrameData lightHit{10, 10.0f, 5.0f, 0.0f, 0.0f, true, false, false, false, false, false, 0.0f, 0.0f};
        hb.addHitbox(hb.nextAttackId(), &p, true, {118.0f, 200.0f, 30.0f, 30.0f}, Direction::Right, lightHit);
        combat.resolve(p, foes, projs, w, stats);
        check(std::abs(p.focus() - 141.0f) < 0.01f, "Light hit must grant +6 Focus");

        AttackFrameData heavyHit{15, 20.0f, 10.0f, 0.0f, 0.0f, true, true, true, false, false, false, 0.0f, 0.0f};
        hb.addHitbox(hb.nextAttackId(), &p, true, {118.0f, 200.0f, 30.0f, 30.0f}, Direction::Right, heavyHit);
        combat.resolve(p, foes, projs, w, stats);
        check(std::abs(p.focus() - 155.0f) < 0.01f, "Heavy hit must grant +14 Focus");

        // Iaijutsu must fail with < 2 full blocks (155 < 200)
        in.setVirtualAction(GameAction::Iaijutsu, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::Iaijutsu, false);
        check(p.state() != PlayerState::IaijutsuCharge, "Iaijutsu must require 2 full Focus blocks");

        // Execution grants +65 Focus (clamped to 200 max)
        p.beginExecution(foes[0].get(), w);
        for (int i = 0; i < 35; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        check(std::abs(p.focus() - 200.0f) < 0.01f, "Execution must grant +65 Focus (clamped to max)");

        // Heal costs 1 block, smoothly climbs HP toward healPreviewHp_, and cancels if interrupted by damage
        p.onHurt(60, 0.0f, {0.0f, 0.0f}, false, w);
        for (int i = 0; i < 25; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        int damagedHp = p.hp();
        check(damagedHp == 40, "Player HP should be 40 after taking 60 dmg");
        in.setVirtualAction(GameAction::Heal, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::Heal, false);
        check(p.state() == PlayerState::Healing && std::abs(p.focus() - 100.0f) < 0.01f &&
              p.healPreviewHp() == 78.0f,
              "Heal must consume 1 Focus block, enter Healing state, and preview +38 HP");
        for (int i = 0; i < 12; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        int midHealHp = p.hp();
        check(midHealHp > damagedHp && midHealHp < 78, "HP must climb gradually during Healing state");
        // Hit interrupts heal immediately, preserving only HP already climbed
        p.onHurt(10, 0.0f, {0.0f, 0.0f}, false, w);
        check(p.healPreviewHp() == 0.0f && p.hp() == midHealHp - 10,
              "Taking damage mid-heal must cancel remaining climb cleanly");

        // Complete an uninterrupted heal cleanly to +38
        for (int i = 0; i < 25; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        int beforeFullHeal = p.hp();
        in.setVirtualAction(GameAction::Heal, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::Heal, false);
        for (int i = 0; i < 40; ++i) { in.beginFrame(); p.update(FIXED_DT, w); }
        check(p.hp() == std::min(p.maxHp(), beforeFullHeal + 38) && p.focus() == 0.0f &&
              p.healPreviewHp() == 0.0f,
              "Uninterrupted heal must finish at +38 HP and clear preview");

        // Buffed Iaijutsu consumes 2 blocks and emits 46 dmg / 56 posture hitbox
        p.ensureFocusBlocks(2);
        in.setVirtualAction(GameAction::Iaijutsu, true);
        in.beginFrame();
        p.update(FIXED_DT, w);
        in.setVirtualAction(GameAction::Iaijutsu, false);
        check(p.state() == PlayerState::IaijutsuCharge && p.focus() == 0.0f,
              "Iaijutsu must consume 2 full Focus blocks on entry");
        bool sawBuffedHitbox = false;
        for (int i = 0; i < 25; ++i) {
            hb.clear();
            in.beginFrame();
            p.update(FIXED_DT, w);
            for (const auto& ah : hb.activeHitboxes()) {
                if (ah.data.isIaijutsu) {
                    sawBuffedHitbox = (ah.data.damage == 46 && ah.data.postureDamage == 56.0f && ah.data.breaksGuard);
                }
            }
        }
        check(sawBuffedHitbox, "Iaijutsu must emit buffed 46 dmg / 56 posture guard-breaking hitbox");
    }

    // 3. Shop FOCUS VESSEL (+1) locked until Focus is awakened (focusUnlocked == true)
    {
        PlayerProgression prog;
        prog.ryo = 500;
        prog.focusUnlocked = false;
        check(!ShopState::tryPurchaseOrEquip(8, prog),
              "FOCUS VESSEL must be locked until Focus is unlocked");
        prog.focusUnlocked = true;
        check(ShopState::tryPurchaseOrEquip(8, prog) && prog.maxFocusBlocks(false) == 3,
              "FOCUS VESSEL must be purchasable once Focus is unlocked and grant +1 max Focus block");
    }

    // 4. Non-blocking Heal Spotlight triggers once when HP < 50% with >= 1 block, keeps inputs unlocked & timeScale > 0
    {
        Engine engine;
        check(engine.init("Kurokiri Heal Spotlight Test", 480, 270, true), "Init engine");
        auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
        GameplayState* ch1Ptr = ch1.get();
        engine.scenes().pushState(std::move(ch1));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);

        WorldContext dummy;
        ch1Ptr->mutablePlayer().onHurt(60, 0.0f, {0.0f, 0.0f}, false, dummy); // HP = 40 < 50%
        engine.stepFrame(FIXED_DT);
        check(ch1Ptr->isHealTipActive() && ch1Ptr->currentTimeScale() > 0.0f &&
              !ch1Ptr->isGuidedPromptActive() &&
              engine.input().isActionAllowed(GameAction::MoveRight),
              "Heal Spotlight must activate non-blockingly with timeScale > 0 and inputs unlocked");

        // Let timer expire naturally without pressing any key
        for (int i = 0; i < 190; ++i) engine.stepFrame(FIXED_DT);
        check(!ch1Ptr->isHealTipActive() && engine.progression().healTutorialDone,
              "Heal Spotlight must auto-dismiss without waiting for a keypress");

        // Dropping below 50% again must NOT re-trigger Heal Spotlight
        ch1Ptr->mutablePlayer().healDirect(50);
        ch1Ptr->mutablePlayer().onHurt(60, 0.0f, {0.0f, 0.0f}, false, dummy);
        engine.stepFrame(FIXED_DT);
        check(!ch1Ptr->isHealTipActive(), "Heal Spotlight must trigger only once per campaign");

        engine.shutdown();
    }
}

static void testTutOutroFocusDialogueAndPostDodgeAutoTurn() {
    std::cout << "Running testTutOutroFocusDialogueAndPostDodgeAutoTurn...\n";

    // 1. Verify tut_outro.json mentions the ancient Focus/spirit art and keeps pure ASCII + {PLAYER} tokens
    {
        JsonValue doc;
        std::string err;
        check(JsonParser::parseFile("data/cutscenes/tut_outro.json", doc, &err),
              ("Parse tut_outro.json failed: " + err).c_str());
        std::string combined;
        for (const auto& act : doc.get("actions").asArray()) {
            if (act.get("type").asString() == "dialogue") {
                combined += act.get("speaker").asString() + " " + act.get("text").asString() + " ";
            }
        }
        check(combined.find("Focus") != std::string::npos &&
              combined.find("Zanshin") != std::string::npos &&
              combined.find("{PLAYER}") != std::string::npos &&
              combined.find("{PLAYER_UPPER}") != std::string::npos &&
              combined.find("Kenji") == std::string::npos,
              "tut_outro.json must describe unlocking Zanshin/Focus using {PLAYER}/{PLAYER_UPPER} tokens");
    }

    // 2. Dodging (Shift) right past an enemy auto-turns player toward them so succeeding J attacks them
    {
        Engine engine;
        check(engine.init("Kurokiri Post-Dodge Turn Test", 480, 270, true), "Init engine");
        auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
        GameplayState* ch1Ptr = ch1.get();
        engine.scenes().pushState(std::move(ch1));
        engine.scenes().applyPending(engine);
        engine.input().setVirtualAction(GameAction::SkipCutscene, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::SkipCutscene, false);
        engine.stepFrame(FIXED_DT);

        Entity* soldier = nullptr;
        for (const auto& e : ch1Ptr->entities()) {
            if (e && e->id() == "c1_t1") { soldier = e.get(); break; }
        }
        check(soldier != nullptr, "Ch1 must spawn FootSoldier c1_t1");
        soldier->setScriptedControl(true); // Hold soldier stationary for deterministic dash-through test

        // Place player just left of soldier facing Right, dash straight through to behind them
        ch1Ptr->mutablePlayer().setPosition({soldier->position().x - 24.0f, 210.0f});
        ch1Ptr->mutablePlayer().setFacing(Direction::Right);
        engine.input().setVirtualAction(GameAction::Dash, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::Dash, false);
        for (int i = 0; i < 20 && ch1Ptr->player().state() == PlayerState::Dash; ++i) {
            engine.stepFrame(FIXED_DT);
        }
        check(ch1Ptr->player().center().x > soldier->center().x,
              "Dash must carry player past the stationary enemy");
        check(ch1Ptr->player().facing() == Direction::Left,
              "Finishing dodge-through dash behind enemy must auto-turn player toward enemy");

        // Immediate J press attacks toward the enemy now!
        engine.input().setVirtualAction(GameAction::LightAttack, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::LightAttack, false);
        check(ch1Ptr->player().state() == PlayerState::Light1 &&
              ch1Ptr->player().facing() == Direction::Left,
              "Succeeding J press after dodge-through must swing back toward the enemy");

        // 3. Dashing in open space (no enemy behind within 68px) must NOT flip facing
        ch1Ptr->mutablePlayer().setPosition({90.0f, 210.0f});
        ch1Ptr->mutablePlayer().setFacing(Direction::Right);
        for (int i = 0; i < 25; ++i) engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::Dash, true);
        engine.stepFrame(FIXED_DT);
        engine.input().setVirtualAction(GameAction::Dash, false);
        for (int i = 0; i < 20 && ch1Ptr->player().state() == PlayerState::Dash; ++i) {
            engine.stepFrame(FIXED_DT);
        }
        check(ch1Ptr->player().facing() == Direction::Right,
              "Dashing in open space with no enemy behind must preserve facing");

        engine.shutdown();
    }
}

static void testSaveSlotsAndDifficultyModes() {
    std::cout << "Running testSaveSlotsAndDifficultyModes...\n";

    // 1. SaveManager round-trip, multi-slot isolation, atomic write, corruption & version check
    {
        fs::path tmpDir = fs::temp_directory_path() / "kurokiri_save_manager_test";
        std::error_code ec;
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);

        SaveManager sm;
        sm.setBaseDir(tmpDir.string());

        SaveData s0;
        s0.version = SaveManager::kSaveVersion;
        s0.playerName = "Sora";
        s0.difficulty = Difficulty::Impossible;
        s0.lowestDifficultyPlayed = Difficulty::Ronin;
        s0.chapterPath = "data/chapters/ch2_market.json";
        s0.chapterIndex = 3;
        s0.checkpointX = 240.0f;
        s0.checkpointY = 210.0f;
        s0.hasCheckpoint = true;
        s0.activatedShrines = {{240.0f, 224.0f}};
        s0.progression.playerName = "Sora";
        s0.progression.difficulty = Difficulty::Impossible;
        s0.progression.lowestDifficultyPlayed = Difficulty::Ronin;
        s0.progression.ryo = 180;
        s0.progression.claimedBossMask = 0x5u;
        s0.progression.learnedMovesMask = 0x7Fu;
        s0.progression.focusUnlocked = true;
        s0.stats.totalTimeSec = 123.5f;
        s0.stats.totalKills = 19;

        SaveData s1;
        s1.version = SaveManager::kSaveVersion;
        s1.playerName = "Ren";
        s1.difficulty = Difficulty::Beginner;
        s1.lowestDifficultyPlayed = Difficulty::Beginner;
        s1.chapterPath = "data/chapters/ch1_alleys.json";
        s1.chapterIndex = 2;
        s1.progression.playerName = "Ren";
        s1.progression.difficulty = Difficulty::Beginner;
        s1.progression.lowestDifficultyPlayed = Difficulty::Beginner;
        s1.progression.ryo = 42;
        s1.stats.totalTimeSec = 45.0f;

        check(sm.saveSlot(0, s0), "SaveManager must write slot 0");
        check(sm.saveSlot(1, s1), "SaveManager must write slot 1");

        // Ensure no leftover .tmp files remain after atomic rename
        for (const auto& entry : fs::directory_iterator(tmpDir)) {
            check(entry.path().extension() != ".tmp", "Atomic save must leave no .tmp files behind");
        }

        SaveData l0, l1;
        check(sm.loadSlot(0, l0) && sm.loadSlot(1, l1), "SaveManager must load both slots independently");
        check(l0.playerName == "Sora" && l0.difficulty == Difficulty::Impossible &&
              l0.lowestDifficultyPlayed == Difficulty::Ronin &&
              l0.chapterPath == "data/chapters/ch2_market.json" && l0.chapterIndex == 3 &&
              l0.progression.ryo == 180 && l0.progression.claimedBossMask == 0x5u &&
              l0.progression.learnedMovesMask == 0x7Fu && l0.progression.focusUnlocked &&
              l0.activatedShrines.size() == 1 && l0.stats.totalKills == 19,
              "Slot 0 round-trip must preserve all fields accurately");
        check(l1.playerName == "Ren" && l1.difficulty == Difficulty::Beginner &&
              l1.chapterIndex == 2 && l1.progression.ryo == 42,
              "Slot 1 round-trip must stay isolated from Slot 0");

        check(sm.deleteSlot(0), "deleteSlot(0) must succeed");
        check(!sm.inspectSlot(0).exists, "Deleted slot 0 must report !exists");
        check(sm.inspectSlot(1).exists && sm.inspectSlot(1).playerName == "Ren",
              "Deleting slot 0 must leave slot 1 intact");

        // Corrupt JSON in slot 2
        {
            std::ofstream f(sm.slotPath(2));
            f << "{not valid json";
        }
        SaveData bad;
        check(!sm.loadSlot(2, bad), "Malformed JSON must fail loadSlot safely");
        check(sm.inspectSlot(2).corrupt, "Malformed JSON must flag inspectSlot.corrupt");

        // Wrong schema version in slot 2
        {
            std::ofstream f(sm.slotPath(2));
            f << "{\"version\": 99, \"playerName\": \"Old\", \"chapterPath\": \"data/chapters/ch1_alleys.json\"}";
        }
        check(!sm.loadSlot(2, bad), "Unsupported save version must fail loadSlot safely");
        check(sm.inspectSlot(2).corrupt, "Unsupported save version must flag inspectSlot.corrupt");

        fs::remove_all(tmpDir, ec);
    }

    // 2. DifficultyConfig scaling & lowestDifficultyPlayed one-way latch
    {
        fs::path tmpDir = fs::temp_directory_path() / "kurokiri_diff_scaling_test";
        std::error_code ec;
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);

        Engine engine;
        engine.saves().setBaseDir(tmpDir.string());
        check(engine.init("Kurokiri Difficulty Scaling Test", 480, 270, true), "Init engine");

        engine.startNewCampaign(0, "Sora", Difficulty::Impossible);
        auto& prog = engine.progression();
        check(prog.difficulty == Difficulty::Impossible &&
              prog.lowestDifficultyPlayed == Difficulty::Impossible &&
              std::abs(prog.focusGainMul - 0.80f) < 0.001f,
              "Starting on Impossible must initialize lowestDifficultyPlayed & focusGainMul");

        prog.setDifficulty(Difficulty::Beginner);
        check(prog.difficulty == Difficulty::Beginner &&
              prog.lowestDifficultyPlayed == Difficulty::Beginner &&
              std::abs(prog.focusGainMul - 1.40f) < 0.001f,
              "Lowering to Beginner must lower lowestDifficultyPlayed");

        prog.setDifficulty(Difficulty::Impossible);
        check(prog.difficulty == Difficulty::Impossible &&
              prog.lowestDifficultyPlayed == Difficulty::Beginner &&
              std::abs(prog.focusGainMul - 0.80f) < 0.001f,
              "Raising back to Impossible must keep lowestDifficultyPlayed latched at Beginner");

        // Enemy & Boss scaling across all 3 modes
        Enemy fBeg(EnemyArchetype::FootSoldier), fRon(EnemyArchetype::FootSoldier), fImp(EnemyArchetype::FootSoldier);
        Boss bBeg(EnemyArchetype::BossGoro), bRon(EnemyArchetype::BossGoro), bImp(EnemyArchetype::BossGoro);
        fBeg.applyDifficulty(getDifficultyConfig(Difficulty::Beginner));
        fRon.applyDifficulty(getDifficultyConfig(Difficulty::Ronin));
        fImp.applyDifficulty(getDifficultyConfig(Difficulty::Impossible));
        bBeg.applyDifficulty(getDifficultyConfig(Difficulty::Beginner));
        bRon.applyDifficulty(getDifficultyConfig(Difficulty::Ronin));
        bImp.applyDifficulty(getDifficultyConfig(Difficulty::Impossible));
        check(fBeg.maxHp() < fRon.maxHp() && fRon.maxHp() < fImp.maxHp(),
              "FootSoldier maxHp must scale across Beginner < Ronin < Impossible");
        check(fBeg.maxPosture() < fRon.maxPosture() && fRon.maxPosture() < fImp.maxPosture(),
              "FootSoldier maxPosture must scale across Beginner < Ronin < Impossible");
        check(bBeg.maxHp() < bRon.maxHp() && bRon.maxHp() < bImp.maxHp(),
              "BossGoro maxHp must scale across Beginner < Ronin < Impossible");
        check(bBeg.maxPosture() < bRon.maxPosture() && bRon.maxPosture() < bImp.maxPosture(),
              "BossGoro maxPosture must scale across Beginner < Ronin < Impossible");

        // Player parry window, heal amount, and focus gain multiplier across all 3 modes
        TileMap map;
        map.buildFromRows({
            "........................................",
            "........................................",
            "........................................",
            "........................................",
            "########################################",
        }, ChapterTheme::Alley);
        for (int i = 0; i < 3; ++i) {
            Difficulty d = static_cast<Difficulty>(i);
            const auto& cfg = getDifficultyConfig(d);
            PlayerProgression p;
            p.setDifficulty(d);
            p.focusUnlocked = true;

            Player pl;
            pl.init(engine.resources(), false);
            pl.syncProgression(p);
            pl.setPosition({80.0f, 34.0f});
            pl.ensureFocusBlocks(2);

            InputManager in;
            WorldContext w;
            w.tileMap = &map;
            w.input = &in;
            w.audio = &engine.audio();
            w.resources = &engine.resources();
            w.progression = &p;

            // Settle onto ground first so grounded_ is true
            for (int f = 0; f < 5; ++f) pl.update(FIXED_DT, w);

            // Test parry window (decrement happens before tryStartCombatAction in Player::update)
            in.setVirtualAction(GameAction::ParryBlock, true);
            in.beginFrame();
            pl.update(FIXED_DT, w);
            in.setVirtualAction(GameAction::ParryBlock, false);
            check(std::abs(pl.currentParryWindow() - cfg.parryWindowSec) < 0.002f,
                  "Player parry window must match DifficultyConfig");

            // Test heal amount (let respawn i-frames of 0.6s expire first)
            pl.resetForRespawn({80.0f, 34.0f});
            pl.syncProgression(p);
            for (int f = 0; f < 45; ++f) pl.update(FIXED_DT, w);
            pl.ensureFocusBlocks(2);
            pl.onHurt(50, 0.0f, {0.0f, 0.0f}, false, w);
            for (int f = 0; f < 30; ++f) pl.update(FIXED_DT, w);
            int hpBefore = pl.hp();
            check(hpBefore == 50, "Player must take 50 damage before heal test");
            pl.healWithGourd(w);
            check(std::abs((pl.healPreviewHp() - static_cast<float>(hpBefore)) - static_cast<float>(cfg.healAmount)) < 0.5f,
                  "Player heal amount must match DifficultyConfig");

            // Test focus gain multiplier
            pl.resetForRespawn({80.0f, 34.0f});
            pl.syncProgression(p);
            pl.addFocus(50.0f);
            check(std::abs(pl.focus() - (kFocusPerBlock + 50.0f * cfg.focusGainMul)) < 0.5f,
                  "Player focus gain must scale by DifficultyConfig::focusGainMul");
        }

        engine.shutdown();
        fs::remove_all(tmpDir, ec);
    }

    // 3. Difficulty switch resets boss & teleports to last shrine WITHOUT saving;
    //    auto-save triggers on chapter start, shrine attunement, shop purchase, and boss defeat
    {
        fs::path tmpDir = fs::temp_directory_path() / "kurokiri_diff_switch_autosave_test";
        std::error_code ec;
        fs::remove_all(tmpDir, ec);
        fs::create_directories(tmpDir, ec);

        Engine engine;
        engine.saves().setBaseDir(tmpDir.string());
        check(engine.init("Kurokiri Difficulty Switch AutoSave Test", 480, 270, true), "Init engine");
        engine.startNewCampaign(0, "Kaito", Difficulty::Ronin);
        engine.progression().focusUnlocked = true;

        auto ch1 = std::make_unique<GameplayState>("data/chapters/ch1_alleys.json");
        GameplayState* ch1Ptr = ch1.get();
        engine.scenes().pushState(std::move(ch1));
        engine.scenes().applyPending(engine);

        auto tap = [&](GameAction a) {
            engine.input().setVirtualAction(a, true);
            engine.stepFrame(FIXED_DT);
            engine.input().setVirtualAction(a, false);
            engine.stepFrame(FIXED_DT);
        };
        tap(GameAction::SkipCutscene);

        // Chapter start auto-save
        SaveData disk;
        check(engine.saves().loadSlot(0, disk), "Chapter load must auto-save active slot");
        check(disk.chapterIndex == ch1Ptr->chapter().index && disk.difficulty == Difficulty::Ronin,
              "Initial chapter auto-save must record Ch1 index and Ronin");

        // Find first shrine prop and attune it
        Vec2 shrinePos{};
        bool foundShrine = false;
        for (const auto& prop : ch1Ptr->tileMap().props()) {
            if (prop.kind == "shrine") {
                shrinePos = prop.worldPos;
                foundShrine = true;
                break;
            }
        }
        check(foundShrine, "Ch1 must contain at least one shrine checkpoint");
        ch1Ptr->mutablePlayer().setPosition({shrinePos.x - 10.0f, shrinePos.y - 30.0f});
        engine.stepFrame(FIXED_DT);
        engine.stepFrame(FIXED_DT);
        check(engine.saves().loadSlot(0, disk) && !disk.activatedShrines.empty(),
              "Attuning a shrine must auto-save activatedShrines to disk");
        Vec2 expectedCheckpoint = {disk.checkpointX, disk.checkpointY};
        if (ch1Ptr->isGuidedPromptActive()) {
            tap(GameAction::OpenShop);
            tap(GameAction::Cancel);
        }

        // Enter boss arena, skip boss intro, damage Boss Goro
        ch1Ptr->mutablePlayer().setPosition({ch1Ptr->chapter().bossTriggerX + 16.0f, 210.0f});
        for (int i = 0; i < 4; ++i) engine.stepFrame(FIXED_DT);
        tap(GameAction::SkipCutscene);
        check(ch1Ptr->isBossTriggered(), "Ch1 boss arena must trigger");

        Boss* boss = nullptr;
        for (const auto& e : ch1Ptr->entities()) {
            if (e && e->isBoss()) { boss = dynamic_cast<Boss*>(e.get()); break; }
        }
        check(boss != nullptr, "Ch1 must spawn BossGoro");
        int roninBossMaxHp = boss->maxHp();
        WorldContext hurtCtx;
        hurtCtx.tileMap = const_cast<TileMap*>(&ch1Ptr->tileMap());
        hurtCtx.audio = &engine.audio();
        hurtCtx.resources = &engine.resources();
        boss->onHurt(60, 0.0f, {0.0f, 0.0f}, true, hurtCtx);
        check(boss->hp() == roninBossMaxHp - 60, "Boss must take damage before difficulty switch");

        // Open Pause -> DIFFICULTY (index 6) -> MenuUp to BEGINNER (index 0) -> Confirm
        tap(GameAction::Pause);
        for (int i = 0; i < 6; ++i) tap(GameAction::MenuDown);
        tap(GameAction::Confirm); // open Difficulty sub-screen (cursor starts at Ronin=1)
        tap(GameAction::MenuUp);  // select Beginner (0)
        tap(GameAction::Confirm); // apply Beginner & queue ResetToShrine (NO auto-save!)
        engine.stepFrame(FIXED_DT);
        engine.stepFrame(FIXED_DT);

        check(engine.progression().difficulty == Difficulty::Beginner &&
              engine.progression().lowestDifficultyPlayed == Difficulty::Beginner,
              "Switching difficulty must update in-memory difficulty & lowestDifficultyPlayed");
        check(!ch1Ptr->isBossTriggered(), "Difficulty switch must reset boss arena trigger state");
        check(std::abs(ch1Ptr->player().position().x - expectedCheckpoint.x) < 4.0f,
              "Difficulty switch must teleport player back to the last attuned shrine");

        Boss* resetBoss = nullptr;
        for (const auto& e : ch1Ptr->entities()) {
            if (e && e->isBoss()) { resetBoss = dynamic_cast<Boss*>(e.get()); break; }
        }
        check(resetBoss != nullptr && resetBoss->hp() == resetBoss->maxHp() &&
              resetBoss->maxHp() < roninBossMaxHp,
              "Difficulty switch must respawn boss at full HP with Beginner scaling");

        // Verify on-disk save STILL reads Ronin (no save written on difficulty switch!)
        check(engine.saves().loadSlot(0, disk) &&
              disk.difficulty == Difficulty::Ronin &&
              disk.lowestDifficultyPlayed == Difficulty::Ronin,
              "Switching difficulty must NOT write to disk until next auto-save event");

        // Trigger Shop purchase auto-save (give enough Ryo, learn Kunai, push ShopState, buy Kunai Pouch)
        engine.progression().ryo = 500;
        engine.progression().learnMove(CombatMoveBit::KunaiThrow);
        engine.scenes().pushState(std::make_unique<ShopState>());
        engine.scenes().applyPending(engine);
        for (int i = 0; i < 5; ++i) tap(GameAction::MenuDown); // item 5: Kunai Pouch
        tap(GameAction::Confirm);
        tap(GameAction::Cancel);
        engine.stepFrame(FIXED_DT);
        engine.stepFrame(FIXED_DT);
        check(engine.saves().loadSlot(0, disk) &&
              disk.difficulty == Difficulty::Beginner &&
              disk.lowestDifficultyPlayed == Difficulty::Beginner &&
              disk.progression.kunaiLevel == 1,
              "Shop purchase must trigger auto-save reflecting current difficulty & purchase");

        // Boss defeat auto-save + bossRyoMul scaling (Beginner 1.15x)
        int ryoBeforeBoss = engine.progression().ryo;
        const auto& goroSpec = getBossRewardSpec(EnemyArchetype::BossGoro);
        uint32_t goroMask = (1u << goroSpec.bitIndex);
        int expectedBossRyo = std::max(1, static_cast<int>(std::round(static_cast<float>(goroSpec.ryoReward) * 1.15f)));
        ch1Ptr->mutablePlayer().setPosition({ch1Ptr->chapter().bossTriggerX + 16.0f, 210.0f});
        for (int i = 0; i < 4; ++i) engine.stepFrame(FIXED_DT);
        tap(GameAction::SkipCutscene);
        Boss* goro = nullptr;
        for (const auto& e : ch1Ptr->entities()) {
            if (e && e->isBoss()) { goro = dynamic_cast<Boss*>(e.get()); break; }
        }
        check(goro != nullptr, "BossGoro must exist for defeat auto-save check");
        goro->onHurt(goro->maxHp() + 50, 0.0f, {0.0f, 0.0f}, true, hurtCtx);
        engine.stepFrame(FIXED_DT);
        engine.stepFrame(FIXED_DT);
        check((engine.progression().claimedBossMask & goroMask) != 0u,
              "Defeating BossGoro must mark boss claimed");
        check(engine.progression().ryo - ryoBeforeBoss == expectedBossRyo,
              "Boss bounty Ryo must scale by DifficultyConfig::bossRyoMul (1.15x on Beginner)");
        check(engine.saves().loadSlot(0, disk) &&
              (disk.progression.claimedBossMask & goroMask) != 0u &&
              disk.progression.ryo == engine.progression().ryo,
              "Boss defeat must auto-save claimed boss & scaled Ryo to disk");

        engine.shutdown();
        fs::remove_all(tmpDir, ec);
    }
}

static void testShrineForgeGatingAndPauseArmory() {
    std::cout << "Running testShrineForgeGatingAndPauseArmory...\n";

    // 1. Chapter-gated blade unlocks & save-compatibility
    {
        struct GateCase { int index; int reqChapter; const char* hint; };
        const GateCase cases[] = {
            {1, 3, "CLEAR CH. 1"},
            {2, 5, "CLEAR CH. 3"},
            {3, 7, "CLEAR CH. 5"},
            {4, 9, "CLEAR CH. 7"},
        };
        for (const auto& tc : cases) {
            PlayerProgression prog;
            prog.ryo = 1000;
            prog.highestChapterIndex = tc.reqChapter - 1;
            ForgeItemView locked = ShopState::resolveItem(tc.index, prog);
            check(!locked.unlocked && locked.name == "???" && locked.lockHint == tc.hint,
                  "Blade must stay locked with matching chapter hint before clearing target chapter");
            check(!ShopState::tryPurchaseOrEquip(tc.index, prog) && prog.ryo == 1000 &&
                      !prog.unlockedSwords[tc.index],
                  "tryPurchaseOrEquip must reject chapter-locked blade without spending Ryo");

            prog.highestChapterIndex = tc.reqChapter;
            ForgeItemView open = ShopState::resolveItem(tc.index, prog);
            check(open.unlocked && open.name != "???" && !open.owned,
                  "Blade must unlock once target chapter is cleared");
            check(ShopState::equipOwnedSword(tc.index, prog) == false,
                  "equipOwnedSword must refuse unbought blade");

            // Existing save already owning blade stays unlocked regardless of highestChapterIndex
            PlayerProgression legacy;
            legacy.highestChapterIndex = 0;
            legacy.unlockedSwords[tc.index] = true;
            ForgeItemView owned = ShopState::resolveItem(tc.index, legacy);
            check(owned.unlocked && owned.owned, "Pre-owned blade must remain unlocked and owned");
            check(ShopState::equipOwnedSword(tc.index, legacy) &&
                      legacy.equippedSword == static_cast<SwordId>(tc.index),
                  "equipOwnedSword must equip owned blade");
        }
    }

    // 2. Kunai Pouch, Focus Vessel & Supply Refill gating
    {
        PlayerProgression prog;
        prog.ryo = 500;
        ForgeItemView kunaiLocked = ShopState::resolveItem(5, prog);
        ForgeItemView focusLocked = ShopState::resolveItem(8, prog);
        ForgeItemView refillLocked = ShopState::resolveItem(9, prog);
        check(!kunaiLocked.unlocked && kunaiLocked.lockHint == "LEARN KUNAI",
              "Kunai Pouch must be locked until KunaiThrow is learned");
        check(!focusLocked.unlocked && focusLocked.lockHint == "AWAKEN FOCUS",
              "Focus Vessel must be locked until focusUnlocked is true");
        check(!refillLocked.unlocked && refillLocked.lockHint == "LEARN KUNAI OR FOCUS",
              "Supply Refill must be locked when neither Kunai nor Focus is unlocked");
        check(!ShopState::tryPurchaseOrEquip(5, prog) && !ShopState::tryPurchaseOrEquip(8, prog) &&
                  !ShopState::tryPurchaseOrEquip(9, prog) && prog.ryo == 500,
              "Locked upgrades and refill must reject purchases without spending Ryo");

        prog.learnMove(CombatMoveBit::KunaiThrow);
        check(ShopState::resolveItem(5, prog).unlocked, "Kunai Pouch must unlock with KunaiThrow");
        check(!ShopState::resolveItem(8, prog).unlocked, "Focus Vessel must stay locked without Focus");
        ForgeItemView refillKunai = ShopState::resolveItem(9, prog);
        check(refillKunai.unlocked && refillKunai.cardSublabel == "REFILL KUNAI",
              "Supply Refill must unlock for Kunai only with dynamic text");

        PlayerProgression focusOnly;
        focusOnly.focusUnlocked = true;
        check(!ShopState::resolveItem(5, focusOnly).unlocked, "Kunai Pouch must stay locked without Kunai");
        check(ShopState::resolveItem(8, focusOnly).unlocked, "Focus Vessel must unlock with Focus");
        ForgeItemView refillFocus = ShopState::resolveItem(9, focusOnly);
        check(refillFocus.unlocked && refillFocus.cardSublabel == "REFILL FOCUS",
              "Supply Refill must unlock for Focus only with dynamic text");

        prog.focusUnlocked = true;
        ForgeItemView refillBoth = ShopState::resolveItem(9, prog);
        check(refillBoth.unlocked && refillBoth.cardSublabel == "KUNAI & FOCUS",
              "Supply Refill must mention Kunai & Focus when both are unlocked");
    }

    // 3. PauseState index 1 opens inline Armory (equip-only, never buys)
    {
        Engine engine;
        check(engine.init("Kurokiri Pause Armory Test", 480, 270, true), "Init engine");
        engine.progression().ryo = 500;
        engine.progression().highestChapterIndex = 3; // Kurogane-Bane unlocked, unbought
        engine.progression().equippedSword = SwordId::Murasame;

        auto pausePtrOwner = std::make_unique<PauseState>();
        PauseState* pause = pausePtrOwner.get();
        engine.scenes().pushState(std::move(pausePtrOwner));
        engine.scenes().applyPending(engine);

        auto tap = [&](GameAction a) {
            engine.input().setVirtualAction(a, true);
            engine.stepFrame(FIXED_DT);
            engine.input().setVirtualAction(a, false);
            engine.stepFrame(FIXED_DT);
        };

        tap(GameAction::MenuDown); // index 1: ARMORY
        check(pause->selectedIndex() == 1, "MenuDown once must select ARMORY at index 1");
        tap(GameAction::Confirm);
        check(engine.scenes().depth() == 1 && pause->inArmory(),
              "Confirming ARMORY must open inline sub-screen without pushing ShopState");

        // Move to Kurogane-Bane (index 1, unlocked but unbought) -> Confirm must NOT purchase
        tap(GameAction::MenuDown);
        tap(GameAction::Confirm);
        check(!engine.progression().unlockedSwords[1] &&
                  engine.progression().ryo == 500 &&
                  engine.progression().equippedSword == SwordId::Murasame,
              "Pause Armory must refuse to purchase unbought blades even with sufficient Ryo");

        // Grant ownership -> Confirm must equip without spending Ryo & queue SyncProgression | AutoSave
        engine.progression().unlockedSwords[1] = true;
        (void)engine.scenes().consumePendingRestartFlags();
        tap(GameAction::Confirm);
        PendingRestartFlag flags = engine.scenes().consumePendingRestartFlags();
        check(engine.progression().equippedSword == SwordId::KuroganeBane &&
                  engine.progression().ryo == 500 &&
                  hasFlag(flags, PendingRestartFlag::SyncProgression) &&
                  hasFlag(flags, PendingRestartFlag::AutoSave),
              "Pause Armory must equip owned blade free of charge and queue SyncProgression | AutoSave");

        // Cancel returns to Pause main menu without popping PauseState
        tap(GameAction::Cancel);
        check(engine.scenes().depth() == 1 && !pause->inArmory(),
              "Cancel inside Armory must return to Pause main menu without popping PauseState");
    }
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    testCampaignDataAndCutsceneAssets();
    testTileMapCollisionsAndHazards();
    testCombatParryPostureExecutionAndReflection();
    testKunaiRiposteShopAndReactiveEnemyAI();
    testGuidedSlowMoPrologueAndTripleCombo();
    testTapParryFootSoldierAndElevatedRangedReach();
    testCutsceneDirectorTimelineAndSkip();
    testPauseMenuAudioAndVideoOptions();
    testEnemyBlockCounterAndRebalancedBossRewards();
    testGrowingCombatGuideAndLaterStageSlowMoLessons();
    testBossArenaSealAndSingleCheckpointSlowMo();
    testBossStaysScriptedBeforeCutsceneTrigger();
    testJsonUnicodeAndPlayerNameFlow();
    testArenaTeleportClampPhase2EmbersHazardAndParry();
    testRestartFlagsShopRefillShrineAndChapterSelect();
    testFontCh7GuidedHotkeysMouseBufferAndRain();
    testPagodaPlatformSpriteAndBossArenasHaveNoPlatforms();
    testSlowMoGatesMidSequenceLockAndAggroRanges();
    testFocusMeterHealSpotlightAndIaijutsu();
    testTutOutroFocusDialogueAndPostDodgeAutoTurn();
    testSaveSlotsAndDifficultyModes();
    testShrineForgeGatingAndPauseArmory();
    testEngineHeadlessCampaignBoot();
    std::cout << "\nALL KUROKIRI CORE & CAMPAIGN TESTS PASSED!\n";
    return 0;
}
