#pragma once

#include "combat/CombatSystem.hpp"
#include "combat/HitboxManager.hpp"
#include "core/SaveManager.hpp"
#include "cutscene/CutsceneDirector.hpp"
#include "entities/Boss.hpp"
#include "entities/Entity.hpp"
#include "entities/Player.hpp"
#include "entities/Projectile.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParallaxBackground.hpp"
#include "graphics/ParticleSystem.hpp"
#include "graphics/TileMap.hpp"
#include "scenes/GameState.hpp"
#include "world/ChapterData.hpp"
#include "world/WorldContext.hpp"
#include <memory>
#include <string>
#include <vector>

namespace kurokiri {

class GameplayState : public GameState {
public:
    explicit GameplayState(std::string chapterPath);
    void applyLoadedSave(const SaveData& data);
    void autoSave(Engine& engine);

    void onEnter(Engine& engine) override;
    void onExit(Engine& engine) override;
    void handleInput(Engine& engine) override;
    void update(Engine& engine, float dt) override;
    void render(Engine& engine, SDL_Renderer* renderer) override;

    const ChapterData& chapter() const { return chapter_; }
    const Player& player() const { return player_; }
    CutsceneDirector& director() { return director_; }
    bool isGuidedPromptActive() const { return guidedPrompt_.active; }
    GameAction guidedRequiredAction() const { return guidedPrompt_.requiredAction; }
    int guidedComboStep() const { return comboStep_; }
    int guidedGuardStep() const { return guardStep_; }
    int guidedParryStep() const { return parryStep_; }
    int guidedDodgeStep() const { return dodgeStep_; }
    float currentTimeScale() const { return timeScale_; }
    bool isBossTriggered() const { return bossTriggered_; }
    const std::vector<std::unique_ptr<Entity>>& entities() const { return entities_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    const TileMap& tileMap() const { return tileMap_; }
    bool isControlsOverlayVisible() const { return showControlsOverlay_; }
    float checkpointBannerTimer() const { return checkpointBannerTimer_; }
    bool isHealTipActive() const { return healTipTimer_ > 0.0f; }
    std::size_t tutorialCount() const { return tutorialProgress_.size(); }
    int tutorialProgressCount(std::size_t idx) const {
        return idx < tutorialProgress_.size() ? tutorialProgress_[idx].count : 0;
    }
    bool isTutorialCompleted(std::size_t idx) const {
        return idx < tutorialProgress_.size() && tutorialProgress_[idx].completed;
    }
    std::vector<Projectile>& mutableProjectiles() { return projectiles_; }
    std::vector<std::unique_ptr<Entity>>& mutableEntities() { return entities_; }
    Player& mutablePlayer() { return player_; }

protected:
    virtual void onChapterLoaded(Engine& engine);
    virtual void onBossArenaReached(Engine& engine);
    virtual void renderPostWorldOverlay(Engine& engine, SDL_Renderer* renderer);

    void loadChapter(Engine& engine);
    void respawnAtCheckpoint(Engine& engine, bool forceReload = false);
    void startCutsceneFromFile(Engine& engine, const std::string& path);
    Entity* findEntityById(const std::string& id) const;
    CutsceneContext makeCutsceneContext(Engine& engine);
    WorldContext makeWorldContext(Engine& engine);

    void updateCheckpoints(Engine& engine);
    void recordTutorialEvent(Engine& engine, const std::string& eventName);
    void updateGuidedSlowMo(Engine& engine, float dt);
    void renderGuidedPrompt(Engine& engine, SDL_Renderer* renderer) const;
    void renderHUD(Engine& engine, SDL_Renderer* renderer) const;

    std::string chapterPath_;
    ChapterData chapter_;

    TileMap tileMap_;
    ParallaxBackground bg_;
    Camera2D camera_;
    ParticleSystem particles_{1400};
    HitboxManager hitboxes_;
    CombatSystem combat_;
    CutsceneDirector director_;

    Player player_;
    std::vector<std::unique_ptr<Entity>> entities_;
    std::vector<Projectile> projectiles_;
    Boss* activeBoss_ = nullptr;

    Vec2 checkpointPos_{};
    float hitstopTimer_ = 0.0f;
    float rainIntensity_ = 0.0f;
    float sakuraIntensity_ = 0.0f;
    float emberIntensity_ = 0.0f;

    bool bossTriggered_ = false;
    bool bossDefeated_ = false;
    bool outroStarted_ = false;
    bool gameOverPushed_ = false;
    float deathDelayTimer_ = 0.0f;
    float victoryDelayTimer_ = 0.0f;
    bool showControlsOverlay_ = false;
    float checkpointBannerTimer_ = 0.0f;
    float bossRewardBannerTimer_ = 0.0f;
    float postureInfographicTimer_ = 0.0f;
    float healTipTimer_ = 0.0f;
    float saveToastTimer_ = 0.0f;
    bool hasPendingSave_ = false;
    SaveData pendingSave_{};
    bool resumedFromSave_ = false;
    std::string bossRewardHeadline_;
    std::string bossRewardDetail_;
    bool nearShrine_ = false;

    struct FloatingText {
        Vec2 pos{};
        Vec2 vel{0.0f, -26.0f};
        std::string text;
        Color color{255, 255, 255, 255};
        float life = 0.85f;
        float maxLife = 0.85f;
    };
    struct GuidedPrompt {
        bool active = false;
        GameAction requiredAction = GameAction::LightAttack;
        GameAction altAction = GameAction::Count;
        std::string keyBadge;
        std::string title;
        std::string hint;
        Vec2 focusWorldPos{};
        Color accentColor{255, 220, 115, 255};
        Enemy* sourceEnemy = nullptr;
    };

    float timeScale_ = 1.0f;
    float guidedAnimClock_ = 0.0f;
    float wrongKeyFlashTimer_ = 0.0f;
    float slowMoRetryTimer_ = 0.0f;
    GuidedPrompt guidedPrompt_{};
    Enemy* activeSequenceDoll_ = nullptr;
    CombatMoveBit pendingMoveUnlock_ = CombatMoveBit::LightSlash;
    bool hasPendingMoveUnlock_ = false;

    bool guidedPrologueDone_ = false;
    int comboStep_ = 0;      // 0..3 (three [J] objectives)
    int guardStep_ = 0;      // 0..2 ([K] break -> [J] punish)
    int parryStep_ = 0;      // 0..3 ([L] parry -> [J] riposte -> [F] execute)
    int dodgeStep_ = 0;      // 0..2 ([Shift] dodge -> [J] counter)
    int kunaiStep_ = 0;      // 0..2 ([Q] kunai -> [J] chase-slice)
    int iaijutsuStep_ = 0;   // 0..1 ([E] iaijutsu)

    struct TutorialProgress {
        int count = 0;
        bool completed = false;
    };
    std::vector<TutorialProgress> tutorialProgress_;
    std::vector<FloatingText> floatingTexts_;
};

} // namespace kurokiri
