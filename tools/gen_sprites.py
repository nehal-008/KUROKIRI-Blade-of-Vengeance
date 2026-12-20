"""Articulated pixel-art sprite sheet, effects, and animated portrait generator."""
import math
from pixel_core import Canvas, rgba, OUTLINE, TRANSPARENT


def draw_katana(c: Canvas, hx: float, hy: float, angle_deg: float, length: float,
                blade_col, edge_col, tsuba_col, hilt_col, width=1.6):
    rad = math.radians(angle_deg)
    dx, dy = math.cos(rad), math.sin(rad)
    px, py = -dy, dx
    # Hilt behind hand
    c.line(hx - dx * 4, hy - dy * 4, hx, hy, hilt_col, 2)
    # Tsuba guard
    c.line(hx - px * 2, hy - py * 2, hx + px * 2, hy + py * 2, tsuba_col, 1)
    # Blade spine + gleaming edge
    tip_x = hx + dx * length
    tip_y = hy + dy * length
    c.line(hx + dx, hy + dy, tip_x, tip_y, blade_col, width)
    c.line(hx + dx + px * 0.7, hy + dy + py * 0.7, tip_x + px * 0.4, tip_y + py * 0.4, edge_col, 1)


def draw_slash_arc(c: Canvas, cx: float, cy: float, r: float, a0: float, a1: float,
                   col_main, col_core, thickness: float = 4.0):
    steps = 28
    for i in range(steps + 1):
        t = i / steps
        ang = math.radians(a0 + (a1 - a0) * t)
        taper = math.sin(t * math.pi)
        w = max(1.0, thickness * taper)
        x = cx + math.cos(ang) * r
        y = cy + math.sin(ang) * r
        c.circle(x, y, w * 0.55, col_main)
        if taper > 0.35:
            x2 = cx + math.cos(ang) * (r + 1.0)
            y2 = cy + math.sin(ang) * (r + 1.0)
            c.circle(x2, y2, max(0.7, w * 0.28), col_core)


def draw_samurai_pose(cell_w, cell_h, cfg, pose):
    """Render one frame of a humanoid samurai/warrior in a crisp pixel canvas."""
    c = Canvas(cell_w, cell_h)
    cx = cell_w // 2 + pose.get("ox", 0)
    fy = cell_h - 3 + pose.get("oy", 0)

    scale = cfg.get("scale", 1.0)
    bulk = cfg.get("bulk", 1.0)
    lean = pose.get("lean", 0.0)
    crouch = pose.get("crouch", 0.0)

    torso_h = (11.0 - crouch * 3.0) * scale
    leg_h = (10.0 - crouch * 2.5) * scale
    hip_y = fy - leg_h
    sh_y = hip_y - torso_h
    head_y = sh_y - 4.5 * scale

    hip_x = cx
    sh_x = cx + lean * 3.0 * scale
    head_x = sh_x + lean * 1.5 * scale

    # Garrison back-banner (sashimono) behind torso
    if cfg.get("sashimono"):
        sway = max(-4.0, min(4.0, pose.get("scarf_wave", 0.0) * 0.55 - lean * 2.5))
        pole_bx = hip_x - 3
        pole_by = hip_y
        pole_tx = max(14.0, pole_bx + sway)
        pole_ty = max(8.0, sh_y - 14)
        flag_w = 7
        flag_h = 12
        fx0 = max(6.0, pole_tx - flag_w)
        fy0 = max(8.0, pole_ty + 1)
        c.line(pole_bx, pole_by, pole_tx, pole_ty, cfg["hilt_col"], 1)
        c.set(pole_tx, pole_ty, cfg["band_col"])
        c.poly([
            (fx0, fy0),
            (pole_tx - 1, fy0),
            (pole_tx - 1, fy0 + flag_h),
            (fx0, fy0 + flag_h),
        ], cfg["banner_col"])
        c.line(fx0, fy0 + 4, pole_tx - 1, fy0 + 4, cfg["banner_hi"], 2)
        c.line(fx0, fy0 + 8, pole_tx - 1, fy0 + 8, cfg["banner_hi"], 1)
        # Banner tie cord to pole
        c.set(pole_tx - 1, fy0 + 1, cfg["band_col"])
        c.set(pole_tx - 1, fy0 + flag_h - 1, cfg["band_col"])

    # Cape / Scarf behind body
    if cfg.get("cape"):
        wave = pose.get("scarf_wave", 0.0)
        c_col = cfg["cape_col"]
        c_dark = cfg["cape_dark"]
        pts = [
            (sh_x - 3 * bulk, sh_y),
            (sh_x - 11 * scale - lean * 4, sh_y + 7 * scale + wave),
            (sh_x - 14 * scale - lean * 5, fy - 2 + wave * 0.6),
            (hip_x - 2 * bulk, hip_y + 4),
        ]
        c.poly(pts, c_dark)
        c.line(pts[0][0], pts[0][1], pts[1][0], pts[1][1], c_col, 2)

    if cfg.get("scarf"):
        sw = pose.get("scarf_wave", 0.0)
        s_col = cfg["scarf_col"]
        s_hi = cfg["scarf_hi"]
        pts = [
            (sh_x - 1, sh_y - 1),
            (sh_x - 7 - lean * 2, sh_y + 1 + sw * 0.6),
            (sh_x - 13 - lean * 3, sh_y + 3 + sw),
            (sh_x - 9 - lean * 2, sh_y + 5 + sw * 0.7),
            (sh_x - 2, sh_y + 2),
        ]
        c.poly(pts, s_col)
        c.line(pts[0][0], pts[0][1], pts[2][0], pts[2][1], s_hi, 1)

    # Back leg & front leg
    bl_off = pose.get("back_leg", -2.5) * scale
    fl_off = pose.get("front_leg", 3.0) * scale
    bl_lift = pose.get("back_lift", 0.0) * scale
    fl_lift = pose.get("front_lift", 0.0) * scale

    leg_w = max(2, int(round(3 * bulk * scale)))
    # Back leg
    c.line(hip_x - 1, hip_y, hip_x + bl_off, fy - bl_lift, cfg["pants_dark"], leg_w)
    c.rect(hip_x + bl_off - 1, fy - bl_lift - 1, 3, 2, cfg["boot_col"])

    # Scabbard on hip
    if cfg.get("scabbard", True):
        sc_ang = math.radians(155 - lean * 12)
        c.line(hip_x - 2, hip_y - 1, hip_x - 2 + math.cos(sc_ang) * 11 * scale,
               hip_y - 1 + math.sin(sc_ang) * 11 * scale, cfg["hilt_col"], 2)

    # Torso (haori / armor)
    tw = 5.0 * bulk * scale
    bw = 4.2 * bulk * scale
    c.poly([
        (sh_x - tw, sh_y),
        (sh_x + tw, sh_y),
        (hip_x + bw, hip_y + 2),
        (hip_x - bw, hip_y + 2),
    ], cfg["torso_col"])
    # Highlight fold / chest armor plate
    c.poly([
        (sh_x - tw * 0.5, sh_y + 1),
        (sh_x + tw * 0.9, sh_y + 1),
        (hip_x + bw * 0.8, hip_y - 1),
        (hip_x, hip_y - 1),
    ], cfg["torso_hi"])
    # Belt / obi
    c.line(hip_x - bw, hip_y, hip_x + bw, hip_y, cfg["obi_col"], 2)

    # Front leg (hakama flare)
    c.line(hip_x + 1, hip_y, hip_x + fl_off, fy - fl_lift, cfg["pants_col"], leg_w + 1)
    c.rect(hip_x + fl_off - 1, fy - fl_lift - 1, 3, 2, cfg["boot_col"])

    # Pauldrons for armored units
    if cfg.get("pauldrons"):
        c.rect(sh_x - tw - 2, sh_y - 1, 5, 5, cfg["armor_col"])
        c.rect(sh_x + tw - 2, sh_y - 1, 5, 5, cfg["armor_hi"])

    # Head
    hr = 3.6 * scale * (1.08 if bulk > 1.2 else 1.0)
    c.circle(head_x, head_y, hr, cfg["skin_col"])
    # Hair / helmet / hood
    head_style = cfg.get("head_style", "ronin")
    if head_style == "ronin":
        c.ellipse(head_x - 0.5, head_y - 1.2, hr + 0.5, hr * 0.7, cfg["hair_col"])
        c.line(head_x - hr, head_y - 1, head_x + hr, head_y - 1, cfg["band_col"], 1)
        # Topknot
        c.rect(head_x - 2, head_y - hr - 2, 3, 3, cfg["hair_col"])
    elif head_style == "kasa":
        # Straw hat
        c.poly([
            (head_x - 9 * scale, head_y - 1),
            (head_x, head_y - 6.5 * scale),
            (head_x + 9 * scale, head_y - 1),
        ], cfg["hat_col"])
        c.line(head_x - 7 * scale, head_y - 1, head_x + 7 * scale, head_y - 1, cfg["hat_dark"], 1)
    elif head_style == "hood":
        c.circle(head_x, head_y - 0.5, hr + 0.8, cfg["hair_col"])
        c.rect(head_x, head_y - 1, 3, 2, cfg["skin_col"])
        c.rect(head_x + 1, head_y - 1, 1, 1, cfg["eye_col"])
    elif head_style == "kabuto":
        c.ellipse(head_x, head_y - 1.5, hr + 1.5, hr * 0.9, cfg["armor_col"])
        # Menpo mask
        c.rect(head_x - 1, head_y + 0.5, 4, 3, cfg["mask_col"])
        if cfg.get("crest") == "kuwagata":
            # Grand swept golden crescent horns + crimson-gold maedate gem
            gold_dark = rgba("#d4af37")
            gold_hi = rgba("#ffd97d")
            base_y = head_y - hr + 0.5
            c.line(head_x + 1, base_y, head_x + 5.5, base_y - 3.5, gold_dark, 2)
            c.line(head_x + 5.5, base_y - 3.5, head_x + 8.5, base_y - 9.0, gold_hi, 1)
            c.line(head_x + 2, base_y - 0.5, head_x + 5.5, base_y - 4.0, gold_hi, 1)
            c.line(head_x - 1, base_y, head_x - 5.5, base_y - 3.5, gold_dark, 2)
            c.line(head_x - 5.5, base_y - 3.5, head_x - 8.5, base_y - 9.0, gold_hi, 1)
            c.line(head_x - 2, base_y - 0.5, head_x - 5.5, base_y - 4.0, gold_hi, 1)
            c.rect(head_x - 1, head_y - hr - 1, 2, 2, rgba("#ff334b"))
            c.set(head_x - 1, head_y - hr - 1, gold_hi)
        else:
            # Horns
            c.line(head_x + 1, head_y - hr, head_x + 4, head_y - hr - 5, cfg["horn_col"], 1)
            c.line(head_x - 1, head_y - hr, head_x - 3, head_y - hr - 4, cfg["horn_col"], 1)
        if cfg.get("eye_col"):
            c.set(head_x + 2, head_y, cfg["eye_col"])
    elif head_style == "jingasa":
        # Dark shikoro neck-guard flaps & muted iron face guard (no glowing eyes)
        c.poly([
            (head_x - 5.5 * scale, head_y),
            (head_x + 5.5 * scale, head_y),
            (head_x + 4.8 * scale, head_y + 4.2),
            (head_x - 4.8 * scale, head_y + 4.2),
        ], cfg["pants_dark"])
        c.rect(head_x - 2, head_y + 0.5, 5, 3, cfg["mask_col"])
        c.line(head_x - 2, head_y - 0.5, head_x + 3, head_y - 0.5, rgba("#161920"), 1)
        # Wide, sloped dome-bell iron war hat (ashigaru jingasa)
        c.poly([
            (head_x - 9.5 * scale, head_y - 0.5),
            (head_x - 6.5 * scale, head_y - 3.6 * scale),
            (head_x - 3.0 * scale, head_y - 5.2 * scale),
            (head_x + 3.0 * scale, head_y - 5.2 * scale),
            (head_x + 6.5 * scale, head_y - 3.6 * scale),
            (head_x + 9.5 * scale, head_y - 0.5),
        ], cfg["armor_col"])
        c.ellipse(head_x + 0.5 * scale, head_y - 3.4 * scale, 4.6 * scale, 1.8 * scale, cfg["armor_hi"])
        c.line(head_x - 8.2 * scale, head_y - 1.5, head_x + 8.2 * scale, head_y - 1.5, cfg["band_col"], 1)
        c.line(head_x - 9.0 * scale, head_y - 0.5, head_x + 9.0 * scale, head_y - 0.5, cfg["armor_hi"], 1)
        c.rect(head_x - 1, head_y - 5.6 * scale, 2, 1, cfg["band_col"])
    elif head_style == "fox":
        c.circle(head_x, head_y - 0.5, hr + 0.6, cfg["hair_col"])
        c.poly([(head_x, head_y - 2), (head_x + 4, head_y), (head_x + 1, head_y + 3)], rgba("#f2ece4"))
        c.set(head_x + 2, head_y, cfg["eye_col"])
    elif head_style == "thug":
        c.ellipse(head_x - 0.5, head_y - 1.5, hr + 0.4, hr * 0.6, cfg["hair_col"])
        c.line(head_x - hr, head_y - 1.5, head_x + hr, head_y - 1.5, cfg["band_col"], 1)
    elif head_style == "elder":
        c.ellipse(head_x - 0.5, head_y - 1.5, hr + 0.4, hr * 0.6, cfg["hair_col"])
        c.rect(head_x - 2, head_y - hr - 2, 3, 2, cfg["hair_col"])
        # Beard
        c.rect(head_x + 1, head_y + 2, 2, 3, cfg["hair_col"])

    if head_style in ("ronin", "thug", "elder") and cfg.get("eye_col"):
        c.set(head_x + 2, head_y, cfg["eye_col"])

    # Weapon & Arm
    arm_x = sh_x + pose.get("arm_ox", 2.0) * scale
    arm_y = sh_y + pose.get("arm_oy", 3.0) * scale
    c.line(sh_x + 1, sh_y + 1, arm_x, arm_y, cfg["torso_hi"], max(2, int(2 * scale)))
    c.circle(arm_x, arm_y, 1.3 * scale, cfg["skin_col"])

    weapon = cfg.get("weapon", "katana")
    sword_ang = pose.get("sword_ang", -25)
    sword_len = cfg.get("sword_len", 16.0) * scale

    if pose.get("hide_weapon"):
        pass
    elif weapon == "katana":
        draw_katana(c, arm_x, arm_y, sword_ang, sword_len,
                    cfg["blade_col"], cfg["edge_col"], cfg["tsuba_col"], cfg["hilt_col"],
                    width=cfg.get("blade_w", 1.5))
    elif weapon == "dual":
        draw_katana(c, arm_x, arm_y, sword_ang, sword_len * 0.8,
                    cfg["blade_col"], cfg["edge_col"], cfg["tsuba_col"], cfg["hilt_col"], 1.3)
        draw_katana(c, sh_x - 2, arm_y + 1, pose.get("off_ang", 150), sword_len * 0.75,
                    cfg["blade_col"], cfg["edge_col"], cfg["tsuba_col"], cfg["hilt_col"], 1.3)
    elif weapon == "kanabo":
        rad = math.radians(sword_ang)
        cos_a, sin_a = math.cos(rad), math.sin(rad)
        tip_x = arm_x + cos_a * sword_len
        tip_y = arm_y + sin_a * sword_len
        c.line(arm_x, arm_y, tip_x, tip_y, cfg["hilt_col"], 2)
        c.line(arm_x + cos_a * 5, arm_y + sin_a * 5, tip_x, tip_y, cfg["blade_col"], 4)
        # Metallic stud highlights along the club head
        perp_x, perp_y = -sin_a, cos_a
        for i, frac in enumerate((0.38, 0.56, 0.74, 0.90)):
            sx = arm_x + cos_a * (sword_len * frac)
            sy = arm_y + sin_a * (sword_len * frac)
            side = 1.6 if (i % 2 == 0) else -1.6
            c.set(sx + perp_x * side, sy + perp_y * side, cfg["edge_col"])
    elif weapon == "bow":
        # Vertical bow curve + arrow
        bx = arm_x + 3
        c.line(bx, arm_y - 9, bx + 2, arm_y, cfg["hilt_col"], 1)
        c.line(bx + 2, arm_y, bx, arm_y + 9, cfg["hilt_col"], 1)
        c.line(bx, arm_y - 8, bx, arm_y + 8, rgba("#c8bfa8"), 1)
        if pose.get("aiming"):
            c.line(arm_x - 2, arm_y, bx + 7, arm_y, rgba("#f2e6c9"), 1)
    elif weapon == "gun":
        c.line(arm_x - 2, arm_y, arm_x + 14, arm_y - 1, cfg["hilt_col"], 2)
        c.line(arm_x + 3, arm_y - 1, arm_x + 15, arm_y - 1, cfg["blade_col"], 1)

    # Slash Arc FX
    if "arc" in pose:
        a0, a1, rad_arc, col_a, col_b = pose["arc"]
        draw_slash_arc(c, cx + 2, sh_y + 2, rad_arc * scale, a0, a1, col_a, col_b, pose.get("arc_w", 4.0))

    # Parry / Glint star
    if "glint" in pose:
        gx = arm_x + pose["glint"][0]
        gy = arm_y + pose["glint"][1]
        gcol = pose["glint"][2]
        c.line(gx - 5, gy, gx + 5, gy, gcol, 1)
        c.line(gx, gy - 5, gx, gy + 5, gcol, 1)
        c.circle(gx, gy, 1.8, rgba("#ffffff"))

    c.add_outline(OUTLINE, preserve_glow_threshold=210)
    return c


def build_sheet(cell_w, cell_h, cols, rows_poses, cfg):
    sheet = Canvas(cell_w * cols, cell_h * len(rows_poses))
    for r, row in enumerate(rows_poses):
        for col_idx, pose in enumerate(row):
            frame = draw_samurai_pose(cell_w, cell_h, cfg, pose)
            sheet.blit(frame, col_idx * cell_w, r * cell_h)
    return sheet


def player_poses(arc_main, arc_core, iai_col):
    # 11 rows, up to 8 cols
    idle = [
        {"lean": 0.1, "sword_ang": 25, "scarf_wave": 0.0, "arm_ox": 2, "arm_oy": 4},
        {"lean": 0.15, "crouch": 0.25, "sword_ang": 27, "scarf_wave": 1.2, "arm_ox": 2, "arm_oy": 4.5},
        {"lean": 0.15, "crouch": 0.35, "sword_ang": 28, "scarf_wave": 0.4, "arm_ox": 2, "arm_oy": 4.5},
        {"lean": 0.1, "crouch": 0.15, "sword_ang": 26, "scarf_wave": -1.0, "arm_ox": 2, "arm_oy": 4},
    ]
    run = [
        {"lean": 0.9, "crouch": 0.4, "back_leg": -6, "front_leg": 5, "back_lift": 2, "sword_ang": 155, "scarf_wave": -1.5, "arm_ox": 0, "arm_oy": 4},
        {"lean": 1.0, "crouch": 0.5, "back_leg": -2, "front_leg": 2, "front_lift": 3, "sword_ang": 160, "scarf_wave": 0.5, "arm_ox": 0, "arm_oy": 4},
        {"lean": 0.9, "crouch": 0.2, "back_leg": 4, "front_leg": -5, "back_lift": 1, "sword_ang": 158, "scarf_wave": 2.0, "arm_ox": 0, "arm_oy": 3.5},
        {"lean": 0.9, "crouch": 0.4, "back_leg": 5, "front_leg": -6, "front_lift": 2, "sword_ang": 155, "scarf_wave": 0.5, "arm_ox": 0, "arm_oy": 4},
        {"lean": 1.0, "crouch": 0.5, "back_leg": 2, "front_leg": -2, "back_lift": 3, "sword_ang": 160, "scarf_wave": -1.0, "arm_ox": 0, "arm_oy": 4},
        {"lean": 0.9, "crouch": 0.2, "back_leg": -5, "front_leg": 4, "front_lift": 1, "sword_ang": 158, "scarf_wave": -2.0, "arm_ox": 0, "arm_oy": 3.5},
    ]
    jump_fall = [
        {"lean": 0.3, "crouch": 0.5, "back_leg": -3, "front_leg": 4, "back_lift": 2, "front_lift": 3, "sword_ang": 140, "scarf_wave": 3},
        {"lean": 0.4, "crouch": 0.2, "back_leg": -4, "front_leg": 3, "back_lift": 3, "front_lift": 2, "sword_ang": 120, "scarf_wave": 2},
        {"lean": 0.2, "crouch": 0.1, "back_leg": -3, "front_leg": 3, "back_lift": 1, "front_lift": 1, "sword_ang": -55, "scarf_wave": -3},
        {"lean": 0.4, "crouch": 0.9, "back_leg": -4, "front_leg": 5, "sword_ang": 35, "scarf_wave": -1},
    ]
    light1 = [
        {"lean": -0.4, "crouch": 0.2, "arm_ox": -2, "arm_oy": 1, "sword_ang": -125, "scarf_wave": -1},
        {"lean": 1.2, "ox": 3, "crouch": 0.4, "front_leg": 6, "back_leg": -5, "arm_ox": 5, "arm_oy": 2, "sword_ang": 15,
         "arc": (-75, 40, 18, arc_main, arc_core), "arc_w": 5.0, "scarf_wave": 2},
        {"lean": 1.0, "ox": 3, "crouch": 0.3, "front_leg": 5, "back_leg": -4, "arm_ox": 4, "arm_oy": 4, "sword_ang": 35,
         "arc": (-10, 45, 18, rgba(arc_main[0] if isinstance(arc_main, str) else "#8fa8c8", 120) if False else (140, 170, 210, 130), (255, 255, 255, 110)), "arc_w": 2.5},
        {"lean": 0.4, "ox": 1, "crouch": 0.2, "arm_ox": 3, "arm_oy": 4, "sword_ang": 40},
    ]
    light2 = [
        {"lean": 0.2, "crouch": 0.5, "arm_ox": -1, "arm_oy": 6, "sword_ang": 135},
        {"lean": 1.1, "ox": 4, "crouch": 0.1, "front_leg": 6, "back_leg": -4, "arm_ox": 5, "arm_oy": 0, "sword_ang": -35,
         "arc": (45, -75, 19, arc_main, arc_core), "arc_w": 5.0, "scarf_wave": -2},
        {"lean": 0.8, "ox": 3, "crouch": 0.1, "arm_ox": 4, "arm_oy": -1, "sword_ang": -55},
        {"lean": 0.3, "ox": 1, "crouch": 0.2, "arm_ox": 2, "arm_oy": 2, "sword_ang": -20},
    ]
    light3 = [
        {"lean": -0.5, "crouch": 0.5, "arm_ox": -3, "arm_oy": 1, "sword_ang": -150},
        {"lean": 0.6, "ox": 2, "oy": -2, "arm_ox": 3, "arm_oy": -3, "sword_ang": -95},
        {"lean": 1.5, "ox": 4, "crouch": 0.6, "front_leg": 7, "back_leg": -7, "arm_ox": 6, "arm_oy": 2, "sword_ang": 5,
         "arc": (-95, 55, 19, (255, 90, 105, 235), (255, 240, 240, 255)), "arc_w": 5.5, "scarf_wave": 3},
        {"lean": 1.2, "ox": 4, "crouch": 0.5, "front_leg": 6, "back_leg": -5, "arm_ox": 5, "arm_oy": 4, "sword_ang": 25},
        {"lean": 0.5, "ox": 2, "crouch": 0.2, "arm_ox": 3, "arm_oy": 4, "sword_ang": 30},
    ]
    heavy = [
        {"lean": -0.6, "crouch": 0.2, "arm_ox": -2, "arm_oy": -4, "sword_ang": -125, "glint": (0, -9, rgba("#ffd97d"))},
        {"lean": -0.7, "crouch": 0.1, "arm_ox": -2, "arm_oy": -5, "sword_ang": -115, "glint": (1, -10, rgba("#ff4757"))},
        {"lean": 0.8, "ox": 2, "oy": -2, "arm_ox": 4, "arm_oy": -3, "sword_ang": -45,
         "arc": (-110, 20, 19, (255, 190, 70, 235), (255, 255, 255, 255)), "arc_w": 5.5},
        {"lean": 1.4, "ox": 4, "crouch": 0.8, "front_leg": 6, "back_leg": -6, "arm_ox": 5, "arm_oy": 6, "sword_ang": 25,
         "arc": (-25, 45, 19, (255, 130, 50, 190), (255, 240, 200, 210)), "arc_w": 4.5},
        {"lean": 1.0, "ox": 3, "crouch": 0.7, "arm_ox": 4, "arm_oy": 6, "sword_ang": 35},
        {"lean": 0.4, "ox": 1, "crouch": 0.3, "arm_ox": 2, "arm_oy": 5, "sword_ang": 30},
    ]
    iaijutsu = [
        {"lean": 0.5, "crouch": 1.1, "back_leg": -4, "front_leg": 5, "arm_ox": -1, "arm_oy": 5, "sword_ang": 165,
         "glint": (-4, 1, rgba("#7df9ff"))},
        {"lean": 0.7, "crouch": 1.2, "back_leg": -5, "front_leg": 6, "arm_ox": -1, "arm_oy": 5, "sword_ang": 165,
         "glint": (-4, 1, rgba("#ffffff"))},
        {"lean": 1.8, "ox": 4, "crouch": 0.8, "back_leg": -8, "front_leg": 7, "arm_ox": 6, "arm_oy": 2, "sword_ang": -5,
         "arc": (-50, 35, 20, iai_col, (255, 255, 255, 255)), "arc_w": 5.5, "scarf_wave": 3},
        {"lean": 1.4, "ox": 4, "crouch": 0.6, "back_leg": -6, "front_leg": 6, "arm_ox": 5, "arm_oy": 1, "sword_ang": 15},
        {"lean": 0.4, "ox": 1, "crouch": 0.2, "arm_ox": 2, "arm_oy": 4, "sword_ang": 155},
    ]
    guard_parry = [
        {"lean": -0.2, "crouch": 0.3, "arm_ox": 3, "arm_oy": 1, "sword_ang": -72},
        {"lean": -0.3, "crouch": 0.4, "arm_ox": 4, "arm_oy": 0, "sword_ang": -65,
         "glint": (5, -5, rgba("#ffd97d"))},
        {"lean": -0.1, "crouch": 0.2, "arm_ox": 4, "arm_oy": 1, "sword_ang": -70,
         "arc": (-80, 20, 14, (255, 225, 110, 240), (255, 255, 255, 255)), "arc_w": 3.5},
        {"lean": -0.8, "crouch": 0.3, "arm_ox": -2, "arm_oy": 4, "sword_ang": 120},
    ]
    dash = [
        {"lean": 1.4, "crouch": 1.0, "back_leg": -7, "front_leg": 6, "arm_ox": -1, "arm_oy": 4, "sword_ang": 165, "scarf_wave": 2},
        {"lean": 1.6, "crouch": 1.1, "back_leg": -8, "front_leg": 7, "arm_ox": -2, "arm_oy": 4, "sword_ang": 170, "scarf_wave": 3},
        {"lean": 1.2, "crouch": 0.7, "back_leg": -5, "front_leg": 5, "arm_ox": 0, "arm_oy": 4, "sword_ang": 160, "scarf_wave": 1},
        {"lean": 0.6, "crouch": 0.3, "back_leg": -3, "front_leg": 4, "arm_ox": 1, "arm_oy": 4, "sword_ang": 40},
    ]
    hurt_exec_death = [
        {"lean": -0.9, "crouch": 0.2, "arm_ox": -2, "arm_oy": 3, "sword_ang": 120},
        {"lean": -1.1, "crouch": 0.6, "arm_ox": -3, "arm_oy": 5, "sword_ang": 140},
        # 2-4: Execution plunge
        {"lean": 1.4, "ox": 3, "crouch": 0.3, "arm_ox": 3, "arm_oy": -3, "sword_ang": -50, "glint": (2, -8, rgba("#ff4757"))},
        {"lean": 1.6, "ox": 4, "crouch": 0.6, "arm_ox": 6, "arm_oy": 2, "sword_ang": 10,
         "arc": (-85, 65, 19, (220, 35, 55, 245), (255, 255, 255, 255)), "arc_w": 6.0},
        {"lean": 0.9, "ox": 3, "crouch": 0.4, "arm_ox": 4, "arm_oy": 4, "sword_ang": 35},
        # 5-7: Death collapse (kept neatly within frame bottom!)
        {"lean": -1.3, "crouch": 1.0, "oy": 0, "arm_ox": -3, "arm_oy": 5, "sword_ang": 150},
        {"lean": -1.8, "crouch": 1.8, "oy": 1, "arm_ox": -4, "arm_oy": 6, "sword_ang": 170},
        {"lean": -2.2, "crouch": 2.4, "oy": 1, "arm_ox": -5, "arm_oy": 6, "sword_ang": 180},
    ]
    return [idle, run, jump_fall, light1, light2, light3, heavy, iaijutsu, guard_parry, dash, hurt_exec_death]


def enemy_poses(arc_main, arc_core, is_ranged=False, is_brute=False):
    idle = [
        {"lean": 0.0, "sword_ang": 25, "scarf_wave": 0},
        {"lean": 0.1, "crouch": 0.25, "sword_ang": 28, "scarf_wave": 1},
        {"lean": 0.1, "crouch": 0.35, "sword_ang": 29, "scarf_wave": 0},
        {"lean": 0.0, "crouch": 0.15, "sword_ang": 26, "scarf_wave": -1},
    ]
    walk = [
        {"lean": 0.5, "crouch": 0.2, "back_leg": -4, "front_leg": 4, "sword_ang": 35, "scarf_wave": -1},
        {"lean": 0.6, "crouch": 0.3, "back_leg": -1, "front_leg": 1, "front_lift": 2, "sword_ang": 38, "scarf_wave": 1},
        {"lean": 0.5, "crouch": 0.1, "back_leg": 3, "front_leg": -3, "sword_ang": 35, "scarf_wave": 1},
        {"lean": 0.5, "crouch": 0.2, "back_leg": 4, "front_leg": -4, "front_lift": 2, "sword_ang": 35, "scarf_wave": 0},
        {"lean": 0.6, "crouch": 0.3, "back_leg": 1, "front_leg": -1, "back_lift": 2, "sword_ang": 38, "scarf_wave": -1},
        {"lean": 0.5, "crouch": 0.1, "back_leg": -3, "front_leg": 3, "sword_ang": 35, "scarf_wave": -1},
    ]
    if is_ranged:
        windup = [
            {"lean": -0.1, "crouch": 0.2, "arm_ox": 2, "arm_oy": 1, "aiming": True},
            {"lean": -0.2, "crouch": 0.3, "arm_ox": 3, "arm_oy": 1, "aiming": True, "glint": (8, -1, rgba("#ffd97d"))},
            {"lean": -0.2, "crouch": 0.3, "arm_ox": 3, "arm_oy": 1, "aiming": True, "glint": (8, -1, rgba("#ff4757"))},
        ]
        attack = [
            {"lean": -0.4, "crouch": 0.3, "arm_ox": 2, "arm_oy": 1, "glint": (14, -2, rgba("#ffb84d"))},
            {"lean": -0.2, "crouch": 0.2, "arm_ox": 2, "arm_oy": 2},
            {"lean": 0.0, "crouch": 0.1, "arm_ox": 2, "arm_oy": 3},
            {"lean": 0.0, "crouch": 0.1, "arm_ox": 2, "arm_oy": 3},
        ]
    else:
        gcol = rgba("#ff4757") if is_brute else rgba("#ffd97d")
        windup = [
            {"lean": -0.4, "crouch": 0.2, "arm_ox": -2, "arm_oy": -2, "sword_ang": -125},
            {"lean": -0.6, "crouch": 0.3, "arm_ox": -3, "arm_oy": -3, "sword_ang": -135, "glint": (0, -9, gcol)},
            {"lean": -0.7, "crouch": 0.4, "arm_ox": -3, "arm_oy": -4, "sword_ang": -130, "glint": (1, -10, gcol)},
            {"lean": -0.5, "crouch": 0.3, "arm_ox": -2, "arm_oy": -3, "sword_ang": -120},
        ]
        attack = [
            {"lean": 1.3, "ox": 4, "crouch": 0.4, "front_leg": 6, "back_leg": -5, "arm_ox": 5, "arm_oy": 1, "sword_ang": 5,
             "arc": (-85, 45, 19, arc_main, arc_core), "arc_w": 5.5 if is_brute else 4.5},
            {"lean": 1.2, "ox": 4, "crouch": 0.6, "front_leg": 6, "back_leg": -5, "arm_ox": 5, "arm_oy": 4, "sword_ang": 35},
            {"lean": 0.8, "ox": 2, "crouch": 0.4, "arm_ox": 4, "arm_oy": 5, "sword_ang": 40},
            {"lean": 0.3, "ox": 1, "crouch": 0.2, "arm_ox": 2, "arm_oy": 4, "sword_ang": 30},
        ]
    block = [
        {"lean": -0.2, "crouch": 0.3, "arm_ox": 3, "arm_oy": 1, "sword_ang": -75},
        {"lean": -0.3, "crouch": 0.4, "arm_ox": 3, "arm_oy": 1, "sword_ang": -70, "glint": (4, -4, rgba("#ffd97d"))},
    ]
    stagger = [
        {"lean": -0.9, "crouch": 0.5, "arm_ox": -2, "arm_oy": 4, "sword_ang": 135},
        {"lean": -0.6, "crouch": 0.9, "arm_ox": -1, "arm_oy": 5, "sword_ang": 145},
        {"lean": -0.8, "crouch": 0.8, "arm_ox": -2, "arm_oy": 5, "sword_ang": 140},
    ]
    death = [
        {"lean": -1.1, "crouch": 0.7, "oy": 0, "arm_ox": -3, "arm_oy": 5, "sword_ang": 140},
        {"lean": -1.5, "crouch": 1.3, "oy": 1, "arm_ox": -4, "arm_oy": 6, "sword_ang": 160},
        {"lean": -2.0, "crouch": 2.0, "oy": 1, "arm_ox": -5, "arm_oy": 7, "sword_ang": 175},
        {"lean": -2.2, "crouch": 2.4, "oy": 1, "arm_ox": -5, "arm_oy": 7, "sword_ang": 180},
    ]
    return [idle, walk, windup, attack, block, stagger, death]


def generate_effects_sheet(path: str):
    """32x32 cells, 8 cols x 4 rows: projectiles, glints, execution seal, smoke, shockwave."""
    c = Canvas(32 * 8, 32 * 4)

    def draw_at(col, row, fn):
        cell = Canvas(32, 32)
        fn(cell)
        c.blit(cell, col * 32, row * 32)

    # Row 0: Projectiles (Arrow, Bullet, Kunai, Crimson Wave 1..3, Fire Pillar 1..2)
    def arrow(cell):
        cell.line(4, 16, 26, 16, rgba("#8c6239"), 2)
        cell.poly([(24, 13), (30, 16), (24, 19)], rgba("#e6eef8"))
        cell.line(4, 14, 9, 16, rgba("#c92434"), 1)
        cell.line(4, 18, 9, 16, rgba("#c92434"), 1)
        cell.add_outline()
    draw_at(0, 0, arrow)

    def bullet(cell):
        cell.line(4, 16, 20, 16, rgba("#ffb84d", 180), 2)
        cell.circle(23, 16, 3, rgba("#ffd97d"))
        cell.circle(24, 16, 1.5, rgba("#ffffff"))
    draw_at(1, 0, bullet)

    def kunai(cell):
        cell.poly([(14, 13), (28, 16), (14, 19)], rgba("#cfd8e3"))
        cell.line(7, 16, 14, 16, rgba("#252836"), 2)
        cell.circle(5, 16, 2.2, rgba("#c92434"))
        cell.add_outline()
    draw_at(2, 0, kunai)

    for k in range(3):
        def wave(cell, idx=k):
            draw_slash_arc(cell, 10, 16, 13, -70, 70, rgba("#c92434", 230), rgba("#ff9aa2", 255), 5.0 - idx * 0.5)
        draw_at(3 + k, 0, wave)

    # Row 1: Parryable Glint (gold), Unblockable Glint (crimson), Execution Seal (0..2), Smoke (3..5)
    for k, gcol in enumerate([rgba("#ffd97d"), rgba("#ff3b4e")]):
        def glint(cell, col=gcol):
            cell.circle(16, 16, 6, (col[0], col[1], col[2], 90))
            cell.line(5, 16, 27, 16, col, 2)
            cell.line(16, 5, 16, 27, col, 2)
            cell.line(10, 10, 22, 22, col, 1)
            cell.line(22, 10, 10, 22, col, 1)
            cell.circle(16, 16, 3, rgba("#ffffff"))
        draw_at(k, 1, glint)

    for k in range(3):
        def exec_seal(cell, idx=k):
            r = 10 + (idx % 2)
            # Crimson diamond seal + cross slash glyph
            cell.poly([(16, 16 - r), (16 + r, 16), (16, 16 + r), (16 - r, 16)], rgba("#6e1120", 220))
            cell.line(16, 16 - r, 16 + r, 16, rgba("#ff4757"), 2)
            cell.line(16 + r, 16, 16, 16 + r, rgba("#ff4757"), 2)
            cell.line(16, 16 + r, 16 - r, 16, rgba("#ff4757"), 2)
            cell.line(16 - r, 16, 16, 16 - r, rgba("#ff4757"), 2)
            cell.line(11, 11, 21, 21, rgba("#ffffff"), 2)
            cell.line(21, 11, 11, 21, rgba("#ffd97d"), 2)
        draw_at(2 + k, 1, exec_seal)

    for k in range(3):
        def smoke(cell, idx=k):
            r = 6 + idx * 3
            a = 200 - idx * 50
            cell.circle(16, 16, r, (140, 145, 165, a))
            cell.circle(13, 14, r * 0.7, (190, 195, 210, a))
        draw_at(5 + k, 1, smoke)

    # Row 2: Shockwave / Fire pillar frames + Healing Spirit glow
    for k in range(4):
        def fire_p(cell, idx=k):
            h = 10 + idx * 5
            cell.ellipse(16, 31 - h * 0.5, 6 - idx * 0.5, h * 0.6, rgba("#e86a17", 220))
            cell.ellipse(16, 31 - h * 0.4, 3, h * 0.4, rgba("#ffd97d", 240))
        draw_at(k, 2, fire_p)

    c.save_png(path)


def generate_portraits(path: str):
    """48x48 pixel-art portraits: 8 characters x 5 emotions x 2 mouth frames = 10 cols x 8 rows."""
    chars = [
        {"name": "kenji", "skin": rgba("#f0cfa0"), "hair": rgba("#181b26"), "outfit": rgba("#252a3d"),
         "accent": rgba("#c92434"), "style": "kenji", "scar": True},
        {"name": "young_kenji", "skin": rgba("#f5d7ad"), "hair": rgba("#1d2230"), "outfit": rgba("#3b5578"),
         "accent": rgba("#d9e4f5"), "style": "young", "scar": False},
        {"name": "renjiro", "skin": rgba("#e5c095"), "hair": rgba("#adb5c4"), "outfit": rgba("#2e3c5c"),
         "accent": rgba("#eef2f8"), "style": "elder", "scar": False},
        {"name": "goro", "skin": rgba("#d49e74"), "hair": rgba("#21191d"), "outfit": rgba("#4a2429"),
         "accent": rgba("#8c96a6"), "style": "brute", "scar": True},
        {"name": "kagero", "skin": rgba("#e8d5cc"), "hair": rgba("#2b1c36"), "outfit": rgba("#451b3d"),
         "accent": rgba("#ff4757"), "style": "fox", "scar": False},
        {"name": "daichi", "skin": rgba("#dfb78c"), "hair": rgba("#2a2e3b"), "outfit": rgba("#3d352e"),
         "accent": rgba("#b89b6a"), "style": "kasa", "scar": False},
        {"name": "tetsuo", "skin": rgba("#cfa07a"), "hair": rgba("#1c1a24"), "outfit": rgba("#781824"),
         "accent": rgba("#d4af37"), "style": "kabuto", "scar": False},
        {"name": "kurogane", "skin": rgba("#d9bda8"), "hair": rgba("#111018"), "outfit": rgba("#1a1521"),
         "accent": rgba("#d4af37"), "style": "warlord", "scar": True},
        {"name": "tatsuya", "skin": rgba("#e5c49b"), "hair": rgba("#cfd6e3"), "outfit": rgba("#23424a"),
         "accent": rgba("#f2f4f8"), "style": "elder", "scar": False},
        {"name": "jin", "skin": rgba("#dbb088"), "hair": rgba("#1c1d29"), "outfit": rgba("#1c2b45"),
         "accent": rgba("#c92434"), "style": "kasa", "scar": True},
        {"name": "kuma", "skin": rgba("#c48f6c"), "hair": rgba("#1c191e"), "outfit": rgba("#4d3826"),
         "accent": rgba("#d4af37"), "style": "kabuto", "scar": True},
        {"name": "akane", "skin": rgba("#edd3cb"), "hair": rgba("#1e1326"), "outfit": rgba("#6b162e"),
         "accent": rgba("#ffd97d"), "style": "kenji", "scar": False},
    ]
    emotions = ["calm", "angry", "shocked", "injured", "smirk"]
    sheet = Canvas(48 * 10, 48 * len(chars))

    for r, ch in enumerate(chars):
        for ei, emo in enumerate(emotions):
            for talk in (0, 1):
                p = Canvas(48, 48, rgba("#131521"))
                # Subtle portrait vignette frame
                p.rect(1, 1, 46, 46, rgba("#1b1e2e"))
                p.circle(24, 24, 19, rgba("#25293d", 130))

                # Shoulders & Collar
                p.poly([(6, 47), (14, 34), (34, 34), (42, 47)], ch["outfit"])
                p.line(18, 35, 24, 46, ch["accent"], 3)
                p.line(30, 35, 24, 46, ch["accent"], 3)
                # Neck
                p.rect(20, 29, 8, 7, ch["skin"])

                # Face
                p.ellipse(24, 21, 9, 10, ch["skin"])
                # Cheek shading
                p.rect(16, 22, 2, 5, (max(0, ch["skin"][0] - 25), max(0, ch["skin"][1] - 25), max(0, ch["skin"][2] - 25), 255))

                # Hair / Helmet styles
                st = ch["style"]
                if st in ("kenji", "young", "elder"):
                    p.ellipse(24, 13, 10, 5, ch["hair"])
                    p.rect(14, 13, 3, 9, ch["hair"])
                    p.rect(31, 13, 3, 9, ch["hair"])
                    if st == "kenji":
                        p.line(14, 14, 34, 14, ch["accent"], 2)
                        p.rect(22, 7, 4, 4, ch["hair"])
                    elif st == "elder":
                        p.rect(22, 7, 4, 4, ch["hair"])
                        p.poly([(19, 27), (24, 35), (29, 27)], ch["hair"])  # beard
                elif st == "brute":
                    p.rect(14, 11, 20, 4, ch["hair"])
                    p.line(15, 13, 33, 13, ch["accent"], 2)
                elif st == "fox":
                    p.ellipse(24, 13, 10, 5, ch["hair"])
                    # Half fox mask over upper face
                    p.poly([(15, 14), (33, 14), (29, 22), (19, 22)], rgba("#f2ece4"))
                    p.line(17, 15, 20, 17, rgba("#c92434"), 1)
                    p.line(31, 15, 28, 17, rgba("#c92434"), 1)
                elif st == "kasa":
                    p.poly([(6, 16), (24, 6), (42, 16)], ch["accent"])
                    p.line(8, 16, 40, 16, rgba("#6e5636"), 2)
                elif st in ("kabuto", "warlord"):
                    p.ellipse(24, 13, 11, 6, ch["outfit"])
                    p.line(14, 14, 34, 14, ch["accent"], 2)
                    # Crescent horns
                    p.line(24, 10, 13, 3, ch["accent"], 2)
                    p.line(24, 10, 35, 3, ch["accent"], 2)
                    if st == "warlord":
                        p.line(24, 4, 24, 12, rgba("#ff4757"), 2)

                # Scar
                if ch["scar"]:
                    p.line(27, 16, 30, 25, rgba("#b54852"), 1)

                # Eyes & Brows by emotion
                eye_col = rgba("#ff4757") if (st == "warlord" and emo == "angry") else rgba("#14121d")
                if emo == "shocked":
                    p.rect(18, 19, 3, 3, rgba("#ffffff"))
                    p.rect(27, 19, 3, 3, rgba("#ffffff"))
                    p.set(19, 20, eye_col)
                    p.set(28, 20, eye_col)
                    p.line(17, 16, 21, 16, ch["hair"], 1)
                    p.line(27, 16, 31, 16, ch["hair"], 1)
                else:
                    p.rect(18, 20, 3, 2, eye_col)
                    p.rect(27, 20, 3, 2, eye_col)
                    if emo == "angry":
                        p.line(17, 18, 22, 20, ch["hair"], 1)
                        p.line(31, 18, 26, 20, ch["hair"], 1)
                    elif emo == "injured":
                        p.line(17, 20, 21, 18, ch["hair"], 1)
                        p.line(27, 18, 31, 20, ch["hair"], 1)
                        # Blood bruise
                        p.line(17, 23, 19, 26, rgba("#c92434"), 1)
                    elif emo == "smirk":
                        p.line(17, 18, 21, 19, ch["hair"], 1)
                        p.line(27, 19, 31, 18, ch["hair"], 1)
                    else:
                        p.line(17, 18, 21, 18, ch["hair"], 1)
                        p.line(27, 18, 31, 18, ch["hair"], 1)

                # Mouth
                if talk == 1:
                    p.rect(22, 25, 4, 2, rgba("#5c1a24"))
                else:
                    if emo == "smirk":
                        p.line(21, 26, 26, 25, rgba("#4d2a2a"), 1)
                    elif emo == "shocked":
                        p.rect(23, 25, 2, 2, rgba("#4d2a2a"))
                    else:
                        p.line(21, 26, 26, 26, rgba("#4d2a2a"), 1)

                # Border frame
                p.line(0, 0, 47, 0, rgba("#494f6e"), 1)
                p.line(0, 47, 47, 47, rgba("#494f6e"), 1)
                p.line(0, 0, 0, 47, rgba("#494f6e"), 1)
                p.line(47, 0, 47, 47, rgba("#494f6e"), 1)

                col = ei * 2 + talk
                sheet.blit(p, col * 48, r * 48)

    sheet.save_png(path)


def generate_all_sprites(sprites_dir: str):
    # 1. Player Samurai (Kenji) - 64x48
    kenji_cfg = {
        "scale": 1.0, "bulk": 1.0, "scarf": True, "scabbard": True,
        "scarf_col": rgba("#c92434"), "scarf_hi": rgba("#ff4f5e"),
        "torso_col": rgba("#1c2236"), "torso_hi": rgba("#2e3754"),
        "obi_col": rgba("#a8202c"), "pants_col": rgba("#141724"), "pants_dark": rgba("#0e101a"),
        "boot_col": rgba("#382b24"), "skin_col": rgba("#f0cfa0"),
        "hair_col": rgba("#151822"), "band_col": rgba("#c92434"),
        "eye_col": rgba("#e8eef8"), "head_style": "ronin",
        "weapon": "katana", "sword_len": 18.0,
        "blade_col": rgba("#cfd9e6"), "edge_col": rgba("#ffffff"),
        "tsuba_col": rgba("#d4af37"), "hilt_col": rgba("#261c24"),
    }
    build_sheet(64, 48, 8, player_poses((210, 232, 255, 220), (255, 255, 255, 255), (120, 245, 255, 240)), kenji_cfg) \
        .save_png(f"{sprites_dir}/player_samurai.png")

    # 2. Young Kenji (Flashback) - 48x40
    young_cfg = dict(kenji_cfg, scale=0.78, scarf=False, scabbard=False,
                     torso_col=rgba("#365075"), torso_hi=rgba("#4b6c99"),
                     obi_col=rgba("#d9e4f5"), band_col=rgba("#d9e4f5"),
                     blade_col=rgba("#8c6239"), edge_col=rgba("#b58453"), tsuba_col=rgba("#6e4c2a"),
                     sword_len=13.0)
    y_rows = player_poses((200, 175, 130, 180), (240, 220, 180, 210), (220, 220, 220, 200))
    build_sheet(48, 40, 8, [y_rows[0], y_rows[1], y_rows[2], y_rows[3], y_rows[9], y_rows[10]], young_cfg) \
        .save_png(f"{sprites_dir}/young_kenji.png")

    # 3. Master Renjiro (Father NPC) - 64x48
    renjiro_cfg = dict(kenji_cfg, scarf=False, cape=False,
                       torso_col=rgba("#283654"), torso_hi=rgba("#e0e6f0"),
                       obi_col=rgba("#465980"), hair_col=rgba("#adb5c4"),
                       band_col=rgba("#283654"), head_style="elder")
    r_rows = enemy_poses((200, 225, 255, 220), (255, 255, 255, 255))
    build_sheet(64, 48, 6, r_rows, renjiro_cfg).save_png(f"{sprites_dir}/npc_renjiro.png")

    # 4. Enemy Foot Soldier (Ashigaru Thug) - 64x48
    thug_cfg = {
        "scale": 0.96, "bulk": 1.0, "scabbard": True,
        "torso_col": rgba("#2d2226"), "torso_hi": rgba("#4a3138"),
        "obi_col": rgba("#78222a"), "pants_col": rgba("#1f1d24"), "pants_dark": rgba("#15141a"),
        "boot_col": rgba("#382b24"), "skin_col": rgba("#ddb68c"),
        "hair_col": rgba("#1d1a21"), "band_col": rgba("#b52836"),
        "eye_col": rgba("#ffd97d"), "head_style": "thug",
        "weapon": "katana", "sword_len": 15.0,
        "blade_col": rgba("#b5bec9"), "edge_col": rgba("#eef2f7"),
        "tsuba_col": rgba("#857554"), "hilt_col": rgba("#292020"),
    }
    build_sheet(64, 48, 6, enemy_poses((255, 195, 100, 210), (255, 255, 255, 240)), thug_cfg) \
        .save_png(f"{sprites_dir}/enemy_thug.png")

    # 4b. Straw & Wood Samurai Training Doll (Makiwara / Karakuri Doll) - 64x48
    doll_cfg = {
        "scale": 0.98, "bulk": 1.08, "scabbard": False,
        "torso_col": rgba("#c7a267"), "torso_hi": rgba("#e0be82"),
        "obi_col": rgba("#b82c3a"), "pants_col": rgba("#7d5b34"), "pants_dark": rgba("#543b20"),
        "boot_col": rgba("#3d2a18"), "skin_col": rgba("#d9b477"),
        "hair_col": rgba("#8a6838"), "band_col": rgba("#c92434"),
        "eye_col": rgba("#241b17"), "head_style": "thug",
        "weapon": "katana", "sword_len": 15.0,
        "blade_col": rgba("#a67c46"), "edge_col": rgba("#d1a66b"),
        "tsuba_col": rgba("#5e4324"), "hilt_col": rgba("#3b2816"),
    }
    build_sheet(64, 48, 6, enemy_poses((255, 210, 120, 200), (255, 245, 210, 230)), doll_cfg) \
        .save_png(f"{sprites_dir}/enemy_doll.png")

    # 5. Enemy Ranged (Archer / Gunner) - 64x48
    archer_cfg = dict(thug_cfg, torso_col=rgba("#1f3338"), torso_hi=rgba("#2d4a52"),
                      obi_col=rgba("#8c6239"), head_style="kasa",
                      hat_col=rgba("#b89b6a"), hat_dark=rgba("#7a623c"),
                      weapon="bow", scabbard=False)
    build_sheet(64, 48, 6, enemy_poses((255, 220, 120, 200), (255, 255, 255, 230), is_ranged=True), archer_cfg) \
        .save_png(f"{sprites_dir}/enemy_archer.png")

    gunner_cfg = dict(archer_cfg, torso_col=rgba("#362638"), torso_hi=rgba("#4f3852"),
                      hat_col=rgba("#3a3d4d"), hat_dark=rgba("#222430"), weapon="gun")
    build_sheet(64, 48, 6, enemy_poses((255, 180, 70, 200), (255, 255, 255, 230), is_ranged=True), gunner_cfg) \
        .save_png(f"{sprites_dir}/enemy_gunner.png")

    # Base dark-kabuto template for armored bosses (decoupled from enemy_brute)
    heavy_boss_base_cfg = {
        "scale": 1.24, "bulk": 1.38, "pauldrons": True, "scabbard": False,
        "torso_col": rgba("#2e262b"), "torso_hi": rgba("#4d3f47"),
        "armor_col": rgba("#453d47"), "armor_hi": rgba("#6e6573"),
        "obi_col": rgba("#8f242e"), "pants_col": rgba("#1e1b22"), "pants_dark": rgba("#131117"),
        "boot_col": rgba("#2b2422"), "skin_col": rgba("#c99770"),
        "hair_col": rgba("#17141a"), "mask_col": rgba("#5e1c24"),
        "horn_col": rgba("#c9b071"), "eye_col": rgba("#ff4757"),
        "head_style": "kabuto", "weapon": "kanabo", "sword_len": 20.0,
        "blade_col": rgba("#565c6b"), "edge_col": rgba("#9ea7b8"),
        "tsuba_col": rgba("#c9b071"), "hilt_col": rgba("#3d2a20"),
    }

    # 6. Enemy Armored Brute (Heavy Garrison Guard) - 80x64
    brute_cfg = {
        "scale": 1.18, "bulk": 1.35, "pauldrons": True, "sashimono": True, "scabbard": False,
        "torso_col": rgba("#252e3a"), "torso_hi": rgba("#3b495c"),
        "armor_col": rgba("#4d5a68"), "armor_hi": rgba("#8091a3"),
        "band_col": rgba("#c4954a"), "obi_col": rgba("#8a6432"),
        "banner_col": rgba("#384654"), "banner_hi": rgba("#c4954a"),
        "pants_col": rgba("#1c222b"), "pants_dark": rgba("#12161d"),
        "boot_col": rgba("#2a231e"), "skin_col": rgba("#c99770"),
        "hair_col": rgba("#17141a"), "mask_col": rgba("#313b47"),
        "head_style": "jingasa", "weapon": "kanabo", "sword_len": 20.0,
        "blade_col": rgba("#565c6b"), "edge_col": rgba("#9ea7b8"),
        "tsuba_col": rgba("#c4954a"), "hilt_col": rgba("#3d2a20"),
    }
    build_sheet(80, 64, 6, enemy_poses((215, 165, 85, 220), (245, 235, 200, 250), is_brute=True), brute_cfg) \
        .save_png(f"{sprites_dir}/enemy_brute.png")

    # 7. Enemy Dual-Blade Assassin - 64x48
    assassin_cfg = {
        "scale": 0.98, "bulk": 0.92, "scarf": True, "scabbard": False,
        "scarf_col": rgba("#8f1d45"), "scarf_hi": rgba("#e83a6f"),
        "torso_col": rgba("#171621"), "torso_hi": rgba("#2b293d"),
        "obi_col": rgba("#8f1d45"), "pants_col": rgba("#12111a"), "pants_dark": rgba("#0b0a10"),
        "boot_col": rgba("#1d1b26"), "skin_col": rgba("#d6b496"),
        "hair_col": rgba("#14131c"), "eye_col": rgba("#ff4757"),
        "head_style": "hood", "weapon": "dual", "sword_len": 15.0,
        "blade_col": rgba("#c6d2e3"), "edge_col": rgba("#ffffff"),
        "tsuba_col": rgba("#a6264e"), "hilt_col": rgba("#241b26"),
    }
    build_sheet(64, 48, 6, enemy_poses((245, 70, 125, 225), (255, 230, 240, 255)), assassin_cfg) \
        .save_png(f"{sprites_dir}/enemy_assassin.png")

    # 8. 5 Distinct Bosses (80x64)
    goro_cfg = dict(heavy_boss_base_cfg, scale=1.22, bulk=1.35, head_style="thug",
                    torso_col=rgba("#b8825c"), torso_hi=rgba("#cfa07a"),
                    band_col=rgba("#c92434"), blade_col=rgba("#707a8a"), weapon="kanabo", sword_len=21.0)
    build_sheet(80, 64, 6, enemy_poses((255, 110, 60, 230), (255, 240, 200, 255), is_brute=True), goro_cfg) \
        .save_png(f"{sprites_dir}/boss_goro.png")

    kagero_cfg = dict(assassin_cfg, scale=1.1, bulk=1.0, cape=True,
                      cape_col=rgba("#7a1f52"), cape_dark=rgba("#42102c"),
                      torso_col=rgba("#2b1633"), torso_hi=rgba("#4d275c"),
                      head_style="fox", eye_col=rgba("#ff4757"))
    build_sheet(80, 64, 6, enemy_poses((235, 75, 155, 230), (255, 230, 255, 255)), kagero_cfg) \
        .save_png(f"{sprites_dir}/boss_kagero.png")

    daichi_cfg = dict(kenji_cfg, scale=1.12, bulk=1.05, cape=True, scarf=False,
                      cape_col=rgba("#453d34"), cape_dark=rgba("#29241e"),
                      torso_col=rgba("#2d2a26"), torso_hi=rgba("#4f483e"),
                      hat_col=rgba("#b59862"), hat_dark=rgba("#705b36"),
                      head_style="kasa", sword_len=20.0)
    build_sheet(80, 64, 6, enemy_poses((185, 225, 255, 235), (255, 255, 255, 255)), daichi_cfg) \
        .save_png(f"{sprites_dir}/boss_daichi.png")

    tetsuo_cfg = dict(heavy_boss_base_cfg, scale=1.28, bulk=1.4, cape=True,
                      cape_col=rgba("#7a1622"), cape_dark=rgba("#450b12"),
                      torso_col=rgba("#6e1824"), torso_hi=rgba("#9c2737"),
                      armor_col=rgba("#821d2b"), armor_hi=rgba("#b53143"),
                      horn_col=rgba("#ffd97d"), weapon="katana", sword_len=23.0, blade_w=2.3)
    build_sheet(80, 64, 6, enemy_poses((255, 80, 60, 235), (255, 235, 180, 255), is_brute=True), tetsuo_cfg) \
        .save_png(f"{sprites_dir}/boss_tetsuo.png")

    kurogane_cfg = dict(heavy_boss_base_cfg, scale=1.28, bulk=1.28, cape=True, pauldrons=True,
                        crest="kuwagata",
                        cape_col=rgba("#a61728"), cape_dark=rgba("#520a14"),
                        torso_col=rgba("#181524"), torso_hi=rgba("#2d2642"),
                        armor_col=rgba("#221c30"), armor_hi=rgba("#d4af37"),
                        mask_col=rgba("#1a1521"), horn_col=rgba("#d4af37"),
                        eye_col=rgba("#ff334b"), weapon="katana", sword_len=25.0, blade_w=2.2,
                        blade_col=rgba("#d9d0e8"), edge_col=rgba("#ff6b7d"))
    build_sheet(80, 64, 6, enemy_poses((230, 35, 65, 240), (255, 220, 220, 255), is_brute=True), kurogane_cfg) \
        .save_png(f"{sprites_dir}/boss_kurogane.png")

    tatsuya_cfg = dict(renjiro_cfg, scale=1.1, bulk=1.05, cape=True,
                       cape_col=rgba("#294d57"), cape_dark=rgba("#162c33"),
                       torso_col=rgba("#1f3a42"), torso_hi=rgba("#3b6470"),
                       sword_len=19.0)
    build_sheet(80, 64, 6, enemy_poses((145, 230, 255, 225), (255, 255, 255, 255)), tatsuya_cfg) \
        .save_png(f"{sprites_dir}/boss_tatsuya.png")

    jin_cfg = dict(assassin_cfg, scale=1.12, bulk=1.06, cape=True, scarf=False,
                   cape_col=rgba("#1a2b4a"), cape_dark=rgba("#0e1729"),
                   torso_col=rgba("#1f3154"), torso_hi=rgba("#334e80"),
                   hat_col=rgba("#a68c5c"), hat_dark=rgba("#635233"),
                   head_style="kasa", weapon="dual", sword_len=17.0)
    build_sheet(80, 64, 6, enemy_poses((110, 200, 255, 230), (255, 255, 255, 255)), jin_cfg) \
        .save_png(f"{sprites_dir}/boss_jin.png")

    kuma_cfg = dict(heavy_boss_base_cfg, scale=1.32, bulk=1.45, cape=False,
                    torso_col=rgba("#4d3826"), torso_hi=rgba("#705238"),
                    armor_col=rgba("#5c442c"), armor_hi=rgba("#c9b071"),
                    horn_col=rgba("#e6cfa1"), weapon="kanabo", sword_len=22.0)
    build_sheet(80, 64, 6, enemy_poses((255, 165, 65, 235), (255, 240, 200, 255), is_brute=True), kuma_cfg) \
        .save_png(f"{sprites_dir}/boss_kuma.png")

    akane_cfg = dict(kagero_cfg, scale=1.08, bulk=0.98, cape=True, scarf=True,
                     cape_col=rgba("#7d1430"), cape_dark=rgba("#400918"),
                     scarf_col=rgba("#ff3b5c"), scarf_hi=rgba("#ff8fa3"),
                     torso_col=rgba("#5c1228"), torso_hi=rgba("#941e42"),
                     head_style="ronin", band_col=rgba("#ffd97d"),
                     weapon="katana", sword_len=20.0)
    build_sheet(80, 64, 6, enemy_poses((255, 70, 120, 235), (255, 235, 245, 255)), akane_cfg) \
        .save_png(f"{sprites_dir}/boss_akane.png")

    # 9. Effects & Portraits
    generate_effects_sheet(f"{sprites_dir}/effects_projectiles.png")
    generate_portraits(f"{sprites_dir}/portraits.png")
