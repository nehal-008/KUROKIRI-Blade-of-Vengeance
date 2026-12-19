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
#include <filesystem>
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

    // Verify Interactive Tutorial Dojo has 3 core Training Dolls + Master Tatsuya (and no dolls in later chapters)
    ChapterData tut;
    check(ChapterData::loadFromFile("data/chapters/tutorial_dojo.json", tut), "Load tutorial_dojo.json");
    check(tut.isTutorial && tut.spawns.size() == 4 && tut.tutorials.empty(),
          "Tutorial Dojo must contain 3 core Training Dolls + Hermit Tatsuya without top text boxes");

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
    // Purchase & equip Tengu-Kiri (index 4, cost 320) + Kunai Pouch (index 5, cost 75)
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

    // 2. Tengu-Kiri Iaijutsu emits shockwave projectile!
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
    engine.input().setVirtualAction(GameAction::MoveRight, true);
    for (int i = 0; i < 420 && !dojoPtr->isGuidedPromptActive(); ++i) {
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

    // Walk/move onto Dojo shrine (col 100 -> x = 1608)
    dojoPtr->mutablePlayer().setPosition({1600.0f, 210.0f});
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
    testEngineHeadlessCampaignBoot();
    std::cout << "\nALL KUROKIRI CORE & CAMPAIGN TESTS PASSED!\n";
    return 0;
}
