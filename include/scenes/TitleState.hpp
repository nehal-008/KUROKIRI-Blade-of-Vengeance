#pragma once

#include "core/SaveManager.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParallaxBackground.hpp"
#include "graphics/ParticleSystem.hpp"
#include "scenes/GameState.hpp"
#include "scenes/SettingsMenu.hpp"
#include <string>
#include <vector>

namespace kurokiri {

class TitleState : public GameState {
public:
    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

private:
    enum class SubScreen {
        Main,
        SlotSelect,
        NameEntry,
        DifficultySelect,
        ChapterSelect,
        Controls,
        AudioSettings
    };

    static constexpr std::size_t kMaxPlayerNameLen = 14;

    void refreshSlotSummaries(Engine& engine);

    SubScreen screen_ = SubScreen::Main;
    int mainIndex_ = 0;
    int slotIndex_ = 0;
    int deleteConfirmSlot_ = -1;
    int difficultyIndex_ = 1; // Defaults to Ronin
    int chapterIndex_ = 0;
    std::string draftName_;
    std::string pendingName_ = "Kenji";
    SaveSlotSummary slotSummaries_[SaveManager::kSlotCount]{};
    SettingsMenu settingsMenu_;

    ParallaxBackground bg_;
    Camera2D cam_;
    ParticleSystem particles_{500};
    TexturePtr kenjiTex_;
    float animTimer_ = 0.0f;

    std::vector<std::string> mainItems_ = {
        "PLAY / SAVE SLOTS",
        "CHAPTER SELECT",
        "COMBAT & PARRY GUIDE",
        "AUDIO & VIDEO",
        "QUIT"
    };
    std::vector<std::string> chapterLabels_ = {
        "0. Prologue: Night of Red Rain (Flashback)",
        "1. Training: Hermit Dojo (Combat Tutorial)",
        "2. Ch I: Rain-Soaked Back Alleys (Goro)",
        "3. Ch II: Kurokawa Canal Docks (Capt. Jin)",
        "4. Ch III: Lantern-Lit Market (Kagero)",
        "5. Ch IV: Bamboo Fog Ravine (Kuma Bo)",
        "6. Ch V: The Corrupted Dojo (Daichi)",
        "7. Ch VI: Outer Fortress Gate (Tetsuo)",
        "8. Ch VII: Tenshu Pagoda Ascent (Akane)",
        "9. Final Ch VIII: Inner Sanctum (Kurogane)"
    };
};

} // namespace kurokiri
