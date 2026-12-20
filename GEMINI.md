# GEMINI.md — KUROKIRI: Blade of Vengeance

Compact repo index for future sessions. Scan this first, then read only the files needed for the task.

## Build & Run
- C++17, CMake `>= 3.16`, `SDL2`, `SDL2_image`, `SDL2_mixer` (`-Wall -Wextra -Wpedantic`). Homebrew auto-detected on macOS.
- Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j`
- Run: `./build/kurokiri` | `--chapter data/chapters/<file>.json` | `--smoke-test` (90 headless frames)
- Tests: `ctest --test-dir build --output-on-failure` (or `./build/kurokiri_tests`)
- Regen campaign JSON: `python3 tools/build_campaign_data.py && cmake --build build`
- Regen shop/armory UI art: `python3 tools/gen_shop_art.py && cmake --build build` (also run by `tools/generate_assets.py`)

## File Map
Headers (`include/`) and sources (`src/`) are mirrored 1:1 unless noted.
- `src/main.cpp` — CLI flags, `Engine` init, initial state push (`Title`/`Flashback`/`Gameplay`).
- **core/**
  - `Types.hpp` *(h)* — Virtual res/tile/dt constants, math (`Vec2`, `Rect`, `Color`, easing), `SwordSpec`, `DifficultyConfig`, `PlayerProgression`, `BossRewardSpec`, `CampaignStats`, core enums.
  - `Engine` — SDL2 loop (`480×270` target, fixed `1/60s` `stepFrame`), nearest-neighbor blit, display options, owns managers & save state.
  - `InputManager` — SDL events → `GameAction` pressed/held/released.
  - `ResourceManager` — Cached `SDL_Texture*` loader.
  - `AudioManager` — `SDL_mixer` BGM/SFX & volume controls.
  - `SaveManager` — Save-slot persistence.
  - `Json` — Custom JSON parser.
- **graphics/**
  - `BitmapFont` — `pixel_font.png` text renderer.
  - `Camera2D` — Tracking, clamping, lerp, shake, cutscene focus.
  - `ParallaxBackground` — 3-layer scrolling BG per `ChapterTheme`.
  - `ParticleSystem` — Sparks, slashes, rain, embers, dust.
  - `SpriteAnimation` — Sheet slicing, timing, flip/tint.
  - `TileMap` — `16px` tile grid, solid/one-way collision, tile rendering.
- **combat/**
  - `HitboxManager` — Active attack boxes & per-swing hit dedup.
  - `CombatSystem` — Hitbox/projectile resolution, guard, parry/riposte, posture break, hitstop, execution check.
- **entities/**
  - `Entity` — Base actor (physics, hurtbox, HP/posture, facing).
  - `Player` — Kenji movement, combos, plunge, Iaijutsu, kunai, guard/parry, dodge, heal, execute.
  - `Enemy` — Standard enemy AI, glints, block/stagger, drops.
  - `EnemyArchetypes` — Stats/patterns for 5 enemies & 9 bosses.
  - `Boss` — Multi-phase boss AI, unblockables, arena locks.
  - `NPC` — Friendly actors, shrines, interaction triggers.
  - `Projectile` — Arrows, bullets, kunai, shockwaves, deflect flags.
- **cutscene/**
  - `CutsceneAction.hpp` *(h)* — Script action structs (dialogue, camera, move, audio, fade).
  - `CutsceneDirector` — Plays `data/cutscenes/*.json`, portraits & dialogue UI.
- **world/**
  - `ChapterData` — Parses `data/chapters/*.json` (tiles, spawns, boss, shrines, triggers).
  - `WorldContext.hpp` *(h)* — Non-owning subsystem pointers + world callbacks passed to entities/combat.
- **scenes/**
  - `GameState.hpp` *(h)* — Abstract state interface.
  - `SceneManager` — Deferred state stack (`PendingOp`) + `PendingRestartFlag` bitmask.
  - `TitleState` — Title, save slots, new campaign, settings.
  - `GameplayState` — Main level loop, entities, HUD, shrines, boss arena.
  - `FlashbackState` — Prologue playable sequence (young Kenji).
  - `PauseState` — Resume, Armory (equip-only blade sub-screen), guide, settings, difficulty, restart, quit.
  - `ShopState` — Shrine Forge: chapter-gated blades, progression-gated upgrades (Kunai/Whetstone/Posture/Focus), supply refill, shared blade card/detail helpers.
  - `GameOverState` — Checkpoint respawn, restart, title.
  - `VictoryState` — Clear/ending stats, relics, progression advance.
  - `CombatGuide` — `F1` controls & move-list scroll.
  - `SettingsMenu` — Shared Audio/Video options (used by Title & Pause).
- **data/** — `chapters/` (10 stages: `prologue_flashback`, `tutorial_dojo`, `ch1`–`ch8`), `cutscenes/` (JSON scripts).
- **assets/** — `audio/` (WAVs), `backgrounds/`, `fonts/pixel_font.png`, `sprites/` (incl. `swords_ui.png` `80×100` & `shop_icons.png` `144×24`), `tiles/tileset_master.png`.
- **tests/** — `test_main.cpp` (`kurokiri_tests`).
- **tools/** — Python 3 generators (`build_campaign_data.py`, `gen_audio.py`, `gen_shop_art.py` [UI swords `80×20` ×5 & icons `24×24` ×6: Kunai/Whetstone/Charm/Focus/Refill/Anvil], `gen_sprites.py`, `gen_world_art.py`, `generate_assets.py`, `pixel_core.py`).

## Common Edit Paths
- **Combat feel / parry / posture / hitstop:** `CombatSystem` + `HitboxManager` + `Player`
- **Enemy or boss balance / moves:** `EnemyArchetypes` + `Enemy` or `Boss`
- **Swords / upgrades / economy:** `Types.hpp` + `ShopState` + `Player` (+ `tools/gen_shop_art.py` for new blade/icon art)
- **Stage layout / spawns / dialogue:** `tools/build_campaign_data.py` (then rebuild) + `ChapterData` / `CutsceneDirector`
- **Menus / HUD / settings:** `GameplayState` (HUD), `SettingsMenu`, or the specific `*State`

## Conventions & Gotchas
- Namespace `kurokiri`; `std::unique_ptr` for owned states/entities, raw non-owning pointers in `WorldContext`; `PascalCase` types, `camelCase` methods, trailing `_` on private members.
- Never bypass `SceneManager::applyPending` deferred state transitions.
- Rebuild (`cmake --build build`) after editing `assets/` or `data/` so `sync_game_assets` updates `build/`.

## Rules
- If you add, remove, or rename a file or change a core workflow, update `GEMINI.md` in the same turn.
- Keep edits minimal and scoped; don't scan the whole repo.
- Read `.hpp` and grep target symbols before opening large `.cpp` files (`GameplayState`, `Player`, `Boss`, `EnemyArchetypes`).
- Treat `data/` JSON as generated by `tools/build_campaign_data.py`—avoid reading raw tile grids in `data/chapters/*.json` unless debugging a parse issue.
- Don't break `kurokiri_tests` or `--smoke-test`.
- Edit the code only—don't run build or tests unless specified to test/add tests, I'll verify locally.