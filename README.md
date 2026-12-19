# KUROKIRI: Blade of Vengeance

A full-scale, multi-chapter 2D retro pixel-art samurai action game built in **modern C++17**, **SDL2** (`SDL2`, `SDL2_image`, `SDL2_mixer`), and **CMake**.

## Features

- **10-Stage Sequential Campaign:** Playable **Flashback Prologue**, an **Interactive 6-Trial Combat Tutorial Dojo**, and **8 Escalating Japanese Districts**:
  0. **Prologue (Flashback):** *Night of Red Rain* — Takeda Estate (basic movement & slash)
  1. **Combat Tutorial Dojo:** *Hermit Mountain Dojo* — 6 guided trials (Combos, Guard-Break/Plunge, Parry/Riposte/Execute, Kunai, Iaijutsu/Dodge, Shrine & Blacksmith) culminating in **Hermit Tatsuya**
  2. **Chapter I:** *Rain-Soaked Back Alleys* — Foot Soldiers & Parry Fundamentals — Boss: **Goro "The Iron Hook" Sato**
  3. **Chapter II:** *Kurokawa Canal Docks* — Yumi Archers, Vertical Piers & Arrow Deflection — Boss: **Captain Jin**
  4. **Chapter III:** *Lantern-Lit Market Streets* — Dual-Blade Assassins & Matchlock Gunners — Boss: **Kagero "Mist-Fang" Hayate**
  5. **Chapter IV:** *Bamboo Fog Ravine* — Armored Brutes & Red Unblockables — Boss: **Kuma Bo**
  6. **Chapter V:** *The Corrupted Dojo* — Combined Indoor Squads — Boss: **Sensei Daichi**
  7. **Chapter VI:** *Outer Fortress Siege Gate* — Spike/Fire Gauntlets & Crossfire — Boss: **Tetsuo Oda**
  8. **Chapter VII:** *Tenshu Pagoda Ascent* — Elite Storm Ramparts — Boss: **Lady Akane**
  9. **Chapter VIII (Finale):** *The Inner Sanctum* — Royal Guard & 3-Phase Final Showdown: **Lord Kurogane**
- **Frame-Tight Samurai Combat (`CombatSystem` & `HitboxManager`):**
  - 3-hit light katana combo with input buffering, heavy guard-breaking overhead slash, **Air Plunge Slam** (jump + heavy), **Flash Riposte** (counter-slash right after a Perfect Parry), and **Iaijutsu** quick-draw dash-slash with ghost afterimages.
  - **Long-Range Kunai (`Q` / `U` / Middle Mouse):** Interrupts enemy windups at range, keeps enemy posture from regenerating, picks off rooftop archers/gunners, and chains into a forward Chase Slice (`Light Attack`).
  - **Perfect Parry & Posture System:** Tap Block on an enemy's **Gold Glint** windup to deflect damage, drain attacker posture with sparks, hitstop, and metallic clang SFX, and open staggered enemies to lethal **Execution Finishers**.
  - **Reactive Enemy & Boss AI:** Syndicate soldiers and bosses feature multi-hit combos, tactical gunners with evasive hops, dual-blade kunai/blink assassins, and anti-spam guard counters—forcing players to mix parries, heavy guard-breaks, kunai interrupts, and dodges.
  - **Blacksmith Shop & 5 Katanas (`B` / `T` at Shrines or Pause Menu):** Earn **Ryo** from kills, parries, and executions to forge & equip 5 distinct katanas (*Murasame*, *Kurogane-Bane*, *Hayabusa*, *Kitsune-Bi*, *Tengu-Kiri*) plus Kunai Pouches, Whetstone Tempters, Posture Charms, and Spirit Gourds.
- **Data-Driven Cinematic `CutsceneDirector`:**
  - Smooth animated widescreen letterboxing, scripted camera pans & zooms, trauma screen shakes, animated pixel-art portraits with multiple emotions and typewriter voice blips, dynamic weather/lightning shifts, and seamless transitions directly into combat.
- **Custom Retro Assets & Audio (`assets/` & `tools/`):**
  - Crisp `480x270` internal pixel-art virtual resolution scaled cleanly with nearest-neighbor filtering (`SDL_HINT_RENDER_SCALE_QUALITY = "0"`).
  - Synthesized Japanese In-sen pentatonic BGM loops (`bgm_*.wav`) and combat/ambient SFX (`sfx_*.wav`).

## Build & Run

### Prerequisites
- C++17 compiler (`clang++` or `g++`)
- `cmake` (>= 3.16)
- `SDL2`, `SDL2_image`, `SDL2_mixer` (automatically detected in `/opt/homebrew` on macOS)

### Build Commands
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Run the Game
```bash
./build/kurokiri
```
You can also jump directly to a specific chapter via CLI:
```bash
./build/kurokiri --chapter data/chapters/ch3_dojo.json
```

### Run Automated Test Suite
```bash
ctest --test-dir build --output-on-failure
```

## Controls

| Action | Keys |
| :--- | :--- |
| **Move** | `A` / `D` or `Left` / `Right` |
| **Jump / Drop Through Platform** | `W` / `Up` / `Space` (`S`/`Down` + `Space` to drop) |
| **Light Combo / Flash Riposte** | `J` / `Z` / `Left Mouse` *(Press right after Parry for Riposte)* |
| **Heavy Guard-Break / Air Plunge** | `K` / `X` *(In air = Plunge Slam)* |
| **Long-Range Kunai** | `Q` / `U` / `Middle Mouse` *(Interrupts windups)* |
| **Iaijutsu Quick-Draw Dash** | `E` / `I` |
| **Guard / Perfect Parry** | `L` / `C` / `Right Mouse` *(Tap on Gold Glint)* |
| **Dodge Dash (i-frames)** | `Shift` / `V` |
| **Execute Staggered Enemy** | `F` (or `J` when close) |
| **Spirit Heal Gourd** | `H` / `R` |
| **Blacksmith Shop & Armory** | `B` / `T` *(At Shrines or via Pause Menu)* |
| **Advance / Skip Cutscene** | `Space`/`Enter`/`J` to advance, `Tab` to skip |
| **Pause / Controls Help / Fullscreen** | `Esc` / `F1` / `F11` |
