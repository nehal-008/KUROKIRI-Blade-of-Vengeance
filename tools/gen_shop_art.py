#!/usr/bin/env python3
"""Generates UI sword sprites and forge/upgrade icons for Pause Armory & Shrine Forge."""
import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(SCRIPT_DIR)
sys.path.insert(0, SCRIPT_DIR)

from pixel_core import Canvas, rgba, OUTLINE


def _draw_sword_frame(style: str) -> Canvas:
    """Draws one 80x20 pixel-art katana (hilt left, blade right) matching game outline style."""
    c = Canvas(80, 20)

    palettes = {
        "murasame": {
            "blade": rgba("#b8cbe0"), "spine": rgba("#6e829e"), "edge": rgba("#eef8ff"),
            "guard": rgba("#7889a3"), "guard_hi": rgba("#cdddf0"),
            "wrap_a": rgba("#233b6e"), "wrap_b": rgba("#152342"), "pommel": rgba("#8ea2bd"),
            "glow": (185, 225, 255, 130),
        },
        "kurogane": {
            "blade": rgba("#383344"), "spine": rgba("#1e1a26"), "edge": rgba("#ff9d3b"),
            "guard": rgba("#4a3a3a"), "guard_hi": rgba("#d98b3c"),
            "wrap_a": rgba("#6b2323"), "wrap_b": rgba("#3b1216"), "pommel": rgba("#c98038"),
            "glow": (255, 155, 55, 155),
        },
        "hayabusa": {
            "blade": rgba("#a4dce0"), "spine": rgba("#4d8a96"), "edge": rgba("#e8fffb"),
            "guard": rgba("#45b8a8"), "guard_hi": rgba("#b8fff2"),
            "wrap_a": rgba("#1c6e68"), "wrap_b": rgba("#10403e"), "pommel": rgba("#7ae8d5"),
            "glow": (110, 245, 215, 145),
        },
        "kitsune": {
            "blade": rgba("#4c3242"), "spine": rgba("#291926"), "edge": rgba("#ff4d73"),
            "guard": rgba("#d49b35"), "guard_hi": rgba("#ffe28a"),
            "wrap_a": rgba("#a81c3a"), "wrap_b": rgba("#241420"), "pommel": rgba("#e6b045"),
            "glow": (255, 85, 115, 165),
        },
        "tengu": {
            "blade": rgba("#cfc4f2"), "spine": rgba("#6d599e"), "edge": rgba("#ffffff"),
            "guard": rgba("#e0aa3e"), "guard_hi": rgba("#fff0a8"),
            "wrap_a": rgba("#572c8c"), "wrap_b": rgba("#2a134a"), "pommel": rgba("#f2c14e"),
            "glow": (215, 145, 255, 165),
        },
    }
    p = palettes[style]

    # 1. Blade geometry (x = 26..74)
    is_heavy = (style == "kurogane")
    is_slim = (style == "hayabusa")
    x_start, x_end = 26, (75 if is_heavy else 73)

    for x in range(x_start, x_end + 1):
        t = (x - x_start) / float(x_end - x_start)
        curve = 2.4 * (t ** 1.65)
        cy = 10.6 - curve
        half_w = 2.3 if is_heavy else (1.1 if is_slim else 1.55)
        if t > 0.86:
            tip_t = (t - 0.86) / 0.14
            half_w = max(0.3, half_w * (1.0 - tip_t * 0.85))

        top_y = int(round(cy - half_w))
        bot_y = int(round(cy + half_w))

        # Notched spine detail for Kurogane-Bane
        if is_heavy and x in (40, 48, 56, 64):
            top_y += 1

        for y in range(top_y, bot_y + 1):
            if y == top_y:
                col = p["spine"]
            elif y == bot_y:
                col = p["edge"]
            else:
                col = p["blade"]
            c.set(x, y, col, False)

        # Wavy hamon / rune accents along the blade body
        if style == "murasame" and (x % 6 in (0, 1)) and t < 0.88:
            c.set(x, bot_y - 1, rgba("#d9efff"), False)
        elif style == "kurogane" and t < 0.90:
            c.set(x, bot_y - 1, rgba("#cc5522") if (x % 3 == 0) else rgba("#593338"), False)
        elif style == "kitsune" and (x % 4 in (0, 1)) and t < 0.88:
            c.set(x, bot_y - 1, rgba("#c7264b"), False)
        elif style == "tengu" and (x % 5 == 0) and 0.12 < t < 0.84:
            c.set(x, int(round(cy)), rgba("#9b6bff"), False)

    # 2. Habaki (blade collar)
    c.rect(24, 9, 2, 4, p["pommel"], False)

    # 3. Tsuka (wrapped hilt, x = 5..21)
    for x in range(6, 21):
        diamond = ((x // 2) % 2 == 0)
        c.set(x, 9, p["wrap_b"], False)
        c.set(x, 10, p["wrap_a"] if diamond else p["wrap_b"], False)
        c.set(x, 11, p["wrap_b"] if diamond else p["wrap_a"], False)
        c.set(x, 12, p["wrap_b"], False)
    # Kashira (pommel cap)
    c.rect(4, 9, 2, 4, p["pommel"], False)

    # 4. Tsuba (distinct guard silhouette per blade)
    if style == "murasame":
        c.rect(21, 7, 3, 8, p["guard"], False)
        c.rect(22, 8, 1, 6, p["guard_hi"], False)
    elif style == "kurogane":
        c.rect(20, 6, 4, 10, p["guard"], False)
        c.rect(21, 7, 2, 8, p["guard_hi"], False)
    elif style == "hayabusa":
        c.poly([(20, 6), (24, 8), (24, 13), (20, 15), (22, 10)], p["guard"])
        c.line(21, 7, 23, 10, p["guard_hi"])
        c.line(21, 14, 23, 11, p["guard_hi"])
    elif style == "kitsune":
        c.rect(21, 6, 3, 10, p["guard"], False)
        c.set(20, 7, p["guard_hi"], False)
        c.set(20, 14, p["guard_hi"], False)
        c.rect(22, 8, 1, 6, rgba("#ff4d73"), False)
    elif style == "tengu":
        c.rect(21, 5, 3, 12, p["guard"], False)
        c.set(20, 6, p["guard_hi"], False)
        c.set(24, 6, p["guard_hi"], False)
        c.set(20, 15, p["guard_hi"], False)
        c.set(24, 15, p["guard_hi"], False)
        c.rect(22, 7, 1, 8, rgba("#b580ff"), False)

    # Crisp 1px dark outline matching game sprites (alpha >= 200 gets outlined)
    c.add_outline(OUTLINE)

    # 5. Soft glow/aura accents added AFTER outline so they stay luminous
    glow = p["glow"]
    if style == "murasame":
        for gx, gy in [(36, 7), (52, 6), (66, 6)]:
            c.set(gx, gy, glow)
    elif style == "kurogane":
        for gx in range(30, 72, 6):
            c.set(gx, 13, glow)
            c.set(gx + 2, 14, (255, 110, 40, 95))
    elif style == "hayabusa":
        c.line(32, 6, 48, 5, (110, 245, 215, 125))
        c.line(46, 14, 64, 13, (110, 245, 215, 110))
    elif style == "kitsune":
        for fx, fy in [(34, 5), (49, 4), (63, 5), (56, 14)]:
            c.circle(fx, fy, 1.3, glow)
            c.set(fx, fy, (255, 215, 140, 235))
    elif style == "tengu":
        for rx, ry in [(33, 5), (47, 4), (61, 4), (42, 14), (69, 6)]:
            c.circle(rx, ry, 1.2, glow)
            c.set(rx, ry, (255, 245, 255, 230))

    return c


def generate_swords_ui_sheet(path: str):
    """80x100 sheet: 5 rows of 80x20 sprites matching SwordId order 0..4."""
    order = ["murasame", "kurogane", "hayabusa", "kitsune", "tengu"]
    sheet = Canvas(80, 20 * len(order))
    for i, style in enumerate(order):
        sheet.blit(_draw_sword_frame(style), 0, i * 20)
    sheet.save_png(path)


def _icon_from_grid(rows, palette, glow_pixels=()):
    """Renders a 22x22 pixel-art grid centered in a 24x24 outlined icon."""
    c = Canvas(24, 24)
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            col = palette.get(ch)
            if col is not None:
                c.set(x + 1, y + 1, col, False)
    c.add_outline(OUTLINE)
    for gx, gy, gcol in glow_pixels:
        c.set(gx, gy, gcol, True)
    return c


def generate_shop_icons_sheet(path: str):
    """144x24 sheet: 6 icons of 24x24 (Kunai, Whetstone, Charm, Focus, Refill, Anvil)."""
    sheet = Canvas(24 * 6, 24)

    # 0: Kunai Duo (Kunai Pouch)
    kunai_pal = {
        "W": rgba("#ffffff"), "S": rgba("#dce8f7"), "M": rgba("#91a4c2"),
        "D": rgba("#52617a"), "R": rgba("#e0384c"), "r": rgba("#8a1b2b"),
        "G": rgba("#ffd166"), "g": rgba("#b57f24"),
    }
    kunai_grid = [
        "......................",
        "..................W...",
        ".................WSD..",
        "................WSMMD.",
        "..............WWSMMDD.",
        ".............WSSMMMD..",
        "............WSSMMMD...",
        "...........WSMMMMD....",
        "..........WSMMMMD.....",
        ".........WSMMMDD....W.",
        ".........SMMMDD....WSD",
        "........gMMDD.....WSMD",
        ".......RRgDD.....WSMMD",
        "......rRRg......WSMMD.",
        ".....RrRg......WSMDD..",
        "....gRr.......WSMDD...",
        "..GGGg.......gSMDD....",
        ".G...G......RRgDD.....",
        ".G...G.....rRRg.......",
        "..GGG.....GGGg........",
        ".........G...G........",
        "..........GGG.........",
    ]
    sheet.blit(_icon_from_grid(kunai_grid, kunai_pal), 0, 0)

    # 1: Whetstone & Gleaming Blade (+15% ATK)
    whet_pal = {
        "W": rgba("#ffffff"), "S": rgba("#d8ebff"), "M": rgba("#78869e"),
        "D": rgba("#495366"), "L": rgba("#b0bfd4"), "l": rgba("#dce8f7"),
        "B": rgba("#a86434"), "b": rgba("#69391a"),
        "Y": rgba("#ffb833"), "H": rgba("#fff7b8"),
    }
    whet_grid = [
        "......................",
        "..................WW..",
        ".................WSS..",
        "................WSMD..",
        "...............WSMDD..",
        "........Y.....WSMDD...",
        ".......YHY...WSMDD....",
        "........Y...WSMDD.....",
        "...........WSMDD...Y..",
        ".....LLLLLWSMDD...YHY.",
        "....LLLLLWSMDDlLLL.Y..",
        "...LLLLlWSMDDllLLLL...",
        "..LLLLllSMDDlllLLLLL..",
        ".MMMMMMMMMMMMDDDDDDDD.",
        ".MMMMMMMMMMMMDDDDDDDD.",
        ".MMMMMMMMMMMMDDDDDDDD.",
        ".BBBBBBBBBBBBbbbbbbbb.",
        ".BBBBBBBBBBBBbbbbbbbb.",
        "..BBBBBBBBBBBbbbbbbb..",
        "..BBBB..........bbbb..",
        "......................",
        "......................",
    ]
    whet_glow = [
        (8, 6, (255, 220, 110, 140)), (10, 6, (255, 220, 110, 140)),
        (9, 5, (255, 220, 110, 140)), (9, 7, (255, 220, 110, 140)),
    ]
    sheet.blit(_icon_from_grid(whet_grid, whet_pal, whet_glow), 24, 0)

    # 2: Posture Charm (Omamori Talisman)
    charm_pal = {
        "G": rgba("#f5c147"), "g": rgba("#b37c1e"), "H": rgba("#fff3b0"),
        "R": rgba("#cf2743"), "L": rgba("#ff5974"), "r": rgba("#821428"),
    }
    charm_grid = [
        "......................",
        ".........GGGG.........",
        "........G....G........",
        "........G.HH.G........",
        ".......G.GHHG.G.......",
        "......GGGGGGGGGG......",
        ".....GLRRRRRRRRgG.....",
        ".....GLRRRRRRRRrG.....",
        "....GLLRRGHHGRRrrG....",
        "....GLLRGHHHHGRrrG....",
        "....GLLRGHGGHGRrrG....",
        "....GLLRGHGGHGRrrG....",
        "....GLLRGHHHHGRrrG....",
        "....GLLRRGHHGRRrrG....",
        "....GLLRRRRRRRRrrG....",
        "....GLLRRGGGGRRrrG....",
        "....GLLRRRRRRRRrrG....",
        "....GGGGGGGGGGGGGG....",
        "......G........G......",
        ".....GRG......GRG.....",
        ".....RrR......RrR.....",
        "......................",
    ]
    sheet.blit(_icon_from_grid(charm_grid, charm_pal), 48, 0)

    # 3: Focus Vessel (Spirit Gourd / Hyotan)
    gourd_pal = {
        "B": rgba("#d49450"), "b": rgba("#855022"),
        "W": rgba("#e8ffff"), "L": rgba("#6ef2ff"),
        "C": rgba("#28a6c2"), "d": rgba("#14556b"),
        "R": rgba("#e6324b"), "G": rgba("#ffd166"), "g": rgba("#b57f24"),
    }
    gourd_grid = [
        "......................",
        ".........BBbb.........",
        ".........BBbb.........",
        "........GCCCCg........",
        ".......CLCCCCdd.......",
        "......CLWCCCCCdd......",
        "......CLWCCCCCdd......",
        ".......CLCCCCdd.......",
        "........LCCCdd........",
        ".......RRRGGGRR.......",
        "........RRGGRRRG......",
        ".......CLCCCCdd.R.....",
        "......CLWCCCCCdd......",
        ".....CLLWCCCCCCdd.....",
        ".....CLWWCCCCCCdd.....",
        ".....CLWCCCCCCCdd.....",
        ".....CLCCCCCCCCdd.....",
        "......CLCCCCCCdd......",
        ".......CLCCCCdd.......",
        "........CCCCCC........",
        ".........dddd.........",
        "......................",
    ]
    gourd_glow = [
        (5, 6, (95, 240, 255, 165)), (19, 8, (95, 240, 255, 150)),
        (4, 15, (95, 240, 255, 130)), (19, 17, (95, 240, 255, 145)),
    ]
    sheet.blit(_icon_from_grid(gourd_grid, gourd_pal, gourd_glow), 72, 0)

    # 4: Supply Refill (Spirit Flask + Kunai + Mint Plus)
    refill_pal = {
        "W": rgba("#ffffff"), "S": rgba("#dce8f7"), "M": rgba("#8ea2bf"),
        "D": rgba("#4f5d75"), "R": rgba("#e0384c"), "r": rgba("#8a1b2b"),
        "G": rgba("#ffd166"), "g": rgba("#b57f24"),
        "B": rgba("#d49450"), "b": rgba("#855022"),
        "L": rgba("#6ef2ff"), "C": rgba("#28a6c2"), "d": rgba("#14556b"),
        "P": rgba("#7affb2"),
    }
    refill_grid = [
        "......................",
        "......................",
        "...P...........WS.....",
        "..PPP.........WSMD....",
        "...P.........WSSMMD...",
        ".............WSMMDD...",
        ".....BBb......SMMD....",
        ".....BBb.......gg.....",
        "....GCCCg......Rr.....",
        ".....CCd.......rR.....",
        "....CLCCd......Rr.....",
        "...CLWCCCd.....GG.....",
        "..CLWWCCCCd...G..G....",
        "..CLWCCCCCd...G..G....",
        "..CLCCCCCCd....GG.....",
        "..CLCCCCCCd...........",
        "..CLCCCCCCd...........",
        "...CCCCCCd............",
        "....CCCCd.............",
        ".....ddd..............",
        "......................",
        "......................",
    ]
    refill_glow = [
        (4, 2, (122, 255, 178, 130)), (4, 6, (122, 255, 178, 130)),
        (2, 4, (122, 255, 178, 130)), (6, 4, (122, 255, 178, 130)),
    ]
    sheet.blit(_icon_from_grid(refill_grid, refill_pal, refill_glow), 96, 0)

    # 5: Forge Anvil, Molten Steel & Hammer
    anvil_pal = {
        "L": rgba("#c4d0e6"), "M": rgba("#6b758c"), "D": rgba("#3b4152"),
        "B": rgba("#b06a38"), "b": rgba("#6e3d1c"),
        "H": rgba("#fff7b8"), "Y": rgba("#ffb733"), "O": rgba("#e64b22"),
    }
    anvil_grid = [
        "......................",
        "......................",
        "...........LLMMD...Y..",
        "...BBBBBBBBMMMMD..YHY.",
        "...bbbbbbbbMMMMD...Y..",
        "...........DDDDD......",
        ".........O......O.....",
        "........YHY...........",
        ".......OYYYYOO........",
        "......OOHHHHYOO.......",
        "..LLLLLLLLLLLLLLLLLL..",
        ".LMMMMMMMMMMMMMMMMMD..",
        "..DMMMMMMMMMMMMMMMDD..",
        "....DDDMMMMMMMMMDDD...",
        ".......MMMMMMMMDD.....",
        ".......MMMMMMMDDD.....",
        "......MMMMMMMMDDDD....",
        ".....MMMMMMMMDDDDDD...",
        "....DDDDDDDDDDDDDDDD..",
        "......................",
        "......................",
        "......................",
    ]
    anvil_glow = [
        (9, 9, (255, 180, 60, 150)), (15, 9, (255, 140, 45, 140)),
        (18, 5, (255, 220, 110, 140)),
    ]
    sheet.blit(_icon_from_grid(anvil_grid, anvil_pal, anvil_glow), 120, 0)

    sheet.save_png(path)


def generate_shop_art(sprites_dir: str):
    os.makedirs(sprites_dir, exist_ok=True)
    generate_swords_ui_sheet(os.path.join(sprites_dir, "swords_ui.png"))
    generate_shop_icons_sheet(os.path.join(sprites_dir, "shop_icons.png"))


if __name__ == "__main__":
    sprites = os.path.join(ROOT_DIR, "assets", "sprites")
    generate_shop_art(sprites)
    print(f"Generated swords_ui.png and shop_icons.png in {sprites}")