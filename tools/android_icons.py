"""Android launcher icons and the store icon, made from the cheering hero of art/raw/hero_sheet_a.jpg.

    python tools/android_icons.py

Writes mipmap-*/ic_launcher.png, ic_launcher_round.png (API 24-25), ic_launcher_foreground.png (adaptive
icon, API 26+) and fastlane/metadata/android/<lang>/images/icon.png (512x512 for the store).
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from build_world import grid_pick, key_out, raw

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / 'android' / 'app' / 'src' / 'main' / 'res'
STORE = ROOT / 'fastlane' / 'metadata' / 'android'
SKY_TOP, SKY_BOTTOM = (120, 196, 245), (52, 132, 214)   # keep in sync with ic_launcher_background
DENSITIES = {'mdpi': 1, 'hdpi': 1.5, 'xhdpi': 2, 'xxhdpi': 3, 'xxxhdpi': 4}
ROW, COL, ROWS, COLS = 3, 3, 4, 8                       # the cheering frame, arms up


def hero():
    return grid_pick(key_out(raw('hero_sheet_a.jpg')), ROWS, COLS)[(ROW, COL)]


def fit(img, box):
    """img scaled to fit a box x box square, centred on a transparent canvas of that size.
    Enlarged by whole pixels first so the painted pixel art stays crisp."""
    k = box / max(img.size)
    if k > 1:
        img = img.resize((img.width * int(k), img.height * int(k)), Image.NEAREST)
        k = box / max(img.size)
    small = img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.LANCZOS)
    out = Image.new('RGBA', (box, box))
    out.alpha_composite(small, ((box - small.width) // 2, (box - small.height) // 2))
    return out


def with_shadow(img):
    a = np.asarray(img.split()[3]).astype(np.float32) * 0.45
    shadow = Image.fromarray(a.astype(np.uint8)).filter(ImageFilter.GaussianBlur(img.width / 60))
    out = Image.new('RGBA', img.size)
    out.paste((20, 40, 70, 255), (round(img.width * 0.015), round(img.width * 0.025)), shadow)
    out.alpha_composite(img)
    return out


def sky(size):
    t = np.linspace(0, 1, size)[:, None, None]
    rgb = np.array(SKY_TOP) * (1 - t) + np.array(SKY_BOTTOM) * t
    img = np.broadcast_to(rgb, (size, size, 3)).astype(np.uint8)
    return Image.fromarray(img).convert('RGBA')


def badge(size, figure, shape):
    """The hero on the sky: 'round' and 'rounded' with a margin like the system icons, 'square' full bleed
    (the store masks it itself)."""
    big = size * 4
    margin = round(big * 0.04)
    mask = Image.new('L', (big, big), 255 if shape == 'square' else 0)
    draw = ImageDraw.Draw(mask)
    box = (margin, margin, big - margin - 1, big - margin - 1)
    if shape == 'round':
        draw.ellipse(box, fill=255)
    elif shape == 'rounded':
        draw.rounded_rectangle(box, radius=big * 0.2, fill=255)
    out = Image.new('RGBA', (big, big))
    out.paste(sky(big), (0, 0), mask)
    out.alpha_composite(with_shadow(fit(figure, round(big * 0.74))), (round(big * 0.13), round(big * 0.12)))
    return out.resize((size, size), Image.LANCZOS)


def foreground(size):
    """Adaptive foreground: 108 dp canvas, the hero inside the 66 dp safe circle."""
    out = Image.new('RGBA', (size, size))
    inner = round(size * 64 / 108)
    out.alpha_composite(with_shadow(fit(hero_img, inner)), ((size - inner) // 2, (size - inner) // 2))
    return out


def save(img, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(path, optimize=True)
    print('wrote', path.relative_to(ROOT))


hero_img = hero()

if __name__ == '__main__':
    for name, k in DENSITIES.items():
        folder = RES / f'mipmap-{name}'
        save(badge(round(48 * k), hero_img, 'rounded'), folder / 'ic_launcher.png')
        save(badge(round(48 * k), hero_img, 'round'), folder / 'ic_launcher_round.png')
        save(foreground(round(108 * k)), folder / 'ic_launcher_foreground.png')
    store = badge(512, hero_img, 'square')
    for lang in ('en-US', 'ru-RU'):
        save(store, STORE / lang / 'images' / 'icon.png')
