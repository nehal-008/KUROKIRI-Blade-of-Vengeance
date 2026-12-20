#!/usr/bin/env python3
"""Master asset generator for Kurokiri: Blade of Vengeance."""
import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(SCRIPT_DIR)
sys.path.insert(0, SCRIPT_DIR)

from pixel_core import generate_font_atlas
from gen_sprites import generate_all_sprites
from gen_shop_art import generate_shop_art
from gen_world_art import generate_tileset, generate_theme_backgrounds
from gen_audio import generate_bgm, generate_sfx


def main():
    assets = os.path.join(ROOT_DIR, "assets")
    dirs = [
        os.path.join(assets, "fonts"),
        os.path.join(assets, "sprites"),
        os.path.join(assets, "tiles"),
        os.path.join(assets, "backgrounds"),
        os.path.join(assets, "audio"),
    ]
    for d in dirs:
        os.makedirs(d, exist_ok=True)

    print("Generating bitmap font...")
    generate_font_atlas(os.path.join(assets, "fonts", "pixel_font.png"))

    print("Generating pixel-art spritesheets, effects, and portraits...")
    generate_all_sprites(os.path.join(assets, "sprites"))

    print("Generating Shrine Forge and Armory UI art...")
    generate_shop_art(os.path.join(assets, "sprites"))

    print("Generating tileset and parallax backgrounds...")
    generate_tileset(os.path.join(assets, "tiles", "tileset_master.png"))
    generate_theme_backgrounds(os.path.join(assets, "backgrounds"))

    print("Synthesizing Japanese pentatonic BGM and combat SFX...")
    generate_bgm(os.path.join(assets, "audio"))
    generate_sfx(os.path.join(assets, "audio"))

    print("All assets generated successfully!")


if __name__ == "__main__":
    main()
