#!/usr/bin/env python3
"""Generates validated 10-stage sequential campaign JSON levels and CutsceneDirector scripts."""
import glob
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CH_DIR = os.path.join(ROOT, "data", "chapters")
CS_DIR = os.path.join(ROOT, "data", "cutscenes")
os.makedirs(CH_DIR, exist_ok=True)
os.makedirs(CS_DIR, exist_ok=True)


def make_grid(cols: int, rows: int = 18):
    g = [["." for _ in range(cols)] for _ in range(rows)]
    for r in (15, 16, 17):
        for c in range(cols):
            g[r][c] = "#"
    for r in range(rows):
        g[r][0] = "#"
        g[r][cols - 1] = "#"
    return g


def put_str(g, r: int, c: int, s: str):
    for i, ch in enumerate(s):
        if 1 <= c + i < len(g[0]) - 1 and 0 <= r < len(g):
            g[r][c + i] = ch


def write_json(path: str, data):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2)


def rows_to_strings(g):
    return ["".join(row) for row in g]


def make_boss_cutscene(speaker, portrait, voice, actor_id, line_boss, line_kenji, emotion="smirk"):
    return {
        "actions": [
            {"type": "letterbox", "ratio": 0.14, "duration": 0.35, "wait": True},
            {"type": "audio", "music": "assets/audio/bgm_boss.wav", "sfx": "assets/audio/sfx_unsheathe.wav"},
            {"type": "camera_pan", "target": actor_id, "duration": 0.85},
            {"type": "camera_zoom", "zoom": 1.28, "duration": 0.55, "wait": False},
            {"type": "dialogue", "speaker": speaker, "portrait": portrait, "emotion": emotion, "side": "right",
             "voice": voice, "text": line_boss},
            {"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "angry", "side": "left",
             "voice": "hero", "text": line_kenji},
            {"type": "play_anim", "actor": "player", "anim": "guard", "duration": 0.25, "wait": False},
            {"type": "camera_follow", "zoom": 1.0, "duration": 0.4},
            {"type": "letterbox", "ratio": 0.0, "duration": 0.35, "wait": True}
        ]
    }


def make_intro_cutscene(title, subtitle, music, ambient, text, rain=None, sakura=None, ember=None, lightning=False):
    actions = [
        {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 0.01},
        {"type": "letterbox", "ratio": 0.13, "duration": 0.01},
        {"type": "audio", "music": music, "ambient": ambient},
        {"type": "parallel", "actions": [
            {"type": "fade", "alpha": 0.0, "color": [0, 0, 0], "duration": 0.8},
            {"type": "title_card", "title": title, "subtitle": subtitle, "duration": 2.2}
        ]},
    ]
    w = {"type": "weather"}
    if rain is not None: w["rain"] = rain
    if sakura is not None: w["sakura"] = sakura
    if ember is not None: w["ember"] = ember
    if lightning: w["lightning"] = True
    if len(w) > 1:
        actions.append(w)
    actions.append({"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "calm",
                    "side": "left", "voice": "hero", "text": text})
    actions.append({"type": "letterbox", "ratio": 0.0, "duration": 0.35, "wait": True})
    return {"actions": actions}


def make_outro_cutscene(speaker, portrait, voice, boss_line, kenji_line, emotion="injured"):
    return {
        "actions": [
            {"type": "letterbox", "ratio": 0.13, "duration": 0.35},
            {"type": "dialogue", "speaker": speaker, "portrait": portrait, "emotion": emotion,
             "side": "right", "voice": voice, "text": boss_line},
            {"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "calm",
             "side": "left", "voice": "hero", "text": kenji_line},
            {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 0.7, "wait": True}
        ]
    }


def build_cutscenes():
    for old in glob.glob(os.path.join(CS_DIR, "*.json")):
        os.remove(old)

    cutscenes = {
        "prologue_intro.json": {
            "actions": [
                {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 0.01, "wait": True},
                {"type": "letterbox", "ratio": 0.14, "duration": 0.01, "wait": True},
                {"type": "audio", "music": "assets/audio/bgm_flashback.wav", "ambient": "assets/audio/sfx_rain.wav"},
                {"type": "parallel", "actions": [
                    {"type": "fade", "alpha": 0.0, "color": [0, 0, 0], "duration": 0.9},
                    {"type": "title_card", "title": "PROLOGUE", "subtitle": "THE NIGHT OF RED RAIN - 12 YEARS AGO", "duration": 2.4}
                ]},
                {"type": "camera_pan", "target": "renjiro", "duration": 0.9},
                {"type": "camera_zoom", "zoom": 1.25, "duration": 0.55, "wait": False},
                {"type": "dialogue", "speaker": "MASTER RENJIRO", "portrait": "renjiro", "emotion": "calm", "side": "right", "voice": "elder",
                 "text": "Hold your wooden blade steady, {PLAYER}. A samurai's strength is born in stillness, never anger."},
                {"type": "dialogue", "speaker": "YOUNG {PLAYER_UPPER}", "portrait": "young_kenji", "emotion": "smirk", "side": "left", "voice": "hero",
                 "text": "Yes, Father! One day I will guard this estate beside you!"},
                {"type": "weather", "rain": 1.0, "ember": 0.8, "lightning": True},
                {"type": "camera_shake", "trauma": 0.65},
                {"type": "dialogue", "speaker": "MASTER RENJIRO", "portrait": "renjiro", "emotion": "shocked", "side": "right", "voice": "elder",
                 "text": "The outer gate is burning! Kurogane's syndicate dogs have come! Stay behind me!"},
                {"type": "move_entity", "actor": "renjiro", "x": 1340, "speed": 120, "wait": True},
                {"type": "camera_follow", "zoom": 1.0, "duration": 0.45},
                {"type": "letterbox", "ratio": 0.0, "duration": 0.35, "wait": True}
            ]
        },

        "prologue_tragedy.json": {
            "actions": [
                {"type": "letterbox", "ratio": 0.14, "duration": 0.35, "wait": True},
                {"type": "audio", "music": "assets/audio/bgm_boss.wav", "sfx": "assets/audio/sfx_unsheathe.wav"},
                {"type": "camera_pan", "target": "boss_kurogane", "duration": 0.8},
                {"type": "camera_zoom", "zoom": 1.32, "duration": 0.55, "wait": False},
                {"type": "dialogue", "speaker": "LORD KUROGANE", "portrait": "kurogane", "emotion": "smirk", "side": "right", "voice": "boss",
                 "text": "Stubborn to the last breath, Renjiro. Refuse the syndicate again, and your house turns to ash."},
                {"type": "dialogue", "speaker": "MASTER RENJIRO", "portrait": "renjiro", "emotion": "angry", "side": "left", "voice": "elder",
                 "text": "Better ashes than kneeling to blood-stained tyrants! Run, {PLAYER} - remember who we are!"},
                {"type": "weather", "lightning": True, "ember": 1.0},
                {"type": "parallel", "actions": [
                    {"type": "move_entity", "actor": "boss_kurogane", "x": 1365, "speed": 215, "wait": True},
                    {"type": "play_anim", "actor": "boss_kurogane", "anim": "attack", "duration": 0.35, "wait": True}
                ]},
                {"type": "camera_shake", "trauma": 0.85},
                {"type": "audio", "sfx": "assets/audio/sfx_execution.wav"},
                {"type": "play_anim", "actor": "renjiro", "anim": "death", "duration": 0.65, "wait": True},
                {"type": "dialogue", "speaker": "YOUNG {PLAYER_UPPER}", "portrait": "young_kenji", "emotion": "shocked", "side": "left", "voice": "hero",
                 "text": "FATHER! NO!!"},
                {"type": "dialogue", "speaker": "LORD KUROGANE", "portrait": "kurogane", "emotion": "calm", "side": "right", "voice": "boss",
                 "text": "Let the boy live with his scar. Fear is a finer chain than iron."},
                {"type": "fade", "alpha": 1.0, "color": [12, 4, 8], "duration": 0.9, "wait": True},
                {"type": "dialogue", "speaker": "{PLAYER_UPPER} (12 YEARS LATER)", "portrait": "kenji", "emotion": "angry", "side": "left", "voice": "hero",
                 "text": "Hermit Tatsuya pulled me from the ashes and forged my discipline. Today, my training ends."}
            ]
        },

        "tut_intro.json": {
            "actions": [
                {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 0.01},
                {"type": "letterbox", "ratio": 0.13, "duration": 0.01},
                {"type": "audio", "music": "assets/audio/bgm_dojo.wav", "ambient": ""},
                {"type": "parallel", "actions": [
                    {"type": "fade", "alpha": 0.0, "color": [0, 0, 0], "duration": 0.8},
                    {"type": "title_card", "title": "HERMIT MOUNTAIN DOJO", "subtitle": "COMBAT TRIALS - WAY OF THE BLADE", "duration": 2.3}
                ]},
                {"type": "weather", "sakura": 0.85},
                {"type": "dialogue", "speaker": "HERMIT TATSUYA", "portrait": "tatsuya", "emotion": "calm", "side": "right", "voice": "elder",
                 "text": "Four karakuri training dolls await in this courtyard. Time will slow on your first strike against each - practice endlessly until every parry, guard-break, and red-glint dodge is instinct, then face me."},
                {"type": "letterbox", "ratio": 0.0, "duration": 0.35, "wait": True}
            ]
        },
        "tut_boss.json": make_boss_cutscene(
            "HERMIT TATSUYA", "tatsuya", "elder", "boss_tatsuya",
            "You have walked every trial, {PLAYER}. Now prove your parry and blade against your master - hold nothing back!",
            "Thank you for twelve years of discipline, Master Tatsuya. Draw your steel!",
            "calm"
        ),
        "tut_outro.json": {
            "actions": [
                {"type": "letterbox", "ratio": 0.13, "duration": 0.35, "wait": True},
                {"type": "camera_pan", "target": "boss_tatsuya", "duration": 0.55},
                {"type": "dialogue", "speaker": "HERMIT TATSUYA", "portrait": "tatsuya", "emotion": "smirk", "side": "right", "voice": "elder",
                 "text": "Magnificent... Your posture did not waver once. You are ready to receive what I have kept sealed within our style."},
                {"type": "weather", "sakura": 1.35},
                {"type": "audio", "sfx": "assets/audio/sfx_heal.wav"},
                {"type": "camera_pan", "target": "player", "duration": 0.6},
                {"type": "camera_zoom", "zoom": 1.24, "duration": 0.5, "wait": False},
                {"type": "dialogue", "speaker": "HERMIT TATSUYA", "portrait": "tatsuya", "emotion": "calm", "side": "right", "voice": "elder",
                 "text": "Listen closely, {PLAYER}. This ancient art is Zanshin - the focused spirit. Parries and disciplined steel fill it; it never comes freely."},
                {"type": "dialogue", "speaker": "HERMIT TATSUYA", "portrait": "tatsuya", "emotion": "calm", "side": "right", "voice": "elder",
                 "text": "Spend one vessel of Focus [H] to mend your wounds, or save two to unleash a secret quick-draw [E] when the time comes."},
                {"type": "audio", "sfx": "assets/audio/sfx_unsheathe.wav"},
                {"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "calm", "side": "left", "voice": "hero",
                 "text": "I can feel it steadying my breath... I will not dishonor Father's name, or your lessons. Farewell, Master."},
                {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 0.75, "wait": True}
            ]
        },

        # Ch 1: Alleys
        "ch1_intro.json": make_intro_cutscene(
            "CHAPTER I", "RAIN-SOAKED BACK ALLEYS", "assets/audio/bgm_streets.wav", "assets/audio/sfx_rain.wav",
            "Kurokawa slums. Foot soldiers patrol these alleys for Goro Sato. Watch for gold glints to deflect their combos, and break guards with Heavy steel.",
            rain=0.9, lightning=True
        ),
        "ch1_boss.json": make_boss_cutscene(
            "GORO SATO", "goro", "boss", "boss_goro",
            "A stray ronin wandering into my alley with a toothpick? I'll crush your bones to powder!",
            "Heavy iron makes slow swings, Goro. Let's test your posture against real steel."
        ),
        "ch1_outro.json": make_outro_cutscene(
            "GORO SATO", "goro", "boss",
            "Gah... impossible... You cut right through my iron! Captain Jin at the Canal Docks will sink you in the harbor!",
            "Then the Canal Docks are next. Every lieutenant falls tonight."
        ),

        # Ch 2: Docks
        "ch2_intro.json": make_intro_cutscene(
            "CHAPTER II", "KUROKAWA CANAL DOCKS", "assets/audio/bgm_streets.wav", "assets/audio/sfx_rain.wav",
            "Yumi archers guard the elevated pier scaffolding. Deflect their arrows back with a timed Parry, or silence them from afar with Kunai!",
            rain=0.65
        ),
        "ch2_boss.json": make_boss_cutscene(
            "CAPTAIN JIN", "jin", "boss", "boss_jin",
            "You sliced through Goro's thugs and dodged our bows? Impressive - but no one crosses these docks alive!",
            "Your smugglers' harbor ends here, Jin. Draw your twin blades."
        ),
        "ch2_outro.json": make_outro_cutscene(
            "CAPTAIN JIN", "jin", "boss",
            "Urgh... you deflected even my kunai volleys... Kagero watches Higashi Night Market. She won't show mercy...",
            "Mercy was buried twelve years ago."
        ),

        # Ch 3: Market
        "ch3_intro.json": make_intro_cutscene(
            "CHAPTER III", "LANTERN-LIT MARKET STREETS", "assets/audio/bgm_streets.wav", "",
            "Dual-blade shinobi blink through lantern shadows, while matchlock gunners watch from the awnings. Listen for gunshots and interrupt with Kunai!",
            sakura=0.7
        ),
        "ch3_boss.json": make_boss_cutscene(
            "KAGERO HAYATE", "kagero", "boss", "boss_kagero",
            "Master Renjiro's little ghost! Let us see if your eyes can follow mist and twin fangs!",
            "You were there the night my father died. No shadows can hide you now."
        ),
        "ch3_outro.json": make_outro_cutscene(
            "KAGERO HAYATE", "kagero", "boss",
            "To parry even my blades in mid-blink... Cross the Bamboo Fog Ravine if you dare - Kuma Bo crushes all challengers.",
            "No brute stands between me and the Corrupted Dojo."
        ),

        # Ch 4: Bamboo Fog Ravine
        "ch4_intro.json": make_intro_cutscene(
            "CHAPTER IV", "BAMBOO FOG RAVINE", "assets/audio/bgm_dojo.wav", "assets/audio/sfx_rain.wav",
            "Armored O-Yoroi brutes guard the mountain bridges. Their RED-GLINT slams cannot be parried - dodge through with Shift/V and strike back!",
            rain=0.45, sakura=0.55
        ),
        "ch4_boss.json": make_boss_cutscene(
            "KUMA BO", "kuma", "boss", "boss_kuma",
            "ROOOAAAR! Little blades bounce off my bronze armor! One smash from my iron club and you drop into the mist!",
            "Big armor leaves big openings. Let's shatter that poise, Kuma.", "angry"
        ),
        "ch4_outro.json": make_outro_cutscene(
            "KUMA BO", "kuma", "boss",
            "Ugh... my armor... cracked cleanly in two... Sensei Daichi waits at your family's old Dojo...",
            "Daichi... I am coming home."
        ),

        # Ch 5: Corrupted Dojo
        "ch5_intro.json": make_intro_cutscene(
            "CHAPTER V", "THE CORRUPTED DOJO", "assets/audio/bgm_dojo.wav", "",
            "Our family crest torn down, replaced by Kurogane's crimson banner. Forgive them, Father - I will cleanse this hall.",
            ember=0.45
        ),
        "ch5_boss.json": make_boss_cutscene(
            "SENSEI DAICHI", "daichi", "elder", "boss_daichi",
            "So young {PLAYER} survived. Honorable ideals didn't save Master Renjiro. Power alone endures.",
            "You spat on every lesson he taught us! Show me the blade you traded your honor for, Daichi!", "calm"
        ),
        "ch5_outro.json": make_outro_cutscene(
            "SENSEI DAICHI", "daichi", "elder",
            "Heh... That stillness... Master Renjiro lives in your stance. Storm the Outer Fortress... end what I could not.",
            "Rest in peace, senior brother. Your blade is finally free."
        ),

        # Ch 6: Outer Fortress
        "ch6_intro.json": make_intro_cutscene(
            "CHAPTER VI", "OUTER FORTRESS SIEGE GATE", "assets/audio/bgm_dojo.wav", "assets/audio/sfx_rain.wav",
            "Iron spikes, burning braziers, and heavy crossfire guard the fortress walls. Use Air Plunge Slams and Shrines wisely.",
            rain=0.55, ember=0.75, lightning=True
        ),
        "ch6_boss.json": make_boss_cutscene(
            "TETSUO ODA", "tetsuo", "boss", "boss_tetsuo",
            "No lone ronin breaches these iron gates! My crimson odachi has shattered a hundred blades!",
            "Then let yours be the hundred-and-first. Open the gate!", "angry"
        ),
        "ch6_outro.json": make_outro_cutscene(
            "TETSUO ODA", "tetsuo", "boss",
            "Impossible... the gate warden falls... Only Lady Akane's Pagoda Guard stands before Lord Kurogane...",
            "Every wall is falling tonight."
        ),

        # Ch 7: Tenshu Pagoda Ascent
        "ch7_intro.json": make_intro_cutscene(
            "CHAPTER VII", "TENSHU PAGODA ASCENT", "assets/audio/bgm_boss.wav", "assets/audio/sfx_rain.wav",
            "The high storm ramparts above Kurokawa. Kurogane's elite Scarlet Guard awaits - every parry, kunai, and sword upgrade matters now!",
            rain=0.75, ember=0.8, lightning=True
        ),
        "ch7_boss.json": make_boss_cutscene(
            "LADY AKANE", "akane", "boss", "boss_akane",
            "You tore through Goro, Jin, Kagero, Kuma, Daichi, and Tetsuo... Yet you have never crossed blades with the Scarlet Viper!",
            "Step aside, Akane, or share the fate of your captains."
        ),
        "ch7_outro.json": make_outro_cutscene(
            "LADY AKANE", "akane", "boss",
            "Such terrifying focus... The Inner Sanctum doors stand open above... Go settle your blood debt with Lord Kurogane.",
            "Twelve years end at the summit."
        ),

        # Ch 8: Final Inner Sanctum
        "ch8_intro.json": make_intro_cutscene(
            "FINAL CHAPTER", "THE INNER SANCTUM", "assets/audio/bgm_flashback.wav", "assets/audio/sfx_rain.wav",
            "A blood moon hangs above the Tenshu throne hall. Twelve years of winter end tonight, Lord Kurogane.",
            rain=0.35, ember=0.9, lightning=True
        ),
        "ch8_boss.json": {
            "actions": [
                {"type": "letterbox", "ratio": 0.15, "duration": 0.4, "wait": True},
                {"type": "audio", "music": "assets/audio/bgm_boss.wav", "sfx": "assets/audio/sfx_unsheathe.wav"},
                {"type": "camera_pan", "target": "boss_kurogane", "duration": 0.9},
                {"type": "camera_zoom", "zoom": 1.32, "duration": 0.65, "wait": False},
                {"type": "weather", "lightning": True},
                {"type": "dialogue", "speaker": "LORD KUROGANE", "portrait": "kurogane", "emotion": "smirk", "side": "right", "voice": "boss",
                 "text": "Welcome, son of Renjiro. You carved through all seven of my captains - now face the storm that built this empire!"},
                {"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "angry", "side": "left", "voice": "hero",
                 "text": "You murdered my father in fire and rain. Tonight, your syndicate burns with you!"},
                {"type": "play_anim", "actor": "player", "anim": "iaijutsu_charge", "duration": 0.25, "wait": False},
                {"type": "camera_follow", "zoom": 1.0, "duration": 0.4},
                {"type": "letterbox", "ratio": 0.0, "duration": 0.35, "wait": True}
            ]
        },
        "ch8_boss_phase2.json": {
            "actions": [
                {"type": "letterbox", "ratio": 0.13, "duration": 0.25},
                {"type": "weather", "ember": 1.0, "lightning": True, "tint": [75, 10, 18, 45]},
                {"type": "camera_shake", "trauma": 0.75},
                {"type": "camera_pan", "target": "boss_kurogane", "duration": 0.45},
                {"type": "dialogue", "speaker": "LORD KUROGANE", "portrait": "kurogane", "emotion": "angry", "side": "right", "voice": "boss",
                 "text": "Enough! Witness the true wrath of Kurogane - crimson storm, sever his soul!", "autoAdvance": 1.5},
                {"type": "camera_follow", "zoom": 1.0, "duration": 0.3},
                {"type": "letterbox", "ratio": 0.0, "duration": 0.25, "wait": True}
            ]
        },
        "ch8_ending.json": {
            "actions": [
                {"type": "letterbox", "ratio": 0.15, "duration": 0.4, "wait": True},
                {"type": "audio", "music": "assets/audio/bgm_victory.wav", "ambient": ""},
                {"type": "weather", "rain": 0.0, "ember": 0.0, "sakura": 1.5, "tint": [255, 200, 210, 25]},
                {"type": "camera_pan", "target": "boss_kurogane", "duration": 0.7},
                {"type": "dialogue", "speaker": "LORD KUROGANE", "portrait": "kurogane", "emotion": "shocked", "side": "right", "voice": "boss",
                 "text": "Impossible... My blade... broken by a ghost of the past..."},
                {"type": "camera_pan", "target": "player", "duration": 0.7},
                {"type": "camera_zoom", "zoom": 1.35, "duration": 0.6, "wait": False},
                {"type": "dialogue", "speaker": "{PLAYER_UPPER}", "portrait": "kenji", "emotion": "calm", "side": "left", "voice": "hero",
                 "text": "The rain has stopped, Father. Your honor, and our name, are finally at peace."},
                {"type": "wait", "duration": 0.9},
                {"type": "fade", "alpha": 1.0, "color": [0, 0, 0], "duration": 1.0, "wait": True}
            ]
        }
    }

    for fname, data in cutscenes.items():
        write_json(os.path.join(CS_DIR, fname), data)


def build_chapters():
    for old in glob.glob(os.path.join(CH_DIR, "*.json")):
        os.remove(old)

    # 0. Prologue Flashback (100 cols = 1600 px)
    g0 = make_grid(100)
    put_str(g0, 12, 18, "=======")
    put_str(g0, 12, 42, "=======")
    put_str(g0, 11, 64, "=====")
    for lc in (10, 26, 44, 62, 78, 92):
        put_str(g0, 8, lc, "L")
    for fc in (14, 34, 54, 74, 88):
        put_str(g0, 14, fc, "F")
    write_json(os.path.join(CH_DIR, "prologue_flashback.json"), {
        "id": "prologue", "index": 0,
        "title": "PROLOGUE: NIGHT OF RED RAIN", "subtitle": "Takeda Estate - 12 Years Ago",
        "theme": "flashback", "music": "assets/audio/bgm_flashback.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.95, "sakura": 0.0, "ember": 0.7,
        "youngFlashback": True, "isTutorial": False,
        "playerSpawn": {"x": 64, "y": 216},
        "introCutscene": "data/cutscenes/prologue_intro.json",
        "bossCutscene": "data/cutscenes/prologue_tragedy.json",
        "outroCutscene": "", "nextChapter": "data/chapters/tutorial_dojo.json",
        "bossTriggerX": 1220, "arenaMinX": 1120, "arenaMaxX": 1560,
        "mapRows": rows_to_strings(g0),
        "spawns": [
            {"id": "renjiro", "type": "npc_renjiro", "x": 140, "y": 210, "facing": "left"},
            {"id": "fb_thug1", "type": "thug", "x": 480, "y": 210, "patrol": 48, "facing": "left"},
            {"id": "fb_thug2", "type": "thug", "x": 760, "y": 210, "patrol": 48, "facing": "left"},
            {"id": "fb_thug3", "type": "thug", "x": 1010, "y": 210, "patrol": 48, "facing": "left"},
            {"id": "boss_kurogane", "type": "boss_kurogane", "x": 1430, "y": 202, "facing": "left"}
        ]
    })

    # 1. Interactive Combat Tutorial Dojo (204 cols = 3264 px)
    # 1. Stage 1: Hermit's Dojo (4 Core Training Dolls + Blacksmith Shrine + Hermit Tatsuya!)
    gt = make_grid(176)
    put_str(gt, 12, 16, "======")
    put_str(gt, 12, 42, "======")
    put_str(gt, 11, 70, "=======")
    put_str(gt, 11, 96, "=======")
    put_str(gt, 14, 124, "S")  # Shrine before Hermit Tatsuya
    for pc in (28, 56, 84, 112, 138, 164):
        for pr in range(6, 15):
            put_str(gt, pr, pc, "P")
    for bc in (20, 48, 76, 104, 156):
        put_str(gt, 7, bc, "B")
    for fc in (60, 118, 128):
        put_str(gt, 14, fc, "F")
    write_json(os.path.join(CH_DIR, "tutorial_dojo.json"), {
        "id": "tutorial", "index": 1,
        "title": "TRAINING: HERMIT DOJO", "subtitle": "Way of the Blade",
        "theme": "dojo", "music": "assets/audio/bgm_dojo.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "", "rain": 0.0, "sakura": 0.85, "ember": 0.0,
        "youngFlashback": False, "isTutorial": True,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/tut_intro.json",
        "bossCutscene": "data/cutscenes/tut_boss.json",
        "outroCutscene": "data/cutscenes/tut_outro.json",
        "nextChapter": "data/chapters/ch1_alleys.json",
        "bossTriggerX": 2160, "arenaMinX": 2080, "arenaMaxX": 2784,
        "mapRows": rows_to_strings(gt),
        "spawns": [
            {"id": "doll_1", "type": "doll_combo", "x": 340, "y": 210, "patrol": 16, "facing": "left"},
            {"id": "doll_2", "type": "doll_guard", "x": 720, "y": 210, "patrol": 16, "facing": "left"},
            {"id": "doll_3", "type": "doll_parry", "x": 1140, "y": 210, "patrol": 16, "facing": "left"},
            {"id": "doll_4", "type": "doll_unblockable", "x": 1560, "y": 210, "patrol": 16, "facing": "left"},
            {"id": "boss_tatsuya", "type": "boss_tatsuya", "x": 2480, "y": 202, "facing": "left"}
        ],
        "tutorials": []
    })

    # Helper to build long 175-205 col chapters
    def make_long_level(cols, shrines, plats, hazards, lanterns, banners, pillars, braziers):
        g = make_grid(cols)
        for r, c, s in plats:
            put_str(g, r, c, s)
        for r, c, s in hazards:
            put_str(g, r, c, s)
        for sc in shrines:
            put_str(g, 14, sc, "S")
        for lc in lanterns:
            put_str(g, 7, lc, "L")
        for bc in banners:
            put_str(g, 8, bc, "B")
        for pc in pillars:
            for pr in range(6, 15):
                put_str(g, pr, pc, "P")
        for fc in braziers:
            put_str(g, 14, fc, "F")
        return rows_to_strings(g)

    # 2. Ch I: Rain-Soaked Back Alleys (176 cols = 2816 px)
    write_json(os.path.join(CH_DIR, "ch1_alleys.json"), {
        "id": "ch1", "index": 2,
        "title": "CH I: RAIN-SOAKED BACK ALLEYS", "subtitle": "Kurokawa Slums",
        "theme": "alley", "music": "assets/audio/bgm_streets.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.9, "sakura": 0.0, "ember": 0.0,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch1_intro.json",
        "bossCutscene": "data/cutscenes/ch1_boss.json",
        "outroCutscene": "data/cutscenes/ch1_outro.json",
        "nextChapter": "data/chapters/ch2_docks.json",
        "bossTriggerX": 2220, "arenaMinX": 2120, "arenaMaxX": 2784,
        "mapRows": make_long_level(
            176, shrines=[66, 128],
            plats=[(12, 16, "======"), (14, 30, "CC"), (13, 33, "===="), (11, 38, "======="), (12, 54, "======"),
                   (13, 73, "===="), (11, 78, "======="), (12, 96, "======="), (11, 114, "======")],
            hazards=[], lanterns=[10, 26, 44, 62, 82, 102, 122, 148, 168],
            banners=[18, 50, 90, 138], pillars=[], braziers=[]
        ),
        "spawns": [
            {"id": "c1_t1", "type": "thug", "x": 320, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c1_t2", "type": "thug", "x": 680, "y": 210, "patrol": 64, "facing": "left"},
            {"id": "c1_a1", "type": "archer", "x": 650, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c1_t3", "type": "thug", "x": 920, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c1_t4", "type": "thug", "x": 1280, "y": 210, "patrol": 64, "facing": "left"},
            {"id": "c1_a2", "type": "archer", "x": 1300, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c1_t5", "type": "thug", "x": 1620, "y": 210, "patrol": 64, "facing": "left"},
            {"id": "c1_t6", "type": "thug", "x": 1900, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "boss_goro", "type": "boss_goro", "x": 2540, "y": 202, "facing": "left"}
        ]
    })

    # 3. Ch II: Kurokawa Canal Docks (180 cols = 2880 px) - Yumi Archers & Kunai Focus
    write_json(os.path.join(CH_DIR, "ch2_docks.json"), {
        "id": "ch2", "index": 3,
        "title": "CH II: KUROKAWA CANAL DOCKS", "subtitle": "Harbor Warehouses",
        "theme": "docks", "music": "assets/audio/bgm_streets.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.65, "sakura": 0.0, "ember": 0.0,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch2_intro.json",
        "bossCutscene": "data/cutscenes/ch2_boss.json",
        "outroCutscene": "data/cutscenes/ch2_outro.json",
        "nextChapter": "data/chapters/ch3_market.json",
        "bossTriggerX": 2280, "arenaMinX": 2180, "arenaMaxX": 2848,
        "mapRows": make_long_level(
            180, shrines=[68, 132],
            plats=[(12, 18, "======"), (11, 32, "======="), (12, 48, "======"),
                   (11, 76, "========"), (12, 86, "====="), (10, 92, "======"), (13, 105, "===="), (11, 110, "========")],
            hazards=[(14, 34, "^^^"), (14, 94, "^^^")],
            lanterns=[12, 28, 44, 62, 82, 102, 124, 152, 170],
            banners=[22, 72, 140], pillars=[], braziers=[]
        ),
        "spawns": [
            {"id": "c2_a1", "type": "archer", "x": 550, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c2_t1", "type": "thug", "x": 620, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c2_a2", "type": "archer", "x": 820, "y": 162, "patrol": 20, "facing": "left"},
            {"id": "c2_t2", "type": "thug", "x": 1260, "y": 210, "patrol": 64, "facing": "left"},
            {"id": "c2_a3", "type": "archer", "x": 1480, "y": 130, "patrol": 24, "facing": "left"},
            {"id": "c2_t3", "type": "thug", "x": 1760, "y": 210, "patrol": 60, "facing": "left"},
            {"id": "c2_a4", "type": "archer", "x": 1820, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "boss_jin", "type": "boss_jin", "x": 2600, "y": 202, "facing": "left"}
        ]
    })

    # 4. Ch III: Lantern-Lit Market Streets (188 cols = 3008 px) - Assassins & Gunners
    write_json(os.path.join(CH_DIR, "ch3_market.json"), {
        "id": "ch3", "index": 4,
        "title": "CH III: LANTERN-LIT MARKET", "subtitle": "Higashi Night Market",
        "theme": "market", "music": "assets/audio/bgm_streets.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "", "rain": 0.0, "sakura": 0.7, "ember": 0.0,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch3_intro.json",
        "bossCutscene": "data/cutscenes/ch3_boss.json",
        "outroCutscene": "data/cutscenes/ch3_outro.json",
        "nextChapter": "data/chapters/ch4_ravine.json",
        "bossTriggerX": 2400, "arenaMinX": 2300, "arenaMaxX": 2976,
        "mapRows": make_long_level(
            188, shrines=[70, 140],
            plats=[(12, 16, "========"), (12, 27, "======"), (10, 34, "======="), (12, 50, "========"),
                   (13, 73, "===="), (11, 78, "======="), (12, 90, "====="), (9, 96, "======"), (11, 114, "========")],
            hazards=[], lanterns=list(range(6, 184, 10)),
            banners=[24, 62, 104, 148], pillars=[], braziers=[]
        ),
        "spawns": [
            {"id": "c3_t1", "type": "thug", "x": 330, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c3_g1", "type": "gunner", "x": 580, "y": 130, "patrol": 22, "facing": "left"},
            {"id": "c3_as1", "type": "assassin", "x": 820, "y": 212, "patrol": 64, "facing": "left"},
            {"id": "c3_g2", "type": "gunner", "x": 1290, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c3_as2", "type": "assassin", "x": 1560, "y": 212, "patrol": 64, "facing": "left"},
            {"id": "c3_t2", "type": "thug", "x": 1860, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c3_as3", "type": "assassin", "x": 1950, "y": 212, "patrol": 56, "facing": "left"},
            {"id": "boss_kagero", "type": "boss_kagero", "x": 2720, "y": 202, "facing": "left"}
        ]
    })

    # 5. Ch IV: Bamboo Fog Ravine (188 cols = 3008 px) - Armored Brutes & Red Unblockables
    write_json(os.path.join(CH_DIR, "ch4_ravine.json"), {
        "id": "ch4", "index": 5,
        "title": "CH IV: BAMBOO FOG RAVINE", "subtitle": "Misty Mountain Pass",
        "theme": "ravine", "music": "assets/audio/bgm_dojo.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.45, "sakura": 0.55, "ember": 0.0,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch4_intro.json",
        "bossCutscene": "data/cutscenes/ch4_boss.json",
        "outroCutscene": "data/cutscenes/ch4_outro.json",
        "nextChapter": "data/chapters/ch5_dojo.json",
        "bossTriggerX": 2400, "arenaMinX": 2300, "arenaMaxX": 2976,
        "mapRows": make_long_level(
            188, shrines=[70, 140],
            plats=[(12, 22, "======"), (13, 39, "===="), (11, 44, "======="), (12, 82, "======="),
                   (12, 95, "====="), (10, 102, "======"), (12, 120, "=======")],
            hazards=[(14, 23, "^^^^"), (14, 103, "^^^^")],
            lanterns=[14, 38, 66, 94, 134, 162], banners=[30, 88, 146], pillars=[], braziers=[]
        ),
        "spawns": [
            {"id": "c4_b1", "type": "brute", "x": 520, "y": 202, "patrol": 48, "facing": "left"},
            {"id": "c4_a1", "type": "archer", "x": 750, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c4_t1", "type": "thug", "x": 960, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c4_b2", "type": "brute", "x": 1360, "y": 202, "patrol": 48, "facing": "left"},
            {"id": "c4_as1", "type": "assassin", "x": 1680, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c4_b3", "type": "brute", "x": 1980, "y": 202, "patrol": 48, "facing": "left"},
            {"id": "boss_kuma", "type": "boss_kuma", "x": 2720, "y": 202, "facing": "left"}
        ]
    })

    # 6. Ch V: The Corrupted Dojo (192 cols = 3072 px)
    write_json(os.path.join(CH_DIR, "ch5_dojo.json"), {
        "id": "ch5", "index": 6,
        "title": "CH V: THE CORRUPTED DOJO", "subtitle": "Takeda Shadow Hall",
        "theme": "dojo", "music": "assets/audio/bgm_dojo.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "", "rain": 0.0, "sakura": 0.0, "ember": 0.45,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch5_intro.json",
        "bossCutscene": "data/cutscenes/ch5_boss.json",
        "outroCutscene": "data/cutscenes/ch5_outro.json",
        "nextChapter": "data/chapters/ch6_fortress.json",
        "bossTriggerX": 2460, "arenaMinX": 2360, "arenaMaxX": 3040,
        "mapRows": make_long_level(
            192, shrines=[72, 144],
            plats=[(12, 18, "======="), (11, 36, "========"), (12, 56, "======="),
                   (11, 86, "======="), (11, 114, "========")],
            hazards=[], lanterns=[],
            banners=[22, 42, 64, 96, 128, 164],
            pillars=[12, 32, 52, 76, 106, 136, 156, 182],
            braziers=[26, 68, 118, 148]
        ),
        "spawns": [
            {"id": "c5_t1", "type": "thug", "x": 340, "y": 210, "patrol": 56, "facing": "left"},
            {"id": "c5_b1", "type": "brute", "x": 620, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c5_g1", "type": "gunner", "x": 640, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c5_as1", "type": "assassin", "x": 960, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c5_b2", "type": "brute", "x": 1420, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c5_as2", "type": "assassin", "x": 1820, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c5_g2", "type": "gunner", "x": 1880, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "boss_daichi", "type": "boss_daichi", "x": 2780, "y": 202, "facing": "left"}
        ]
    })

    # 7. Ch VI: Outer Fortress Siege Gate (198 cols = 3168 px)
    write_json(os.path.join(CH_DIR, "ch6_fortress.json"), {
        "id": "ch6", "index": 7,
        "title": "CH VI: OUTER FORTRESS GATE", "subtitle": "Kurogane Palisade",
        "theme": "fortress", "music": "assets/audio/bgm_dojo.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.55, "sakura": 0.0, "ember": 0.75,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch6_intro.json",
        "bossCutscene": "data/cutscenes/ch6_boss.json",
        "outroCutscene": "data/cutscenes/ch6_outro.json",
        "nextChapter": "data/chapters/ch7_pagoda.json",
        "bossTriggerX": 2540, "arenaMinX": 2440, "arenaMaxX": 3136,
        "mapRows": make_long_level(
            198, shrines=[74, 148],
            plats=[(12, 23, "======"), (11, 42, "======="), (12, 58, "======"),
                   (11, 86, "======="), (12, 108, "======"), (11, 128, "=======")],
            hazards=[(14, 24, "^^^^"), (14, 50, "~~~"), (14, 110, "^^^^"), (14, 136, "~~~")],
            lanterns=[10, 32, 56, 82, 116, 144, 170], banners=[20, 94, 166],
            pillars=[], braziers=[16, 40, 70, 98, 126, 188]
        ),
        "spawns": [
            {"id": "c6_a1", "type": "archer", "x": 420, "y": 162, "patrol": 20, "facing": "left"},
            {"id": "c6_b1", "type": "brute", "x": 600, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c6_g1", "type": "gunner", "x": 720, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c6_as1", "type": "assassin", "x": 1000, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c6_b2", "type": "brute", "x": 1420, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c6_g2", "type": "gunner", "x": 1440, "y": 146, "patrol": 24, "facing": "left"},
            {"id": "c6_as2", "type": "assassin", "x": 1920, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c6_b3", "type": "brute", "x": 2140, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "boss_tetsuo", "type": "boss_tetsuo", "x": 2860, "y": 202, "facing": "left"}
        ]
    })

    # 8. Ch VII: Tenshu Pagoda Ascent (198 cols = 3168 px)
    write_json(os.path.join(CH_DIR, "ch7_pagoda.json"), {
        "id": "ch7", "index": 8,
        "title": "CH VII: TENSHU PAGODA ASCENT", "subtitle": "Storm Ramparts",
        "theme": "pagoda", "music": "assets/audio/bgm_boss.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.75, "sakura": 0.0, "ember": 0.8,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch7_intro.json",
        "bossCutscene": "data/cutscenes/ch7_boss.json",
        "outroCutscene": "data/cutscenes/ch7_outro.json",
        "nextChapter": "data/chapters/ch8_sanctum.json",
        "bossTriggerX": 2540, "arenaMinX": 2440, "arenaMaxX": 3136,
        "mapRows": make_long_level(
            198, shrines=[74, 148],
            plats=[(12, 20, "======"), (12, 31, "======"), (10, 38, "======="), (12, 56, "======="),
                   (11, 86, "======="), (12, 101, "======"), (9, 108, "======"), (11, 126, "=======")],
            hazards=[(14, 42, "^^^"), (14, 114, "~~~")],
            lanterns=[14, 48, 84, 118, 154, 174], banners=[26, 66, 100, 140],
            pillars=[], braziers=[18, 62, 134, 190]
        ),
        "spawns": [
            {"id": "c7_as1", "type": "assassin", "x": 380, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c7_g1", "type": "gunner", "x": 640, "y": 130, "patrol": 24, "facing": "left"},
            {"id": "c7_b1", "type": "brute", "x": 860, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c7_as2", "type": "assassin", "x": 1440, "y": 212, "patrol": 64, "facing": "left"},
            {"id": "c7_g2", "type": "gunner", "x": 1760, "y": 114, "patrol": 22, "facing": "left"},
            {"id": "c7_b2", "type": "brute", "x": 1840, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c7_as3", "type": "assassin", "x": 2120, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "boss_akane", "type": "boss_akane", "x": 2860, "y": 202, "facing": "left"}
        ]
    })

    # 9. Final Ch VIII: The Inner Sanctum (168 cols = 2688 px)
    write_json(os.path.join(CH_DIR, "ch8_sanctum.json"), {
        "id": "ch8", "index": 9,
        "title": "FINAL CH VIII: INNER SANCTUM", "subtitle": "Tenshu Throne Hall",
        "theme": "sanctum", "music": "assets/audio/bgm_flashback.wav", "bossMusic": "assets/audio/bgm_boss.wav",
        "ambient": "assets/audio/sfx_rain.wav", "rain": 0.35, "sakura": 0.0, "ember": 0.9,
        "playerSpawn": {"x": 56, "y": 210},
        "introCutscene": "data/cutscenes/ch8_intro.json",
        "bossCutscene": "data/cutscenes/ch8_boss.json",
        "midBossCutscene": "data/cutscenes/ch8_boss_phase2.json",
        "outroCutscene": "data/cutscenes/ch8_ending.json",
        "nextChapter": "",
        "bossTriggerX": 1960, "arenaMinX": 1860, "arenaMaxX": 2656,
        "mapRows": make_long_level(
            168, shrines=[52, 112],
            plats=[(12, 18, "======"), (11, 36, "======"), (11, 68, "======"),
                   (11, 90, "======")],
            hazards=[], lanterns=[],
            banners=[22, 42, 74, 98, 136, 156],
            pillars=[14, 32, 48, 64, 84, 106, 126, 144, 160],
            braziers=[56, 116, 162]
        ),
        "spawns": [
            {"id": "c8_as1", "type": "assassin", "x": 380, "y": 212, "patrol": 56, "facing": "left"},
            {"id": "c8_b1", "type": "brute", "x": 640, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c8_g1", "type": "gunner", "x": 610, "y": 146, "patrol": 22, "facing": "left"},
            {"id": "c8_as2", "type": "assassin", "x": 1160, "y": 212, "patrol": 60, "facing": "left"},
            {"id": "c8_b2", "type": "brute", "x": 1480, "y": 202, "patrol": 44, "facing": "left"},
            {"id": "c8_g2", "type": "gunner", "x": 1470, "y": 146, "patrol": 22, "facing": "left"},
            {"id": "boss_kurogane", "type": "boss_kurogane", "x": 2360, "y": 202, "facing": "left"}
        ]
    })


def main():
    build_cutscenes()
    build_chapters()
    print("Generated 10-stage campaign chapters and all cutscene scripts!")


if __name__ == "__main__":
    main()
