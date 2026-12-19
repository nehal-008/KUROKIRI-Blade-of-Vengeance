"""Tileset and multi-layer parallax background generator for all 6 campaign themes."""
import math
import random
from pixel_core import Canvas, rgba, TRANSPARENT


def tile_rect(sheet: Canvas, tx: int, ty: int, fn):
    tile = Canvas(16, 16)
    fn(tile)
    sheet.blit(tile, tx * 16, ty * 16)


def generate_tileset(path: str):
    sheet = Canvas(256, 256)

    # Helpers
    def stone_block(c: Canvas, base, hi, dark, mortar, top_trim=None):
        c.rect(0, 0, 16, 16, base)
        for y in (0, 8):
            c.line(0, y, 15, y, mortar, 1)
            off = 0 if y == 0 else 8
            c.line(off, y, off, y + 7, mortar, 1)
            c.line(1, y + 1, 14, y + 1, hi, 1)
            c.line(1, y + 7, 14, y + 7, dark, 1)
        if top_trim:
            c.rect(0, 0, 16, 3, top_trim)
            c.line(0, 3, 15, 3, dark, 1)

    def wood_plank(c: Canvas, base, hi, dark, trim=None):
        c.rect(0, 0, 16, 16, base)
        for y in (0, 5, 10, 15):
            c.line(0, y, 15, y, dark, 1)
        c.line(2, 2, 13, 2, hi, 1)
        c.line(4, 7, 11, 7, hi, 1)
        c.line(1, 12, 14, 12, hi, 1)
        if trim:
            c.rect(0, 0, 16, 3, trim)

    # Row 0: Alley theme
    # (0,0) Alley wet cobblestone top, (1,0) deep, (2,0) puddle shine, (3,0) one-way wooden scaffold, (4,0) crate
    tile_rect(sheet, 0, 0, lambda c: stone_block(c, rgba("#252838"), rgba("#383e54"), rgba("#161824"), rgba("#10111a"), rgba("#4b5575")))
    tile_rect(sheet, 1, 0, lambda c: stone_block(c, rgba("#1b1d2b"), rgba("#272b3d"), rgba("#10121c"), rgba("#0b0c12")))
    def puddle_top(c):
        stone_block(c, rgba("#252838"), rgba("#383e54"), rgba("#161824"), rgba("#10111a"), rgba("#5b749c"))
        c.rect(2, 0, 12, 2, rgba("#7fa8d9"))
        c.line(4, 1, 11, 1, rgba("#c7e0ff"), 1)
    tile_rect(sheet, 2, 0, puddle_top)
    def one_way_wood(c, col=rgba("#523a2c"), hi=rgba("#785742"), dark=rgba("#291c15")):
        c.rect(0, 0, 16, 5, col)
        c.line(0, 0, 15, 0, hi, 1)
        c.line(0, 4, 15, 4, dark, 1)
        c.rect(2, 5, 2, 5, dark)
        c.rect(12, 5, 2, 5, dark)
    tile_rect(sheet, 3, 0, one_way_wood)
    def crate(c):
        c.rect(1, 1, 14, 14, rgba("#5c402c"))
        c.rect(2, 2, 12, 12, rgba("#78543a"))
        c.line(1, 1, 14, 14, rgba("#3b281c"), 2)
        c.line(14, 1, 1, 14, rgba("#3b281c"), 2)
        c.line(1, 1, 14, 1, rgba("#996d4d"), 1)
    tile_rect(sheet, 4, 0, crate)

    # Row 1: Market theme
    tile_rect(sheet, 0, 1, lambda c: wood_plank(c, rgba("#3d2b24"), rgba("#594035"), rgba("#1f1512"), rgba("#705141")))
    tile_rect(sheet, 1, 1, lambda c: wood_plank(c, rgba("#291d18"), rgba("#3d2b24"), rgba("#140e0c")))
    def bridge_top(c):
        wood_plank(c, rgba("#6b2824"), rgba("#943c36"), rgba("#361210"), rgba("#b84339"))
        c.rect(0, 0, 2, 2, rgba("#d4af37"))
        c.rect(14, 0, 2, 2, rgba("#d4af37"))
    tile_rect(sheet, 2, 1, bridge_top)
    tile_rect(sheet, 3, 1, lambda c: one_way_wood(c, rgba("#7a272a"), rgba("#a63c40"), rgba("#3d1214")))

    # Row 2: Dojo theme
    def tatami(c):
        c.rect(0, 0, 16, 16, rgba("#687043"))
        for y in range(2, 16, 2):
            c.line(0, y, 15, y, rgba("#565e36"), 1)
        c.rect(0, 0, 16, 2, rgba("#222638"))
        c.rect(0, 14, 16, 2, rgba("#222638"))
        c.line(0, 2, 15, 2, rgba("#879159"), 1)
    tile_rect(sheet, 0, 2, tatami)
    tile_rect(sheet, 1, 2, lambda c: wood_plank(c, rgba("#261a14"), rgba("#3d2a20"), rgba("#140d0a")))
    def shoji_wall(c):
        c.rect(0, 0, 16, 16, rgba("#d9ceb8"))
        c.line(0, 0, 15, 0, rgba("#38281e"), 1)
        c.line(0, 8, 15, 8, rgba("#38281e"), 1)
        c.line(0, 0, 0, 15, rgba("#38281e"), 1)
        c.line(8, 0, 8, 15, rgba("#38281e"), 1)
    tile_rect(sheet, 2, 2, shoji_wall)
    tile_rect(sheet, 3, 2, lambda c: one_way_wood(c, rgba("#4d382a"), rgba("#755843"), rgba("#261b14")))

    # Row 3: Fortress theme + Hazards
    tile_rect(sheet, 0, 3, lambda c: stone_block(c, rgba("#313542"), rgba("#4a5063"), rgba("#1b1d26"), rgba("#101117"), rgba("#636b82")))
    tile_rect(sheet, 1, 3, lambda c: stone_block(c, rgba("#22252e"), rgba("#323645"), rgba("#12141a"), rgba("#0a0b0f")))
    def spikes(c):
        for sx in (1, 5, 9, 13):
            c.poly([(sx - 1, 15), (sx + 1, 4), (sx + 3, 15)], rgba("#8a95a8"))
            c.line(sx + 1, 4, sx + 1, 14, rgba("#e3ebf5"), 1)
            c.set(sx + 1, 4, rgba("#ff4757"))
    tile_rect(sheet, 2, 3, spikes)
    def fire_hazard(c):
        c.rect(2, 11, 12, 5, rgba("#2d2a33"))
        c.poly([(3, 11), (6, 4), (9, 11)], rgba("#e86a17"))
        c.poly([(7, 11), (10, 2), (13, 11)], rgba("#ff4757"))
        c.poly([(5, 11), (8, 6), (11, 11)], rgba("#ffd97d"))
    tile_rect(sheet, 3, 3, fire_hazard)
    tile_rect(sheet, 4, 3, lambda c: one_way_wood(c, rgba("#3d414f"), rgba("#5d6378"), rgba("#1d1f26")))

    # Row 4: Sanctum theme
    def sanctum_top(c):
        wood_plank(c, rgba("#29121a"), rgba("#471d2a"), rgba("#14080d"))
        c.rect(0, 0, 16, 4, rgba("#9e1c2b"))
        c.line(0, 4, 15, 4, rgba("#d4af37"), 1)
        c.line(0, 0, 15, 0, rgba("#ff4757"), 1)
    tile_rect(sheet, 0, 4, sanctum_top)
    tile_rect(sheet, 1, 4, lambda c: wood_plank(c, rgba("#1a0c12"), rgba("#2b141e"), rgba("#0d0609")))
    tile_rect(sheet, 2, 4, lambda c: one_way_wood(c, rgba("#7a1b28"), rgba("#d4af37"), rgba("#2b0a0f")))

    # Row 5: Props (Lantern, Shrine unlit/lit, Banner, Torii Pillar, Burning Wood)
    def lantern(c):
        c.line(8, 0, 8, 3, rgba("#1d1f29"), 1)
        c.circle(8, 9, 7, rgba("#ffb84d", 48))
        c.rect(5, 3, 6, 2, rgba("#1a151c"))
        c.ellipse(8, 9, 4.5, 5.2, rgba("#ff8c2b"))
        c.ellipse(8, 9, 2.8, 3.8, rgba("#ffd97d"))
        c.line(5, 7, 11, 7, rgba("#6e2219"), 1)
        c.line(5, 11, 11, 11, rgba("#6e2219"), 1)
        c.rect(5, 14, 6, 2, rgba("#1a151c"))
    tile_rect(sheet, 0, 5, lantern)

    def shrine(c, lit=False):
        c.rect(2, 13, 12, 3, rgba("#4a5061"))
        c.rect(4, 5, 8, 8, rgba("#687085"))
        c.poly([(1, 5), (8, 1), (15, 5)], rgba("#7e879e"))
        col = rgba("#7df9ff") if lit else rgba("#2a2f3b")
        c.rect(6, 7, 4, 4, col)
        if lit:
            c.circle(8, 9, 6, rgba("#7df9ff", 70))
    tile_rect(sheet, 1, 5, lambda c: shrine(c, False))
    tile_rect(sheet, 2, 5, lambda c: shrine(c, True))

    def banner(c):
        c.line(3, 1, 13, 1, rgba("#8c6239"), 2)
        c.rect(4, 2, 8, 12, rgba("#6e1120"))
        c.poly([(4, 14), (8, 11), (12, 14)], rgba("#6e1120"))
        c.circle(8, 7, 2.5, rgba("#d4af37"))
        c.circle(8, 7, 1.2, rgba("#140d12"))
    tile_rect(sheet, 3, 5, banner)

    def pillar(c):
        c.rect(4, 0, 8, 16, rgba("#52161e"))
        c.rect(6, 0, 2, 16, rgba("#822430"))
        c.rect(4, 0, 1, 16, rgba("#24090d"))
        c.rect(11, 0, 1, 16, rgba("#24090d"))
    tile_rect(sheet, 4, 5, pillar)

    def brazier_stand(c):
        c.rect(4, 10, 8, 6, rgba("#2b2d38"))
        c.line(3, 10, 12, 10, rgba("#5d6378"), 1)
        c.poly([(4, 10), (7, 3), (10, 10)], rgba("#ff7b29"))
        c.poly([(6, 10), (8, 5), (11, 10)], rgba("#ffd97d"))
    tile_rect(sheet, 5, 5, brazier_stand)

    sheet.save_png(path)


def draw_pagoda(c: Canvas, bx: int, by: int, tiers: int, w: int, col, lit_col=None):
    for t in range(tiers):
        tw = w - t * 6
        ty = by - t * 18
        c.rect(bx - tw // 2, ty - 12, tw, 12, col)
        if lit_col and tw > 12:
            c.rect(bx - 3, ty - 9, 6, 5, lit_col)
        # Curved roof eave
        roof_w = tw + 12
        c.poly([
            (bx - roof_w // 2, ty - 12),
            (bx, ty - 20),
            (bx + roof_w // 2, ty - 12),
        ], col)
        # Upturned tips
        c.line(bx - roof_w // 2, ty - 12, bx - roof_w // 2 - 3, ty - 15, col, 2)
        c.line(bx + roof_w // 2, ty - 12, bx + roof_w // 2 + 3, ty - 15, col, 2)
    # Spire
    top_y = by - tiers * 18
    c.line(bx, top_y - 2, bx, top_y - 16, col, 2)


def generate_theme_backgrounds(bg_dir: str):
    W, H = 480, 270
    themes = [
        {"name": "flashback", "sky_top": "#12070d", "sky_bot": "#3b1019", "moon": "#ff5964", "moon_glow": "#8a1624",
         "far": "#1f0b12", "mid": "#2d111a", "win": "#ff8c3a", "fire": True},
        {"name": "alley", "sky_top": "#090d1a", "sky_bot": "#172038", "moon": "#dbe8ff", "moon_glow": "#3a4f7a",
         "far": "#111729", "mid": "#1b2238", "win": "#ffb84d", "fire": False},
        {"name": "market", "sky_top": "#110d21", "sky_bot": "#2d1c3d", "moon": "#ffe5a3", "moon_glow": "#6e463b",
         "far": "#1b1430", "mid": "#261a3b", "win": "#ff6b4a", "fire": False},
        {"name": "dojo", "sky_top": "#140e18", "sky_bot": "#2b1c24", "moon": "#f5d7b0", "moon_glow": "#633c2e",
         "far": "#1c131c", "mid": "#261921", "win": "#ffd97d", "fire": False},
        {"name": "fortress", "sky_top": "#0b0d17", "sky_bot": "#291826", "moon": "#ff857a", "moon_glow": "#5e1c2b",
         "far": "#141421", "mid": "#1e1b2b", "win": "#ff7b3b", "fire": True},
        {"name": "sanctum", "sky_top": "#14060b", "sky_bot": "#470e1a", "moon": "#ff384c", "moon_glow": "#8c1122",
         "far": "#1c0911", "mid": "#290d18", "win": "#ffd97d", "fire": True},
        {"name": "docks", "sky_top": "#07101f", "sky_bot": "#132942", "moon": "#cde2ff", "moon_glow": "#2a4f78",
         "far": "#0b182b", "mid": "#122338", "win": "#ffb84d", "fire": False},
        {"name": "ravine", "sky_top": "#091718", "sky_bot": "#183333", "moon": "#d9f7e6", "moon_glow": "#295c54",
         "far": "#0d2120", "mid": "#142e2c", "win": "#ffd97d", "fire": False},
        {"name": "pagoda", "sky_top": "#120a1c", "sky_bot": "#381533", "moon": "#ff9e80", "moon_glow": "#6e1c3b",
         "far": "#1b0e26", "mid": "#261230", "win": "#ff7b3b", "fire": True},
    ]

    rng = random.Random(42)
    for th in themes:
        # Layer 0: Sky + Moon + Clouds (tileable horizontally)
        sky = Canvas(W, H)
        st = rgba(th["sky_top"])
        sb = rgba(th["sky_bot"])
        for y in range(H):
            t = y / (H - 1)
            r = int(st[0] + (sb[0] - st[0]) * t)
            g = int(st[1] + (sb[1] - st[1]) * t)
            b = int(st[2] + (sb[2] - st[2]) * t)
            sky.line(0, y, W - 1, y, (r, g, b, 255))

        # Subtle stars
        for _ in range(45):
            sx = rng.randint(0, W - 1)
            sy = rng.randint(8, H // 2)
            sky.set(sx, sy, (220, 230, 255, rng.randint(70, 170)))

        # Glowing Moon
        mx, my = 355, 68
        m_glow = rgba(th["moon_glow"], 65)
        sky.circle(mx, my, 46, m_glow)
        sky.circle(mx, my, 36, (m_glow[0], m_glow[1], m_glow[2], 95))
        sky.circle(mx, my, 27, rgba(th["moon"]))
        # Subtle moon craters
        sky.circle(mx - 7, my - 5, 5, (200, 180, 180, 40))
        sky.circle(mx + 8, my + 6, 7, (180, 160, 160, 35))

        # Soft horizontal cloud streaks wrapping around W
        for ci in range(7):
            cy = 35 + ci * 22
            cx = (ci * 93) % W
            cw = 90 + (ci % 3) * 35
            for ox in (-W, 0, W):
                sky.ellipse(cx + ox, cy, cw * 0.5, 4, (255, 220, 220, 16))
        sky.save_png(f"{bg_dir}/bg_{th['name']}_sky.png")

        # Layer 1: Far Mountains & Pagodas (transparent sky, tileable!)
        far = Canvas(W, H)
        fcol = rgba(th["far"])
        # Mountain ridge repeating cleanly at 0 and W
        pts = [(0, H)]
        for x in range(0, W + 16, 16):
            ang = (x / W) * math.pi * 2.0
            my_r = 165 - int(26 * math.sin(ang * 2.0) + 14 * math.cos(ang * 3.0))
            pts.append((x, my_r))
        pts.append((W, H))
        far.poly(pts, fcol)

        # Distant pagoda & castle silhouettes
        draw_pagoda(far, 110, 178, 3, 28, fcol, rgba(th["win"], 160))
        draw_pagoda(far, 310, 186, 4, 34, fcol, rgba(th["win"], 140))
        far.save_png(f"{bg_dir}/bg_{th['name']}_far.png")

        # Layer 2: Midground Architecture (tileable horizontally)
        mid = Canvas(W, H)
        mcol = rgba(th["mid"])
        wcol = rgba(th["win"])
        if th["name"] == "dojo":
            # Indoor dojo beams + translucent shoji panels
            mid.rect(0, 45, W, H - 45, (mcol[0], mcol[1], mcol[2], 210))
            for bx in range(0, W, 80):
                # Shoji window
                mid.rect(bx + 12, 72, 56, 110, (wcol[0], wcol[1], wcol[2], 55))
                for gy in range(72, 185, 18):
                    mid.line(bx + 12, gy, bx + 68, gy, mcol, 2)
                for gx in range(bx + 12, bx + 70, 14):
                    mid.line(gx, 72, gx, 182, mcol, 2)
                # Wooden pillar
                mid.rect(bx, 45, 10, H - 45, rgba("#160e14"))
        elif th["name"] == "sanctum":
            # Grand throne hall lattice & crimson banners
            for bx in range(0, W, 96):
                mid.rect(bx, 35, 14, H - 35, rgba("#17080e"))
                mid.rect(bx + 14, 35, 68, 12, rgba("#380d18"))
                # Circular ornate window
                mid.circle(bx + 48, 118, 24, (wcol[0], wcol[1], wcol[2], 45))
                mid.line(bx + 24, 118, bx + 72, 118, mcol, 2)
                mid.line(bx + 48, 94, bx + 48, 142, mcol, 2)
        elif th["name"] == "ravine":
            # Tall bamboo stalks & torii bridge silhouette
            for bx in range(10, W, 36):
                bw = 3 if (bx % 72 == 10) else 2
                mid.rect(bx, 30, bw, H - 30, mcol)
                for seg in range(50, H - 20, 28):
                    mid.line(bx - 1, seg, bx + bw + 1, seg, rgba("#254a45"), 1)
        elif th["name"] == "docks":
            # Harbor warehouses, dock pilings & lantern posts
            for i in range(5):
                bx = i * 96
                mid.rect(bx + 8, H - 92, 68, 92, mcol)
                mid.poly([(bx + 4, H - 92), (bx + 42, H - 108), (bx + 80, H - 92)], mcol)
                mid.rect(bx + 26, H - 72, 16, 16, (wcol[0], wcol[1], wcol[2], 150))
                mid.line(bx + 84, H - 110, bx + 84, H, rgba("#0d1726"), 2)
                mid.circle(bx + 84, H - 106, 5, (wcol[0], wcol[1], wcol[2], 180))
        else:
            # Town roofs, alley buildings, market eaves, fortress battlements
            for i in range(6):
                bx = i * 80
                bh = 85 + (i % 3) * 22
                by = H - bh
                mid.rect(bx + 2, by, 76, bh, mcol)
                # Sloped eaves
                mid.poly([(bx - 4, by), (bx + 40, by - 18), (bx + 84, by)], mcol)
                # Lit windows
                for wy in (by + 18, by + 44):
                    if (i + wy) % 2 == 0:
                        mid.rect(bx + 18, wy, 14, 16, (wcol[0], wcol[1], wcol[2], 170))
                        mid.rect(bx + 46, wy, 14, 16, (wcol[0], wcol[1], wcol[2], 130))
                if th["fire"] and i % 2 == 1:
                    mid.circle(bx + 40, by - 12, 14, rgba("#ff5e2b", 60))

        mid.save_png(f"{bg_dir}/bg_{th['name']}_mid.png")
