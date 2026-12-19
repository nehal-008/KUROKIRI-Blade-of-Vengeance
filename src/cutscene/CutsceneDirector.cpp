#include "cutscene/CutsceneDirector.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "entities/Entity.hpp"
#include "graphics/BitmapFont.hpp"
#include "graphics/Camera2D.hpp"
#include "graphics/ParallaxBackground.hpp"
#include <cmath>

namespace kurokiri {

namespace {

PortraitEmotion parseEmotion(const std::string& s) {
    if (s == "angry") return PortraitEmotion::Angry;
    if (s == "shocked") return PortraitEmotion::Shocked;
    if (s == "injured") return PortraitEmotion::Injured;
    if (s == "smirk") return PortraitEmotion::Smirk;
    return PortraitEmotion::Calm;
}

Color parseColorArray(const JsonValue& arr, Color fallback) {
    if (!arr.isArray() || arr.size() < 3) return fallback;
    uint8_t r = static_cast<uint8_t>(math::clamp(arr.at(0).asFloat(fallback.r), 0.0f, 255.0f));
    uint8_t g = static_cast<uint8_t>(math::clamp(arr.at(1).asFloat(fallback.g), 0.0f, 255.0f));
    uint8_t b = static_cast<uint8_t>(math::clamp(arr.at(2).asFloat(fallback.b), 0.0f, 255.0f));
    uint8_t a = (arr.size() >= 4)
        ? static_cast<uint8_t>(math::clamp(arr.at(3).asFloat(fallback.a), 0.0f, 255.0f))
        : 255;
    return {r, g, b, a};
}

std::string sanitizePlayerName(const std::string& raw) {
    std::size_t start = raw.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "Kenji";
    std::size_t end = raw.find_last_not_of(" \t\r\n");
    return raw.substr(start, end - start + 1);
}

std::string toUpperAscii(std::string s) {
    for (char& ch : s) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return s;
}

void replaceAll(std::string& target, const std::string& from, const std::string& to) {
    std::size_t pos = 0;
    while ((pos = target.find(from, pos)) != std::string::npos) {
        target.replace(pos, from.size(), to);
        pos += to.size();
    }
}

void applyPlayerNameTokens(std::string& text, const std::string& rawPlayerName) {
    std::string cleanName = sanitizePlayerName(rawPlayerName);
    std::string upperName = toUpperAscii(cleanName);
    replaceAll(text, "{PLAYER_UPPER}", upperName);
    replaceAll(text, "{PLAYER}", cleanName);
}

} // namespace

CutsceneAction CutsceneAction::fromJson(const JsonValue& j) {
    CutsceneAction act;
    const std::string& t = j.get("type").asString();
    act.duration = j.get("duration").asFloat(0.5f);
    act.waitForCompletion = j.get("wait").asBool(true);
    act.easing = j.get("easing").asStringOr("easeInOut");

    if (t == "letterbox") {
        act.type = CutsceneActionType::Letterbox;
        act.targetValue = j.get("ratio").asFloat(0.13f);
        act.duration = j.get("duration").asFloat(0.4f);
    } else if (t == "camera_pan") {
        act.type = CutsceneActionType::CameraPan;
        act.targetActor = j.get("target").asString();
        act.targetPos = {j.get("x").asFloat(0.0f), j.get("y").asFloat(0.0f)};
        act.duration = j.get("duration").asFloat(0.9f);
    } else if (t == "camera_zoom") {
        act.type = CutsceneActionType::CameraZoom;
        act.targetValue = j.get("zoom").asFloat(1.3f);
        act.duration = j.get("duration").asFloat(0.7f);
    } else if (t == "camera_follow") {
        act.type = CutsceneActionType::CameraFollow;
        act.targetValue = j.get("zoom").asFloat(1.0f);
        act.duration = j.get("duration").asFloat(0.45f);
    } else if (t == "camera_shake") {
        act.type = CutsceneActionType::CameraShake;
        act.targetValue = j.get("trauma").asFloat(0.55f);
        act.waitForCompletion = false;
    } else if (t == "dialogue") {
        act.type = CutsceneActionType::Dialogue;
        act.speaker = j.get("speaker").asString();
        act.portrait = j.get("portrait").asStringOr("none");
        act.emotion = parseEmotion(j.get("emotion").asStringOr("calm"));
        act.side = j.get("side").asStringOr("left");
        act.text = j.get("text").asString();
        act.voice = j.get("voice").asStringOr("hero");
        act.typeSpeed = j.get("speed").asFloat(46.0f);
        act.autoAdvanceDelay = j.get("autoAdvance").asFloat(0.0f);
        act.waitForCompletion = j.get("wait").asBool(true);
    } else if (t == "move_entity") {
        act.type = CutsceneActionType::MoveEntity;
        act.targetActor = j.get("actor").asStringOr("player");
        act.targetPos.x = j.get("x").asFloat(0.0f);
        act.moveSpeed = j.get("speed").asFloat(75.0f);
    } else if (t == "set_facing") {
        act.type = CutsceneActionType::SetFacing;
        act.targetActor = j.get("actor").asStringOr("player");
        act.facing = (j.get("facing").asStringOr("right") == "left") ? Direction::Left : Direction::Right;
        act.waitForCompletion = false;
    } else if (t == "play_anim") {
        act.type = CutsceneActionType::PlayAnim;
        act.targetActor = j.get("actor").asStringOr("player");
        act.animName = j.get("anim").asStringOr("idle");
        act.duration = j.get("duration").asFloat(0.35f);
        act.waitForCompletion = j.get("wait").asBool(false);
    } else if (t == "weather") {
        act.type = CutsceneActionType::Weather;
        if (j.has("rain")) act.rain = j.get("rain").asFloat();
        if (j.has("sakura")) act.sakura = j.get("sakura").asFloat();
        if (j.has("ember")) act.ember = j.get("ember").asFloat();
        act.lightning = j.get("lightning").asBool(false);
        if (j.has("tint")) {
            act.hasTint = true;
            act.color = parseColorArray(j.get("tint"), {0, 0, 0, 0});
        }
        act.waitForCompletion = false;
    } else if (t == "fade") {
        act.type = CutsceneActionType::Fade;
        act.targetValue = j.get("alpha").asFloat(0.0f);
        act.color = parseColorArray(j.get("color"), {0, 0, 0, 255});
        act.duration = j.get("duration").asFloat(0.6f);
    } else if (t == "audio") {
        act.type = CutsceneActionType::Audio;
        act.musicPath = j.get("music").asString();
        act.sfxPath = j.get("sfx").asString();
        if (j.has("ambient")) {
            act.ambientPath = j.get("ambient").asString();
            act.clearAmbient = act.ambientPath.empty();
        }
        act.waitForCompletion = false;
    } else if (t == "title_card") {
        act.type = CutsceneActionType::TitleCard;
        act.title = j.get("title").asString();
        act.subtitle = j.get("subtitle").asString();
        act.duration = j.get("duration").asFloat(2.2f);
    } else if (t == "wait") {
        act.type = CutsceneActionType::Wait;
        act.duration = j.get("duration").asFloat(0.5f);
    } else if (t == "parallel") {
        act.type = CutsceneActionType::Parallel;
        const auto& arr = j.get("actions").asArray();
        for (const auto& child : arr) {
            act.children.push_back(CutsceneAction::fromJson(child));
        }
    }
    return act;
}

void CutsceneDirector::init(ResourceManager& resources) {
    portraitsTex_ = resources.loadTexture("assets/sprites/portraits.png");
}

bool CutsceneDirector::loadScriptFile(const std::string& jsonPath) {
    JsonValue root;
    if (!JsonParser::parseFile(jsonPath, root)) {
        return false;
    }
    actions_.clear();
    const auto& list = root.get("actions").asArray();
    for (const auto& item : list) {
        actions_.push_back(CutsceneAction::fromJson(item));
    }
    return !actions_.empty();
}

bool CutsceneDirector::startScriptFile(const std::string& jsonPath, const CutsceneContext& ctx) {
    if (!loadScriptFile(jsonPath)) return false;
    startFromActions(actions_, ctx);
    return true;
}

void CutsceneDirector::resetOverlays() {
    letterboxRatio_ = 0.0f;
    letterboxAnimating_ = false;
    fadeAlpha_ = 0.0f;
    fadeAnimating_ = false;
    showDialogue_ = false;
    showTitleCard_ = false;
}

void CutsceneDirector::startFromActions(std::vector<CutsceneAction> actions, const CutsceneContext& ctx) {
    actions_ = std::move(actions);
    if (actions_.empty()) {
        active_ = false;
        return;
    }
    active_ = true;
    currentIndex_ = 0;
    showDialogue_ = false;
    showTitleCard_ = false;
    if (ctx.input) ctx.input->clearBuffers();
    beginStep(0, ctx);
}

void CutsceneDirector::beginStep(std::size_t index, const CutsceneContext& ctx) {
    currentBatch_.clear();
    if (index >= actions_.size()) {
        finishCutscene(ctx);
        return;
    }
    const CutsceneAction& act = actions_[index];
    if (act.type == CutsceneActionType::Parallel) {
        for (const auto& ch : act.children) {
            RunningAction ra;
            ra.def = ch;
            startAction(ra, ctx);
            currentBatch_.push_back(std::move(ra));
        }
    } else {
        RunningAction ra;
        ra.def = act;
        startAction(ra, ctx);
        currentBatch_.push_back(std::move(ra));
    }
}

void CutsceneDirector::startAction(RunningAction& act, const CutsceneContext& ctx) {
    act.started = true;
    act.elapsed = 0.0f;
    act.finished = false;

    switch (act.def.type) {
        case CutsceneActionType::Letterbox:
            letterboxStart_ = letterboxRatio_;
            letterboxTarget_ = math::clamp(act.def.targetValue, 0.0f, 0.25f);
            letterboxDuration_ = std::max(0.01f, act.def.duration);
            letterboxElapsed_ = 0.0f;
            letterboxAnimating_ = true;
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::CameraPan:
            if (ctx.camera) {
                Vec2 target = act.def.targetPos;
                if (!act.def.targetActor.empty() && ctx.findEntity) {
                    if (Entity* e = ctx.findEntity(act.def.targetActor)) {
                        target = {e->center().x, e->center().y - 16.0f};
                    }
                }
                ctx.camera->startPan(target, act.def.duration, act.def.easing);
            }
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::CameraZoom:
            if (ctx.camera) {
                ctx.camera->startZoom(act.def.targetValue, act.def.duration, act.def.easing);
            }
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::CameraFollow:
            if (ctx.camera) {
                ctx.camera->setManualControl(false);
                if (ctx.findEntity) {
                    if (Entity* p = ctx.findEntity("player")) {
                        ctx.camera->startPan({p->center().x, p->center().y - 18.0f}, act.def.duration, "easeOut");
                        ctx.camera->setManualControl(false);
                    }
                }
                ctx.camera->startZoom(act.def.targetValue, act.def.duration, "easeOut");
            }
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::CameraShake:
            if (ctx.camera) ctx.camera->addTrauma(act.def.targetValue);
            act.finished = true;
            break;

        case CutsceneActionType::Dialogue:
            applyPlayerNameTokens(act.def.speaker, ctx.playerName);
            applyPlayerNameTokens(act.def.text, ctx.playerName);
            showDialogue_ = true;
            act.printedChars = 0;
            act.typeTimer = 0.0f;
            act.autoTimer = 0.0f;
            act.waitingInput = false;
            activeDialogue_ = act;
            break;

        case CutsceneActionType::MoveEntity:
            if (ctx.findEntity) {
                if (Entity* e = ctx.findEntity(act.def.targetActor)) {
                    e->scriptMoveTo(act.def.targetPos.x, act.def.moveSpeed);
                } else {
                    act.finished = true;
                }
            } else {
                act.finished = true;
            }
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::SetFacing:
            if (ctx.findEntity) {
                if (Entity* e = ctx.findEntity(act.def.targetActor)) {
                    e->setScriptedControl(true);
                    e->setFacing(act.def.facing);
                }
            }
            act.finished = true;
            break;

        case CutsceneActionType::PlayAnim:
            if (ctx.findEntity) {
                if (Entity* e = ctx.findEntity(act.def.targetActor)) {
                    e->setScriptedControl(true);
                    e->scriptPlayAnim(act.def.animName, true);
                }
            }
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::Weather:
            if (act.def.rain >= 0.0f && ctx.weather.rainIntensity) {
                *ctx.weather.rainIntensity = act.def.rain;
            }
            if (act.def.sakura >= 0.0f && ctx.weather.sakuraIntensity) {
                *ctx.weather.sakuraIntensity = act.def.sakura;
            }
            if (act.def.ember >= 0.0f && ctx.weather.emberIntensity) {
                *ctx.weather.emberIntensity = act.def.ember;
            }
            if (act.def.lightning && ctx.weather.background) {
                ctx.weather.background->triggerLightning(0.9f);
                if (ctx.audio) ctx.audio->playSound("assets/audio/sfx_thunder.wav");
            }
            if (act.def.hasTint && ctx.weather.background) {
                ctx.weather.background->setAtmosphereTint(act.def.color);
            }
            act.finished = true;
            break;

        case CutsceneActionType::Fade:
            fadeStart_ = fadeAlpha_;
            fadeTarget_ = math::clamp(act.def.targetValue, 0.0f, 1.0f);
            fadeColor_ = act.def.color;
            fadeDuration_ = std::max(0.01f, act.def.duration);
            fadeElapsed_ = 0.0f;
            fadeAnimating_ = true;
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::Audio:
            if (ctx.audio) {
                if (!act.def.musicPath.empty()) ctx.audio->playMusic(act.def.musicPath);
                if (!act.def.sfxPath.empty()) ctx.audio->playSound(act.def.sfxPath);
                if (act.def.clearAmbient) ctx.audio->stopAmbient();
                else if (!act.def.ambientPath.empty()) ctx.audio->startAmbient(act.def.ambientPath);
            }
            act.finished = true;
            break;

        case CutsceneActionType::TitleCard:
            showTitleCard_ = true;
            cardTitle_ = act.def.title;
            cardSubtitle_ = act.def.subtitle;
            cardAlpha_ = 0.0f;
            if (!act.def.waitForCompletion) act.finished = true;
            break;

        case CutsceneActionType::Wait:
        case CutsceneActionType::Parallel:
            break;
    }
}

void CutsceneDirector::updateAction(RunningAction& act, float dt, const CutsceneContext& ctx) {
    if (act.finished) return;
    act.elapsed += dt;

    switch (act.def.type) {
        case CutsceneActionType::Letterbox:
            if (!letterboxAnimating_) act.finished = true;
            break;

        case CutsceneActionType::Fade:
            if (!fadeAnimating_) act.finished = true;
            break;

        case CutsceneActionType::CameraPan:
            if (!ctx.camera || !ctx.camera->isPanning()) act.finished = true;
            break;

        case CutsceneActionType::CameraZoom:
            if (!ctx.camera || !ctx.camera->isZooming()) act.finished = true;
            break;

        case CutsceneActionType::CameraFollow:
            if (!ctx.camera || (!ctx.camera->isPanning() && !ctx.camera->isZooming())) act.finished = true;
            break;

        case CutsceneActionType::MoveEntity:
            if (!ctx.findEntity) {
                act.finished = true;
            } else if (Entity* e = ctx.findEntity(act.def.targetActor)) {
                if (e->isScriptMoveDone()) act.finished = true;
            } else {
                act.finished = true;
            }
            break;

        case CutsceneActionType::PlayAnim:
        case CutsceneActionType::Wait:
            if (act.elapsed >= act.def.duration) act.finished = true;
            break;

        case CutsceneActionType::TitleCard: {
            float dur = std::max(0.5f, act.def.duration);
            if (act.elapsed < 0.45f) {
                cardAlpha_ = act.elapsed / 0.45f;
            } else if (act.elapsed > dur - 0.5f) {
                cardAlpha_ = std::max(0.0f, (dur - act.elapsed) / 0.5f);
            } else {
                cardAlpha_ = 1.0f;
            }
            if (act.elapsed >= dur) {
                showTitleCard_ = false;
                act.finished = true;
            }
            break;
        }

        case CutsceneActionType::Dialogue: {
            std::size_t total = act.def.text.size();
            bool advancePressed = ctx.input && ctx.input->justPressed(GameAction::AdvanceDialogue);

            if (act.printedChars < total) {
                if (advancePressed) {
                    act.printedChars = total;
                    act.waitingInput = true;
                } else {
                    std::size_t prevChars = act.printedChars;
                    act.typeTimer += dt * act.def.typeSpeed;
                    act.printedChars = std::min(total, static_cast<std::size_t>(act.typeTimer));
                    if (act.printedChars > prevChars && (act.printedChars % 3 == 0) && ctx.audio) {
                        std::string blip = "assets/audio/sfx_blip_hero.wav";
                        if (act.def.voice == "boss") blip = "assets/audio/sfx_blip_boss.wav";
                        else if (act.def.voice == "elder") blip = "assets/audio/sfx_blip_elder.wav";
                        ctx.audio->playSound(blip, 0.45f);
                    }
                    if (act.printedChars >= total) act.waitingInput = true;
                }
            } else {
                if (act.def.autoAdvanceDelay > 0.0f) {
                    act.autoTimer += dt;
                    if (act.autoTimer >= act.def.autoAdvanceDelay || advancePressed) {
                        showDialogue_ = false;
                        act.finished = true;
                    }
                } else if (advancePressed) {
                    showDialogue_ = false;
                    act.finished = true;
                }
            }
            activeDialogue_ = act;
            break;
        }

        default:
            act.finished = true;
            break;
    }
}

void CutsceneDirector::applyImmediateFinal(const CutsceneAction& act, const CutsceneContext& ctx) {
    switch (act.type) {
        case CutsceneActionType::Letterbox:
            letterboxRatio_ = act.targetValue;
            letterboxAnimating_ = false;
            break;
        case CutsceneActionType::Fade:
            fadeAlpha_ = act.targetValue;
            fadeColor_ = act.color;
            fadeAnimating_ = false;
            break;
        case CutsceneActionType::MoveEntity:
            if (ctx.findEntity) {
                if (Entity* e = ctx.findEntity(act.targetActor)) {
                    Vec2 p = e->position();
                    p.x = act.targetPos.x - e->size().x * 0.5f;
                    e->setPosition(p);
                }
            }
            break;
        case CutsceneActionType::SetFacing:
            if (ctx.findEntity) {
                if (Entity* e = ctx.findEntity(act.targetActor)) e->setFacing(act.facing);
            }
            break;
        case CutsceneActionType::Weather:
            if (act.rain >= 0.0f && ctx.weather.rainIntensity) *ctx.weather.rainIntensity = act.rain;
            if (act.sakura >= 0.0f && ctx.weather.sakuraIntensity) *ctx.weather.sakuraIntensity = act.sakura;
            if (act.ember >= 0.0f && ctx.weather.emberIntensity) *ctx.weather.emberIntensity = act.ember;
            if (act.hasTint && ctx.weather.background) ctx.weather.background->setAtmosphereTint(act.color);
            break;
        case CutsceneActionType::Audio:
            if (ctx.audio) {
                if (!act.musicPath.empty()) ctx.audio->playMusic(act.musicPath);
                if (act.clearAmbient) ctx.audio->stopAmbient();
                else if (!act.ambientPath.empty()) ctx.audio->startAmbient(act.ambientPath);
            }
            break;
        case CutsceneActionType::Parallel:
            for (const auto& ch : act.children) applyImmediateFinal(ch, ctx);
            break;
        default:
            break;
    }
}

void CutsceneDirector::skip(const CutsceneContext& ctx) {
    if (!active_) return;
    for (std::size_t i = currentIndex_; i < actions_.size(); ++i) {
        applyImmediateFinal(actions_[i], ctx);
    }
    letterboxRatio_ = 0.0f;
    fadeAlpha_ = 0.0f;
    showDialogue_ = false;
    showTitleCard_ = false;
    finishCutscene(ctx);
}

void CutsceneDirector::finishCutscene(const CutsceneContext& ctx) {
    active_ = false;
    currentBatch_.clear();
    showDialogue_ = false;
    showTitleCard_ = false;
    if (ctx.camera) {
        ctx.camera->setManualControl(false);
        ctx.camera->startZoom(1.0f, 0.35f, "easeOut");
    }
    if (ctx.findEntity) {
        // Only restore player control here; GameplayState activates the chapter boss once bossTriggered_ is true.
        if (Entity* player = ctx.findEntity("player")) {
            player->setScriptedControl(false);
        }
    }
    if (ctx.input) ctx.input->clearBuffers();
}

void CutsceneDirector::update(float dt, const CutsceneContext& ctx) {
    talkAnimClock_ += dt;

    if (letterboxAnimating_) {
        letterboxElapsed_ += dt;
        float t = math::clamp(letterboxElapsed_ / letterboxDuration_, 0.0f, 1.0f);
        letterboxRatio_ = math::lerp(letterboxStart_, letterboxTarget_, math::easeOutCubic(t));
        if (t >= 1.0f) letterboxAnimating_ = false;
    }

    if (fadeAnimating_) {
        fadeElapsed_ += dt;
        float t = math::clamp(fadeElapsed_ / fadeDuration_, 0.0f, 1.0f);
        fadeAlpha_ = math::lerp(fadeStart_, fadeTarget_, t);
        if (t >= 1.0f) fadeAnimating_ = false;
    }

    if (!active_) return;

    if (ctx.input && ctx.input->justPressed(GameAction::SkipCutscene)) {
        skip(ctx);
        return;
    }

    bool allFinished = true;
    for (auto& act : currentBatch_) {
        updateAction(act, dt, ctx);
        if (!act.finished) allFinished = false;
    }

    if (allFinished) {
        ++currentIndex_;
        if (currentIndex_ >= actions_.size()) {
            finishCutscene(ctx);
        } else {
            beginStep(currentIndex_, ctx);
        }
    }
}

int CutsceneDirector::portraitRowForName(const std::string& name) {
    if (name == "kenji") return 0;
    if (name == "young_kenji") return 1;
    if (name == "renjiro") return 2;
    if (name == "goro") return 3;
    if (name == "kagero") return 4;
    if (name == "daichi") return 5;
    if (name == "tetsuo") return 6;
    if (name == "kurogane") return 7;
    if (name == "tatsuya") return 8;
    if (name == "jin") return 9;
    if (name == "kuma") return 10;
    if (name == "akane") return 11;
    return -1;
}

void CutsceneDirector::render(SDL_Renderer* renderer, const BitmapFont& font) const {
    if (!renderer) return;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // 1. Widescreen Letterboxing Bars
    if (letterboxRatio_ > 0.002f) {
        int barH = static_cast<int>(std::round(VIRTUAL_HEIGHT * letterboxRatio_));
        SDL_SetRenderDrawColor(renderer, 6, 5, 10, 255);
        SDL_Rect topBar{0, 0, VIRTUAL_WIDTH, barH};
        SDL_Rect botBar{0, VIRTUAL_HEIGHT - barH, VIRTUAL_WIDTH, barH};
        SDL_RenderFillRect(renderer, &topBar);
        SDL_RenderFillRect(renderer, &botBar);
    }

    // 2. Dialogue Box with Animated Portrait
    if (showDialogue_) {
        const auto& def = activeDialogue_.def;
        int boxX = 24;
        int boxY = VIRTUAL_HEIGHT - 74;
        int boxW = VIRTUAL_WIDTH - 48;
        int boxH = 58;

        SDL_SetRenderDrawColor(renderer, 12, 11, 18, 232);
        SDL_Rect bg{boxX, boxY, boxW, boxH};
        SDL_RenderFillRect(renderer, &bg);
        SDL_SetRenderDrawColor(renderer, 185, 155, 95, 255);
        SDL_RenderDrawRect(renderer, &bg);

        int pRow = portraitRowForName(def.portrait);
        int textX = boxX + 10;
        int textW = boxW - 20;

        if (pRow >= 0 && portraitsTex_) {
            bool talking = (activeDialogue_.printedChars < def.text.size()) &&
                           (static_cast<int>(talkAnimClock_ * 12.0f) % 2 == 1);
            int col = static_cast<int>(def.emotion) * 2 + (talking ? 1 : 0);
            SDL_Rect src{col * 48, pRow * 48, 48, 48};
            int px = (def.side == "right") ? (boxX + boxW - 53) : (boxX + 5);
            SDL_Rect dst{px, boxY + 5, 48, 48};
            SDL_RenderCopyEx(renderer, portraitsTex_.get(), &src, &dst, 0.0, nullptr,
                             (def.side == "right") ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);

            if (def.side == "left") {
                textX = boxX + 60;
            }
            textW = boxW - 70;
        }

        Color speakerCol = (def.voice == "boss") ? Color{255, 95, 105, 255}
            : (def.voice == "elder" ? Color{165, 210, 255, 255} : Color{255, 215, 115, 255});
        font.drawText(renderer, def.speaker, textX, boxY + 6, speakerCol, 1);
        font.drawWrapped(renderer, def.text, textX, boxY + 18, textW,
                         {236, 238, 245, 255}, 1, activeDialogue_.printedChars);

        if (activeDialogue_.waitingInput && (static_cast<int>(talkAnimClock_ * 3.0f) % 2 == 0)) {
            font.drawText(renderer, "[SPACE / J] >>", boxX + boxW - 8, boxY + boxH - 12,
                          {210, 180, 110, 255}, 1, TextAlign::Right);
        }
    }

    // 3. Chapter Title Card
    if (showTitleCard_ && cardAlpha_ > 0.02f) {
        uint8_t a = static_cast<uint8_t>(math::clamp(cardAlpha_, 0.0f, 1.0f) * 255.0f);
        SDL_SetRenderDrawColor(renderer, 10, 8, 15, static_cast<uint8_t>(a * 0.7f));
        SDL_Rect band{0, VIRTUAL_HEIGHT / 2 - 28, VIRTUAL_WIDTH, 56};
        SDL_RenderFillRect(renderer, &band);
        SDL_SetRenderDrawColor(renderer, 200, 45, 60, a);
        SDL_RenderDrawLine(renderer, 70, VIRTUAL_HEIGHT / 2 - 28, VIRTUAL_WIDTH - 70, VIRTUAL_HEIGHT / 2 - 28);
        SDL_RenderDrawLine(renderer, 70, VIRTUAL_HEIGHT / 2 + 27, VIRTUAL_WIDTH - 70, VIRTUAL_HEIGHT / 2 + 27);

        font.drawText(renderer, cardTitle_, VIRTUAL_WIDTH / 2, VIRTUAL_HEIGHT / 2 - 18,
                      {255, 215, 130, a}, 2, TextAlign::Center);
        font.drawText(renderer, cardSubtitle_, VIRTUAL_WIDTH / 2, VIRTUAL_HEIGHT / 2 + 6,
                      {235, 235, 245, a}, 1, TextAlign::Center);
    }

    // 4. Fullscreen Fade Overlay
    if (fadeAlpha_ > 0.005f) {
        uint8_t a = static_cast<uint8_t>(math::clamp(fadeAlpha_, 0.0f, 1.0f) * 255.0f);
        SDL_SetRenderDrawColor(renderer, fadeColor_.r, fadeColor_.g, fadeColor_.b, a);
        SDL_Rect full{0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT};
        SDL_RenderFillRect(renderer, &full);
    }

    if (active_) {
        font.drawText(renderer, "[TAB] Skip", VIRTUAL_WIDTH - 8, 6, {195, 195, 210, 170}, 1, TextAlign::Right);
    }
}

} // namespace kurokiri
