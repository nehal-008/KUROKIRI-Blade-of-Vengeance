# GEMINI.md — KUROKIRI: Blade of Vengeance

Context summary for future sessions. Keep edits minimal and avoid re-reading unrelated files.

## 1. Tech Stack & Build Commands
- **Language / Standard:** C++17 (`CMAKE_CXX_STANDARD 17`, extensions off, `-Wall -Wextra -Wpedantic`).
- **Build System:** CMake `>= 3.16`. Auto-detects Homebrew on macOS (`/opt/homebrew`, `/usr/local`).
- **Dependencies:** `SDL2`, `SDL2_image`, `SDL2_mixer`. Optional Python 3 for `tools/`.
- **Targets:** `kurokiri_core` (static lib), `kurokiri` (game), `kurokiri_tests` (CTest), `sync_game_assets` (copies `assets/` & `data/` into `build/`).
- **Commands (macOS/Linux):**
  - Configure & build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j`
  - Run: `./build/kurokiri` (or `./build/kurokiri --chapter data/chapters/<file>.json`)
  - Smoke test (90 headless frames): `./build/kurokiri --smoke-test`
  - Tests: `ctest --test-dir build --output-on-failure` or `./build/kurokiri_tests`
  - Regenerate campaign JSON: `python3 tools/build_campaign_data.py && cmake --build build`

## 2. Directory & File Map
Headers in `include/` and implementations in `src/` are mirrored 1:1 unless noted as header-only.

- `src/main.cpp` — Entry point; parses `--smoke-test` and `--chapter`, initializes `Engine`, pushes initial state (`TitleState`, `FlashbackState`, or `GameplayState`), runs main loop.

### `include/core/` & `src/core/`
- `Types.hpp` *(header-only)* — Global constants (`VIRTUAL_WIDTH`, `VIRTUAL_HEIGHT`, `TILE_SIZE`, `FIXED_DT`), math (`Vec2`, `Rect`, `Color`, easing), enums (`Direction`, `GameAction`, `SwordId`, `Difficulty`, `ChapterTheme`, `EnemyArchetype`, `CombatMoveBit`, `PortraitEmotion`), `SwordSpec`, `DifficultyConfig`, `PlayerProgression`, `BossRewardSpec`, `CampaignStats`.
- `Engine.{hpp,cpp}` — SDL2 lifecycle, fixed-step loop (`stepFrame`), `480×270` render target, nearest-neighbor presentation, fullscreen/resolution/integer-scaling/CRT scanlines, owns core managers & save/progression state.
- `InputManager.{hpp,cpp}` — Polls SDL keyboard/mouse events and maps them to `GameAction` pressed/held/released states.
- `ResourceManager.{hpp,cpp}` — Loads and caches `SDL_Texture*` assets by path with automatic cleanup.
- `AudioManager.{hpp,cpp}` — `SDL_mixer` wrapper for BGM playback, SFX channels, and Master/Music/SFX volume controls.
- `SaveManager.{hpp,cpp}` — Serializes/deserializes save slots (`PlayerProgression`, `CampaignStats`, chapter progress) to disk.
- `Json.{hpp,cpp}` — Lightweight custom JSON parser used by `ChapterData`, `CutsceneDirector`, and `SaveManager`.

### `include/graphics/` & `src/graphics/`
- `BitmapFont.{hpp,cpp}` — Renders bitmap text from `assets/fonts/pixel_font.png` with scaling, alignment, and shadow/color support.
- `Camera2D.{hpp,cpp}` — 2D camera tracking, world-bounds clamping, smooth lerp, screen shake, and focus overrides for cutscenes.
- `ParallaxBackground.{hpp,cpp}` — 3-layer scrolling background renderer (`sky`, `far`, `mid`) tied to `ChapterTheme`.
- `ParticleSystem.{hpp,cpp}` — Sparks, blood/slash bursts, rain, embers, dust, and floating combat effects.
- `SpriteAnimation.{hpp,cpp}` — Spritesheet frame slicing, timing, looping, and flip/tint rendering.
- `TileMap.{hpp,cpp}` — Loads chapter tile grids (`TILE_SIZE = 16`), handles solid/one-way platform collision checks, and draws tiles from `assets/tiles/tileset_master.png`.

### `include/combat/` & `src/combat/`
- `HitboxManager.{hpp,cpp}` — Manages active melee/attack hitboxes, owner tags, damage/posture values, and per-swing hit deduplication.
- `CombatSystem.{hpp,cpp}` — Resolves hitboxes & projectiles against entity hurtboxes; handles directional guard, perfect parry/riposte, posture breaks, hitstop, and executable-target detection.

### `include/entities/` & `src/entities/`
- `Entity.{hpp,cpp}` — Base class for actors (position, velocity, hurtbox, HP/posture, facing, physics integration, rendering hooks).
- `Player.{hpp,cpp}` — Kenji's state machine, movement, jump/drop-through, light/heavy/air-plunge combos, Iaijutsu dash-slash, kunai throw, guard/parry, dodge i-frames, heal gourd, and executions.
- `Enemy.{hpp,cpp}` — Standard enemy AI, patrol/chase/attack/block/stagger states, telegraph glints, posture recovery, and drop rewards.
- `EnemyArchetypes.{hpp,cpp}` — Stat tables, attack patterns, and sprite configs for the 5 regular enemy types and 9 boss archetypes.
- `Boss.{hpp,cpp}` — Multi-phase boss AI extending `Enemy` with unique attack patterns, unblockables, phase transitions, and arena locks.
- `NPC.{hpp,cpp}` — Non-hostile characters (e.g., Renjiro, shrines, story actors) with idle animations and interaction triggers.
- `Projectile.{hpp,cpp}` — Arrows, bullets, kunai, and sword shockwaves with velocity, collision, and parry/deflect flags.

### `include/cutscene/` & `src/cutscene/`
- `CutsceneAction.hpp` *(header-only)* — Action types/structs for scripted sequences (dialogue, portrait/emotion, camera pan, wait, move, SFX, BGM, fade).
- `CutsceneDirector.{hpp,cpp}` — Loads and steps through JSON scripts in `data/cutscenes/`, rendering dialogue boxes, portraits, and controlling actor/camera cues.

### `include/world/` & `src/world/`
- `ChapterData.{hpp,cpp}` — Parses chapter JSON (`data/chapters/*.json`) into tile layout, theme, BGM, spawn points, enemies, boss, shrines, checkpoints, and cutscene triggers.
- `WorldContext.hpp` *(header-only)* — Non-owning service-locator struct passed to entities/combat with subsystem pointers (`tileMap`, `particles`, `camera`, `audio`, `resources`, `hitboxes`, `input`, `player`, `progression`, `hitstopTimer`) and world callbacks (`spawnProjectile`, `triggerCutscene`, `onExecutionComplete`, `spawnFloatingText`, `onTutorialEvent`, `findRangedTarget`, `findEnemyBehind`).

### `include/scenes/` & `src/scenes/`
- `GameState.hpp` *(header-only)* — Abstract interface for stacked states (`onEnter`, `onExit`, `handleInput`, `update`, `render`).
- `SceneManager.{hpp,cpp}` — Stack-based state machine with deferred `PendingOp` transitions and `PendingRestartFlag` bitmask communication from overlays to `GameplayState`.
- `TitleState.{hpp,cpp}` — Title screen, save-slot selection, new-campaign setup (name/difficulty), and Audio/Video options.
- `GameplayState.{hpp,cpp}` — Main playable loop: owns `TileMap`, `Camera2D`, `ParallaxBackground`, `ParticleSystem`, `HitboxManager`, `CombatSystem`, `CutsceneDirector`, entities, projectiles, HUD, shrines, and boss arena logic.
- `FlashbackState.{hpp,cpp}` — Narrative prologue/flashback playable scene using younger Kenji rules.
- `PauseState.{hpp,cpp}` — Overlay pause menu with resume, controls guide, shop shortcut, Audio/Video settings, restart checkpoint/chapter, and quit to title.
- `ShopState.{hpp,cpp}` — Blacksmith overlay to buy/equip the 5 swords and purchase kunai, damage, posture, and gourd upgrades.
- `GameOverState.{hpp,cpp}` — Death overlay offering checkpoint respawn, chapter restart, or return to title.
- `VictoryState.{hpp,cpp}` — Chapter-clear / campaign-ending summary screen with stats, boss relics, and progression advance.
- `CombatGuide.{hpp,cpp}` — Expandable controls & move-list scroll overlay (`F1`).
- `SettingsMenu.{hpp,cpp}` — Reusable Audio (Master/Music/SFX) and Video (Fullscreen/Resolution/Integer Scaling/Scanlines) menu embedded in `TitleState` and `PauseState`.

### Data, Assets, Tests & Tools
- `data/chapters/` — 10 JSON stages (`prologue_flashback`, `tutorial_dojo`, `ch1_alleys`–`ch8_sanctum`).
- `data/cutscenes/` — JSON dialogue/event scripts triggered by chapters (intro, boss, phase2, outro, ending).
- `assets/audio/` — Synthesized WAV music (`bgm_*.wav`) and sound effects (`sfx_*.wav`).
- `assets/backgrounds/` — 3-layer parallax PNG sets (`bg_<theme>_{sky,far,mid}.png`) for each chapter theme.
- `assets/fonts/` — `pixel_font.png` bitmap font sheet.
- `assets/sprites/` — Character sheets (`player_samurai`, `young_kenji`, `npc_renjiro`, `enemy_*`, `boss_*`), `portraits.png`, and `effects_projectiles.png`.
- `assets/tiles/` — `tileset_master.png` shared tile atlas.
- `tests/test_main.cpp` — Automated CTest suite (`kurokiri_tests`) covering core systems and campaign data loading.
- `tools/` — Python 3 generators: `build_campaign_data.py` (chapters/cutscenes JSON), `gen_audio.py` (WAVs), `gen_sprites.py` (sprites/portraits), `gen_world_art.py` (tiles/backgrounds), `generate_assets.py` (orchestrator), `pixel_core.py` (shared pixel helpers).

## 3. Core Architecture & Conventions
- **Loop:** `Engine::run` ticks at fixed `FIXED_DT = 1/60s` (`stepFrame`), renders to a `480×270` (`VIRTUAL_WIDTH × VIRTUAL_HEIGHT`) `SDL_Texture`, then blits nearest-neighbor to window (optional integer scaling & CRT scanlines).
- **State Management:** `SceneManager` manages a stack of `std::unique_ptr<GameState>` with deferred `PendingOp` transitions (`Push`/`Pop`/`ReplaceTop`/`ClearAllAndSet`). Overlays (`Pause`, `Shop`, `GameOver`) communicate back to `GameplayState` via `PendingRestartFlag` bitmasks.
- **Physics / Collision / Combat:** Tile-based `TileMap` (`TILE_SIZE = 16`). `CombatSystem::resolve()` checks `HitboxManager` boxes and `Projectile`s against `Entity` hurtboxes, handling guard, perfect parry/riposte, posture breaks, hitstop (`WorldContext::requestHitstop`), and executions.
- **Input:** `InputManager` abstracts keyboard/mouse into `GameAction` enum values.
- **Conventions:** Namespace `kurokiri`. Smart pointers (`std::unique_ptr`) for owned states/entities, non-owning raw pointers in `WorldContext`. PascalCase types, camelCase methods/locals, trailing `_` on private members.

## 4. Key Data Structures & Interfaces
- `Types.hpp`: `Vec2`, `Rect`, `Color`, `Direction`, `GameAction`, `SwordId`/`SwordSpec` (5 swords), `Difficulty`/`DifficultyConfig` (`Beginner`, `Ronin`, `Impossible`), `PlayerProgression`, `BossRewardSpec`, `EnemyArchetype` (5 enemies + 9 bosses), `ChapterTheme`, `CampaignStats`.
- `WorldContext`: Bundles subsystem pointers (`tileMap`, `particles`, `camera`, `audio`, `resources`, `hitboxes`, `input`, `player`, `progression`, `hitstopTimer`) and callbacks (`spawnProjectile`, `triggerCutscene`, `onExecutionComplete`, `spawnFloatingText`, `onTutorialEvent`, `findRangedTarget`, `findEnemyBehind`).

## 5. Current Milestone & Next Steps
- **Working:** Full 10-stage campaign, 9 bosses, cutscenes, shop & 5 swords with upgrades, parry/posture/execution combat, save slots, Audio/Video settings in Title & Pause menus, headless smoke test, and `kurokiri_tests`.
- **Gotchas:** Always rebuild (`cmake --build build`) after editing `assets/` or `data/` so `sync_game_assets` updates `build/`. Keep `assets/` and `data/` next to the binary. Do not bypass `SceneManager::applyPending` deferred state ops.
- **Next Steps:** Verify/refine gameplay, balance, or new features as requested by the user.

## 6. Agent Rules
- Keep edits minimal and scoped strictly to the task.
- Only read `@`-mentioned files or files directly required for the current change—do not scan the entire codebase.
- Avoid rewriting unrelated systems, formatting untouched code, or breaking `kurokiri_tests` / `--smoke-test`.
