"""Synthesized retro 16-bit Japanese pentatonic BGM loops and tactical combat SFX."""
import math
import random
import struct
import wave

SR = 22050


def save_wav(path: str, samples, gain=0.75):
    peak = max((abs(s) for s in samples), default=1.0)
    if peak < 1e-6:
        peak = 1.0
    scale = (32767.0 * gain) / peak
    pcm = bytearray(len(samples) * 2)
    for i, s in enumerate(samples):
        v = max(-32767, min(32767, int(s * scale)))
        struct.pack_into("<h", pcm, i * 2, v)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(bytes(pcm))


def midi_to_hz(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))


def karplus_pluck(freq: float, dur: float, brightness=0.5, rng=None):
    if rng is None:
        rng = random.Random(1)
    n = int(SR * dur)
    delay = max(2, int(SR / freq))
    buf = [rng.uniform(-1.0, 1.0) for _ in range(delay)]
    out = [0.0] * n
    prev = 0.0
    decay = 0.994 - (1.0 - brightness) * 0.012
    for i in range(n):
        idx = i % delay
        nxt = buf[(idx + 1) % delay]
        val = 0.5 * (buf[idx] + nxt) * decay
        lp = prev * 0.35 + val * 0.65
        prev = lp
        buf[idx] = val
        out[i] = lp
    return out


def taiko_hit(dur=0.45, base_hz=92.0):
    n = int(SR * dur)
    out = [0.0] * n
    phase = 0.0
    rng = random.Random(7)
    for i in range(n):
        t = i / SR
        f = base_hz * (1.0 + 1.4 * math.exp(-t * 28.0))
        phase += 2.0 * math.pi * f / SR
        env = math.exp(-t * 8.0)
        stick = (rng.uniform(-1, 1) * math.exp(-t * 75.0)) * 0.55
        body = math.sin(phase) * env
        out[i] = math.tanh((body + stick) * 1.4)
    return out


def flute_note(freq: float, dur: float, amp=0.5):
    n = int(SR * dur)
    out = [0.0] * n
    rng = random.Random(int(freq * 10))
    for i in range(n):
        t = i / SR
        vib = 1.0 + 0.012 * math.sin(2.0 * math.pi * 5.2 * t) * min(1.0, t * 4.0)
        att = min(1.0, t / 0.07)
        rel = min(1.0, max(0.0, (dur - t) / 0.08))
        env = att * rel
        tone = math.sin(2.0 * math.pi * freq * vib * t) + 0.22 * math.sin(4.0 * math.pi * freq * vib * t)
        breath = rng.uniform(-0.14, 0.14)
        out[i] = (tone + breath) * env * amp
    return out


def mix_into(dst, src, offset_sec: float, vol=1.0):
    start = int(offset_sec * SR)
    total = len(dst)
    for i, s in enumerate(src):
        idx = (start + i) % total
        dst[idx] += s * vol


def generate_bgm(audio_dir: str):
    rng = random.Random(101)
    # In-sen pentatonic scale in D: D3(50), Eb3(51), G3(55), A3(57), C4(60), D4(62), Eb4(63), G4(67), A4(69), C5(72), D5(74)

    # 1. Title Theme (8.0s loop)
    dur = 8.0
    buf = [0.0] * int(SR * dur)
    melody = [(0.0, 62, 1.4), (1.5, 63, 0.8), (2.4, 67, 1.4), (4.0, 69, 1.0), (5.2, 67, 0.8), (6.1, 63, 1.5)]
    for t, m, d in melody:
        mix_into(buf, flute_note(midi_to_hz(m), d, 0.45), t, 0.9)
    for i in range(16):
        note = [50, 57, 55, 51][i % 4]
        mix_into(buf, karplus_pluck(midi_to_hz(note), 0.75, 0.35, rng), i * 0.5, 0.45)
    mix_into(buf, taiko_hit(0.6, 72.0), 0.0, 0.6)
    mix_into(buf, taiko_hit(0.6, 72.0), 4.0, 0.55)
    save_wav(f"{audio_dir}/bgm_title.wav", buf, 0.65)

    # 2. Flashback Somber Theme (8.0s loop)
    buf = [0.0] * int(SR * dur)
    fb_notes = [(0.0, 62, 1.8), (2.0, 60, 1.4), (3.8, 57, 1.6), (5.8, 55, 1.8)]
    for t, m, d in fb_notes:
        mix_into(buf, flute_note(midi_to_hz(m), d, 0.38), t, 0.85)
    for i in range(8):
        mix_into(buf, karplus_pluck(midi_to_hz([50, 51, 55, 50][i % 4]), 0.9, 0.25, rng), i * 1.0, 0.4)
    save_wav(f"{audio_dir}/bgm_flashback.wav", buf, 0.6)

    # 3. Combat Streets (6.4s driving 150 BPM loop)
    dur = 6.4
    step = 0.2
    buf = [0.0] * int(SR * dur)
    shamisen_pat = [50, 50, 57, 50, 55, 50, 51, 57, 50, 50, 60, 57, 55, 51, 50, 57]
    for i in range(32):
        m = shamisen_pat[i % len(shamisen_pat)]
        mix_into(buf, karplus_pluck(midi_to_hz(m), 0.28, 0.72, rng), i * step, 0.55)
        if i % 4 == 0:
            mix_into(buf, taiko_hit(0.35, 88.0), i * step, 0.75)
        elif i % 4 == 2:
            mix_into(buf, taiko_hit(0.22, 140.0), i * step, 0.4)
    lead = [(0.0, 62, 0.6), (0.8, 67, 0.6), (1.6, 69, 0.8), (2.6, 67, 0.5),
            (3.2, 63, 0.7), (4.2, 62, 0.6), (5.0, 60, 0.6), (5.6, 62, 0.7)]
    for t, m, d in lead:
        mix_into(buf, flute_note(midi_to_hz(m), d, 0.4), t, 0.75)
    save_wav(f"{audio_dir}/bgm_streets.wav", buf, 0.68)

    # 4. Combat Dojo / Fortress (6.4s)
    buf = [0.0] * int(SR * dur)
    dojo_pat = [45, 52, 50, 45, 53, 52, 50, 48]
    for i in range(32):
        m = dojo_pat[i % len(dojo_pat)]
        mix_into(buf, karplus_pluck(midi_to_hz(m), 0.3, 0.65, rng), i * step, 0.6)
        if i % 2 == 0:
            mix_into(buf, taiko_hit(0.3, 76.0 if i % 4 == 0 else 125.0), i * step, 0.7)
    for t, m, d in [(0.0, 64, 0.9), (1.2, 65, 0.7), (2.2, 69, 0.9), (3.6, 64, 1.0), (5.0, 62, 1.1)]:
        mix_into(buf, flute_note(midi_to_hz(m), d, 0.38), t, 0.75)
    save_wav(f"{audio_dir}/bgm_dojo.wav", buf, 0.68)

    # 5. Boss Showdown (4.8s intense loop)
    dur = 4.8
    step = 0.15
    buf = [0.0] * int(SR * dur)
    boss_pat = [50, 62, 51, 63, 50, 62, 57, 69, 50, 62, 55, 67, 51, 55, 57, 60]
    for i in range(32):
        m = boss_pat[i % len(boss_pat)]
        mix_into(buf, karplus_pluck(midi_to_hz(m), 0.24, 0.85, rng), i * step, 0.6)
        if i % 4 == 0 or i % 8 == 6:
            mix_into(buf, taiko_hit(0.3, 82.0), i * step, 0.85)
        elif i % 2 == 1:
            mix_into(buf, taiko_hit(0.15, 165.0), i * step, 0.4)
    for t, m, d in [(0.0, 74, 0.6), (0.9, 75, 0.6), (1.8, 79, 0.9), (3.0, 74, 0.6), (3.9, 72, 0.8)]:
        mix_into(buf, flute_note(midi_to_hz(m), d, 0.35), t, 0.75)
    save_wav(f"{audio_dir}/bgm_boss.wav", buf, 0.7)

    # 6. Victory / Epilogue (6.0s loop)
    dur = 6.0
    buf = [0.0] * int(SR * dur)
    for i, m in enumerate([62, 64, 67, 69, 74, 69, 67, 64]):
        mix_into(buf, karplus_pluck(midi_to_hz(m), 1.1, 0.4, rng), i * 0.75, 0.55)
    mix_into(buf, flute_note(midi_to_hz(74), 2.5, 0.45), 0.2, 0.8)
    mix_into(buf, flute_note(midi_to_hz(69), 2.5, 0.42), 3.1, 0.8)
    save_wav(f"{audio_dir}/bgm_victory.wav", buf, 0.62)


def generate_sfx(audio_dir: str):
    rng = random.Random(999)

    def whoosh(dur, f_hi, f_lo, sharp=1.0):
        n = int(SR * dur)
        out = [0.0] * n
        lp = 0.0
        for i in range(n):
            t = i / SR
            env = math.sin(math.pi * (t / dur)) ** 0.7
            noise = rng.uniform(-1.0, 1.0)
            alpha = max(0.05, min(0.95, (f_lo + (f_hi - f_lo) * (1.0 - t / dur)) / SR * 4.0))
            lp = lp + alpha * (noise - lp)
            tone = math.sin(2.0 * math.pi * (420 * (1.0 - t / dur) + 120) * t) * 0.25 * sharp
            out[i] = (lp + tone) * env
        return out

    save_wav(f"{audio_dir}/sfx_slash1.wav", whoosh(0.14, 3400, 700, 0.8), 0.75)
    save_wav(f"{audio_dir}/sfx_slash2.wav", whoosh(0.15, 3800, 900, 1.0), 0.75)
    save_wav(f"{audio_dir}/sfx_slash_heavy.wav", whoosh(0.28, 2600, 320, 1.4), 0.82)

    # Metallic Parry Clang (inharmonic steel partials + bright ping!)
    def metallic(dur, freqs, decay_rate=9.0):
        n = int(SR * dur)
        out = [0.0] * n
        for i in range(n):
            t = i / SR
            env = math.exp(-t * decay_rate)
            hit_crack = rng.uniform(-1, 1) * math.exp(-t * 95.0) * 0.9
            ring = sum(math.sin(2.0 * math.pi * f * t) / (idx + 1) for idx, f in enumerate(freqs))
            out[i] = (ring * env + hit_crack)
        return out

    save_wav(f"{audio_dir}/sfx_parry.wav", metallic(0.55, [1180, 1890, 2740, 4120], 6.5), 0.88)
    save_wav(f"{audio_dir}/sfx_block.wav", metallic(0.22, [680, 1140, 1780], 14.0), 0.78)
    save_wav(f"{audio_dir}/sfx_unsheathe.wav", metallic(0.32, [2200, 3350, 4900], 9.0), 0.72)

    # Guard Break
    gb = [a + b * 0.6 for a, b in zip(taiko_hit(0.35, 95), metallic(0.35, [420, 710, 1080], 8.0))]
    save_wav(f"{audio_dir}/sfx_guard_break.wav", gb, 0.85)

    # Hit Flesh
    n = int(SR * 0.18)
    hit = [math.sin(2 * math.pi * (170 * math.exp(-i / SR * 18)) * (i / SR)) * math.exp(-i / SR * 22)
           + rng.uniform(-0.8, 0.8) * math.exp(-i / SR * 40) for i in range(n)]
    save_wav(f"{audio_dir}/sfx_hit.wav", hit, 0.85)

    # Execution Finisher (dramatic low boom + steel slice + shimmer)
    ex = [a + b * 0.7 for a, b in zip(taiko_hit(0.6, 65), metallic(0.6, [980, 1960, 3150], 5.0))]
    save_wav(f"{audio_dir}/sfx_execution.wav", ex, 0.9)

    # Iaijutsu Charge & Dash
    n = int(SR * 0.25)
    ch = [math.sin(2 * math.pi * (800 + 1800 * (i / n)) * (i / SR)) * math.sin(math.pi * i / n) for i in range(n)]
    save_wav(f"{audio_dir}/sfx_iaijutsu_charge.wav", ch, 0.7)
    save_wav(f"{audio_dir}/sfx_iaijutsu_dash.wav", whoosh(0.24, 5200, 800, 1.5), 0.85)

    # Dash, Jump, Land
    save_wav(f"{audio_dir}/sfx_dash.wav", whoosh(0.14, 2100, 500, 0.2), 0.65)
    n = int(SR * 0.12)
    jmp = [math.sin(2 * math.pi * (240 + 380 * (i / n)) * (i / SR)) * (1.0 - i / n) for i in range(n)]
    save_wav(f"{audio_dir}/sfx_jump.wav", jmp, 0.55)
    save_wav(f"{audio_dir}/sfx_land.wav", taiko_hit(0.14, 110.0), 0.5)

    # Telegraph glint & unblockable danger
    save_wav(f"{audio_dir}/sfx_glint.wav", metallic(0.22, [2150, 3225], 13.0), 0.65)
    n = int(SR * 0.3)
    dng = [math.sin(2 * math.pi * 440 * (i / SR)) * (1.0 if (i // 1100) % 2 == 0 else 0.4) * math.exp(-i / SR * 5.0)
           for i in range(n)]
    save_wav(f"{audio_dir}/sfx_danger.wav", dng, 0.72)

    # Bow & Matchlock Gun
    save_wav(f"{audio_dir}/sfx_bow.wav", whoosh(0.15, 2800, 1100, 0.6), 0.68)
    n = int(SR * 0.32)
    gun = [rng.uniform(-1, 1) * math.exp(-i / SR * 16.0) + math.sin(2 * math.pi * 110 * (i / SR)) * math.exp(-i / SR * 22.0)
           for i in range(n)]
    save_wav(f"{audio_dir}/sfx_gun.wav", gun, 0.88)

    # Thunder & Rain ambient loop
    n = int(SR * 1.4)
    th = []
    lp = 0.0
    for i in range(n):
        t = i / SR
        lp = lp * 0.92 + rng.uniform(-1, 1) * 0.08
        th.append(lp * math.exp(-t * 2.1) * 2.2)
    save_wav(f"{audio_dir}/sfx_thunder.wav", th, 0.85)

    n = int(SR * 2.0)
    rain = []
    lp = 0.0
    for i in range(n):
        lp = lp * 0.65 + rng.uniform(-1, 1) * 0.35
        rain.append(lp * 0.4)
    save_wav(f"{audio_dir}/sfx_rain.wav", rain, 0.35)

    # Voice Blips & UI
    def blip(freq):
        n_b = int(SR * 0.055)
        return [math.sin(2 * math.pi * freq * (i / SR)) * math.sin(math.pi * i / n_b) for i in range(n_b)]

    save_wav(f"{audio_dir}/sfx_blip_hero.wav", blip(310.0), 0.45)
    save_wav(f"{audio_dir}/sfx_blip_boss.wav", blip(185.0), 0.48)
    save_wav(f"{audio_dir}/sfx_blip_elder.wav", blip(240.0), 0.45)
    save_wav(f"{audio_dir}/sfx_ui_move.wav", blip(540.0), 0.4)
    save_wav(f"{audio_dir}/sfx_ui_confirm.wav", metallic(0.18, [880, 1320], 12.0), 0.55)

    # Heal chime
    n = int(SR * 0.4)
    hl = [(math.sin(2 * math.pi * 660 * (i / SR)) + math.sin(2 * math.pi * 990 * (i / SR))) * math.exp(-i / SR * 6.0)
          for i in range(n)]
    save_wav(f"{audio_dir}/sfx_heal.wav", hl, 0.65)
