#pragma once

#include "core/Json.hpp"
#include "core/Types.hpp"
#include <string>
#include <vector>

namespace kurokiri {

enum class CutsceneActionType {
    Letterbox,
    CameraPan,
    CameraZoom,
    CameraFollow,
    CameraShake,
    Dialogue,
    MoveEntity,
    SetFacing,
    PlayAnim,
    Weather,
    Fade,
    Audio,
    TitleCard,
    Wait,
    Parallel
};

struct CutsceneAction {
    CutsceneActionType type = CutsceneActionType::Wait;
    float duration = 0.5f;
    bool waitForCompletion = true;
    std::string easing = "easeInOut";

    // Letterbox & Fade
    float targetValue = 0.0f;
    Color color{0, 0, 0, 255};

    // Camera
    std::string targetActor;
    Vec2 targetPos{};

    // Dialogue
    std::string speaker;
    std::string portrait;
    PortraitEmotion emotion = PortraitEmotion::Calm;
    std::string side = "left";
    std::string text;
    std::string voice = "hero";
    float typeSpeed = 46.0f;
    float autoAdvanceDelay = 0.0f;

    // Entity Animation / Facing / Speed
    Direction facing = Direction::Right;
    std::string animName;
    float moveSpeed = 75.0f;

    // Weather
    float rain = -1.0f;
    float sakura = -1.0f;
    float ember = -1.0f;
    bool lightning = false;
    bool hasTint = false;

    // Audio
    std::string musicPath;
    std::string sfxPath;
    std::string ambientPath;
    bool clearAmbient = false;

    // Title card
    std::string title;
    std::string subtitle;

    // Parallel nested actions
    std::vector<CutsceneAction> children;

    static CutsceneAction fromJson(const JsonValue& j);
};

} // namespace kurokiri
