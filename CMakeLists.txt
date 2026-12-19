cmake_minimum_required(VERSION 3.16)
project(KurokiriSamurai VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Help CMake locate Homebrew packages on Apple Silicon / Intel macOS automatically
if(APPLE)
    if(EXISTS "/opt/homebrew")
        list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew")
    elseif(EXISTS "/usr/local")
        list(APPEND CMAKE_PREFIX_PATH "/usr/local")
    endif()
endif()

find_package(SDL2 REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(SDL2_mixer REQUIRED)

# Compiler warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Core game library (shared between main executable and unit/integration tests)
set(GAME_SOURCES
    src/core/Json.cpp
    src/core/InputManager.cpp
    src/core/ResourceManager.cpp
    src/core/AudioManager.cpp
    src/core/SaveManager.cpp
    src/core/Engine.cpp

    src/graphics/BitmapFont.cpp
    src/graphics/Camera2D.cpp
    src/graphics/SpriteAnimation.cpp
    src/graphics/ParticleSystem.cpp
    src/graphics/ParallaxBackground.cpp
    src/graphics/TileMap.cpp

    src/combat/HitboxManager.cpp
    src/combat/CombatSystem.cpp

    src/entities/Entity.cpp
    src/entities/Projectile.cpp
    src/entities/Player.cpp
    src/entities/Enemy.cpp
    src/entities/EnemyArchetypes.cpp
    src/entities/Boss.cpp
    src/entities/NPC.cpp

    src/cutscene/CutsceneDirector.cpp

    src/world/ChapterData.cpp

    src/scenes/SceneManager.cpp
    src/scenes/CombatGuide.cpp
    src/scenes/SettingsMenu.cpp
    src/scenes/TitleState.cpp
    src/scenes/GameplayState.cpp
    src/scenes/FlashbackState.cpp
    src/scenes/PauseState.cpp
    src/scenes/ShopState.cpp
    src/scenes/GameOverState.cpp
    src/scenes/VictoryState.cpp
)

add_library(kurokiri_core STATIC ${GAME_SOURCES})
target_include_directories(kurokiri_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(kurokiri_core PUBLIC
    SDL2::SDL2
    SDL2_image::SDL2_image
    SDL2_mixer::SDL2_mixer
)

add_custom_target(sync_game_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets ${CMAKE_CURRENT_BINARY_DIR}/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/data ${CMAKE_CURRENT_BINARY_DIR}/data
    COMMENT "Syncing assets and campaign data to build directory"
)

add_executable(kurokiri src/main.cpp)
if(TARGET SDL2::SDL2main)
    target_link_libraries(kurokiri PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(kurokiri PRIVATE kurokiri_core)
add_dependencies(kurokiri sync_game_assets)

# Testing target
enable_testing()
add_executable(kurokiri_tests
    tests/test_main.cpp
)
if(TARGET SDL2::SDL2main)
    target_link_libraries(kurokiri_tests PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(kurokiri_tests PRIVATE kurokiri_core)
add_dependencies(kurokiri_tests sync_game_assets)
add_test(NAME KurokiriCoreTests COMMAND kurokiri_tests)
