# KUROKIRI: Blade of Vengeance

A 2D retro pixel-art samurai action game built with **C++17**, **SDL2** (`SDL2`, `SDL2_image`, `SDL2_mixer`), and **CMake**.

## Overview

- **Campaign:** 10 sequential stages (prologue, training dojo, and 8 combat chapters) with boss fights and data-driven cutscenes.
- **Combat:** Light/heavy combos, air plunge, *Iaijutsu* dash-slash, aimed kunai, directional guard, perfect parry/riposte, posture breaks, executions, and blocking/countering enemies.
- **Progression & Options:** Blacksmith shop (`Murasame`, `Kurogane-Bane`, `Hayabusa`, `Kitsune-Bi`, `Tengu-Kiri` + upgrades), boss victory rewards, expanding combat scroll (`F1`), and live Audio & Video options inside both the Title and Pause menus.
- **Presentation:** `480×270` internal pixel-art resolution with nearest-neighbor scaling, optional integer scaling, optional CRT scanlines, and synthesized WAV music/SFX bundled in `assets/`.

---

## Prebuilt Downloads

Prebuilt executables for **Windows (`.exe`)**, **macOS**, and **Linux** are built automatically by GitHub Actions (`.github/workflows/release.yml`) whenever a version tag (`v*`) is pushed, and attached to the [GitHub Releases](https://github.com/nehal-008/KUROKIRI-Blade-of-Vengeance/releases) page.

- **Windows:** Extract `kurokiri-windows-x64.zip` and double-click `kurokiri.exe` *(keep `assets/`, `data/`, and all `.dll` files alongside it; if SmartScreen warns, choose **More info → Run anyway**)*.
- **macOS:** Extract `kurokiri-macos-arm64.zip` and run `./kurokiri` *(if Gatekeeper blocks the unsigned binary, run `xattr -dr com.apple.quarantine .` inside the extracted folder)*.
- **Linux:** Extract `kurokiri-linux-x64.tar.gz` and run `./kurokiri` *(install SDL2 runtime packages if missing — see `RUN.txt`)*.

You can also trigger a manual build anytime under **Actions → Build & Release → Run workflow** to download test artifacts without creating a release tag.

---

## Prerequisites

All platforms require:

- **Git** (to clone the repository)
- **C++17 compiler** (`clang++`, `g++`, or MSVC 2019+)
- **CMake** `>= 3.16`
- **SDL2**, **SDL2_image**, and **SDL2_mixer** development libraries
- **Python 3** *(optional — only needed if regenerating campaign/cutscene data in `tools/`)*

---

## Clone the Repository

```bash
git clone https://github.com/nehal-008/KUROKIRI-Blade-of-Vengeance.git
cd KUROKIRI-Blade-of-Vengeance
```

---

## Build & Run by Platform

`CMakeLists.txt` automatically copies `assets/` and `data/` into your build directory via the `sync_game_assets` target, so the executable runs directly from the build folder with no manual asset copying.

### macOS (Apple Silicon & Intel)

1. Install Xcode Command Line Tools and dependencies with [Homebrew](https://brew.sh):
   ```bash
   xcode-select --install
   brew install cmake sdl2 sdl2_image sdl2_mixer
   ```
2. Configure and build (`CMakeLists.txt` detects `/opt/homebrew` and `/usr/local` automatically):
   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build -j
   ```
3. Run:
   ```bash
   ./build/kurokiri
   ```

---

### Linux

#### 1. Install Dependencies

- **Ubuntu / Debian:**
  ```bash
  sudo apt update
  sudo apt install build-essential cmake libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev
  ```
- **Fedora:**
  ```bash
  sudo dnf install gcc-c++ cmake SDL2-devel SDL2_image-devel SDL2_mixer-devel
  ```
- **Arch Linux:**
  ```bash
  sudo pacman -S base-devel cmake sdl2 sdl2_image sdl2_mixer
  ```

#### 2. Configure, Build & Run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/kurokiri
```

---

### Windows

#### Option A: MSYS2 (UCRT64) — Recommended

1. Install [MSYS2](https://www.msys2.org/) and open the **MSYS2 UCRT64** shell.
2. Install the toolchain and SDL2 libraries:
   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
     mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-sdl2-image mingw-w64-ucrt-x86_64-sdl2-mixer
   ```
3. Configure, build, and run:
   ```bash
   cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/kurokiri.exe
   ```

#### Option B: Visual Studio + vcpkg

1. Install **Visual Studio 2022** (with *Desktop development with C++* and CMake tools) and [vcpkg](https://github.com/microsoft/vcpkg).
2. Install SDL2 dependencies via vcpkg:
   ```powershell
   vcpkg install sdl2:x64-windows sdl2-image:x64-windows sdl2-mixer:x64-windows
   ```
3. Configure, build, and run (replace `<path-to-vcpkg>` with your vcpkg directory):
   ```powershell
   cmake -B build -DCMAKE_TOOLCHAIN_FILE=<path-to-vcpkg>\scripts\buildsystems\vcpkg.cmake
   cmake --build build --config Release
   .\build\Release\kurokiri.exe
   ```
   *(If launching `kurokiri.exe` outside the build folder, keep the copied `assets/` and `data/` folders alongside the executable—and SDL2 `.dll` files if not on `PATH`.)*

---

## Command-Line Options

Jump directly to a specific stage:

```bash
./build/kurokiri --chapter data/chapters/ch1_alleys.json
```

Available chapter files in `data/chapters/`:

- `prologue_flashback.json`
- `tutorial_dojo.json`
- `ch1_alleys.json`, `ch2_docks.json`, `ch3_market.json`, `ch4_ravine.json`
- `ch5_dojo.json`, `ch6_fortress.json`, `ch7_pagoda.json`, `ch8_sanctum.json`

Run a quick headless smoke test (90 frames, no window/audio required):

```bash
./build/kurokiri --smoke-test
./build/kurokiri --smoke-test --chapter data/chapters/ch1_alleys.json
```

---

## Running Tests

```bash
ctest --test-dir build --output-on-failure
```

You can also invoke the test binary directly:

```bash
./build/kurokiri_tests
```

*(On Windows with Visual Studio multi-config builds, pass `-C Release` to `ctest`.)*

---

## Controls

| Action | Keys |
| :--- | :--- |
| **Move** | `A` / `D` or `Left` / `Right` |
| **Jump / Drop Through Platform** | `W` / `Up` / `Space` (`S`/`Down` + `Space` to drop) |
| **Light Combo / Flash Riposte** | `J` / `Z` / `Left Mouse` |
| **Heavy Guard-Break / Air Plunge** | `K` / `X` *(In air = Plunge)* |
| **Long-Range Kunai** | `Q` / `U` / `Middle Mouse` |
| **Iaijutsu Quick-Draw Dash** | `E` / `I` |
| **Guard / Perfect Parry** | `L` / `C` / `Right Mouse` |
| **Dodge Dash (i-frames)** | `Shift` / `V` |
| **Execute Staggered Enemy** | `F` *(or `J` when close)* |
| **Spirit Heal Gourd** | `H` / `R` |
| **Blacksmith Shop & Armory** | `B` / `T` *(at Shrines or via Pause menu)* |
| **Advance / Skip Cutscene** | `Space` / `Enter` / `J` to advance, `Tab` to skip |
| **Pause / Controls Scroll / Fullscreen** | `Esc` / `F1` / `F11` |

Audio (`Master`, `Music`, `SFX`) and Video (`Fullscreen`, `Window Size`, `Pixel Scaling`, `CRT Scanlines`) options are available from both **Title → Audio & Video** and **Pause → Audio & Video**.

---

## Troubleshooting

- **CMake cannot find `SDL2`, `SDL2_image`, or `SDL2_mixer`:**
  - Verify the development packages (e.g., `*-dev` / `*-devel` / vcpkg ports) are installed—not just runtime libraries.
  - On macOS with a custom Homebrew prefix, pass `-DCMAKE_PREFIX_PATH=$(brew --prefix)`.
- **No sound or running in a headless/WSL/CI environment:**
  - Use `--smoke-test` when no display or audio device is attached. On Linux without audio, ensure PulseAudio/PipeWire or ALSA is available.
- **Missing assets or chapter files:**
  - Run the binary from the repository root or build directory where `assets/` and `data/` were synced by CMake. Re-run `cmake --build build` if you edited files under `assets/` or `data/`.
- **Regenerating campaign JSON data *(optional)*:**
  ```bash
  python3 tools/build_campaign_data.py
  cmake --build build
  ```

---

## Project Layout

```text
assets/     Sprites, backgrounds, tilesets, fonts, and WAV audio
data/       Chapter and cutscene JSON scripts
include/    C++17 headers (core, graphics, combat, entities, cutscene, world, scenes)
src/        C++17 implementation files
tests/      Automated core and campaign tests (kurokiri_tests)
tools/      Python asset and campaign data generator scripts
CMakeLists.txt
```
