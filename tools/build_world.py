"""Builds the HD world from generated art: the hero, effects, one shared tileset and the screens.

    python tools/build_world.py     # writes assets/hd/*, previews go to tmp_view/world_*.png

The game world keeps its 640x240 coordinates; HD art has S = 3 texels per world pixel,
so on a 1920x1080 display (the 640x360 logical screen times 3) every texel is exactly one pixel:
a 48x48 tile covers a 16x16 map cell and the hero's 96x72 frame covers 32x24.
Screens: regions of two or three screens, see regions.py (the overworld) and halloween.py.
"""
import json
import shutil
import time
from collections import deque
from math import ceil, cos, hypot, pi, sin
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / 'art' / 'raw'
GENERATED = Path.home() / '.cursor' / 'projects' / 'd-Projects-cpp-dizzy' / 'assets'
HD_SRC = ROOT / 'art' / 'hd_src'
OUT = ROOT / 'assets' / 'hd'
PREVIEW = ROOT / 'tmp_view'

S = 3                   # texels per world pixel
T = 16 * S              # tile size in texels
W, H = 40, 15           # map size in tiles
COLUMNS = 32            # tileset columns
GROUND_ROW = 13         # top of the ground: world y = 208, a standing hero has y = 186

FRAME_W, FRAME_H = 32 * S, 24 * S   # hero frame in texels
HERO_HEIGHT = 22 * S                # standing hero: 22 world pixels, the hitbox height
HERO_CENTER_X = round(16.5 * S)     # Player draws the frame 4 px left of x, the hitbox centre is at x + 12.5
HERO_ROWS = 9
FX = 16 * S                         # effect frame in fx.png


def px(world):
    """World pixels -> texels."""
    return round(world * S)


def raw(name):
    path = RAW / name
    if not path.exists():
        RAW.mkdir(parents=True, exist_ok=True)
        shutil.copy(GENERATED / name, path)
    return Image.open(path).convert('RGB')


# ---------------------------------------------------------------- image helpers

def key_out(img, tol=100):
    """Magenta background -> transparent. The colour is sampled in the top-left corner."""
    rgb = np.asarray(img.convert('RGB')).astype(np.int32)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    bg = np.median(rgb[2:10, 2:10].reshape(-1, 3), axis=0).astype(np.int32)
    d = ((rgb - bg) ** 2).sum(axis=2)
    magenta = (r > 150) & (b > 100) & (g < r - 80) & (g < b - 40)
    alpha = ~((d < tol * tol) | magenta)
    # the background bleeds into the outline: peel pinkish edge pixels
    pinkish = (r > 80) & (b > 50) & (g < r - 35) & (g < b - 15)
    for _ in range(2):
        inner = np.zeros_like(alpha)
        inner[1:-1, 1:-1] = alpha[:-2, 1:-1] & alpha[2:, 1:-1] & alpha[1:-1, :-2] & alpha[1:-1, 2:]
        alpha &= ~(pinkish & ~inner)
    # what is left of the background in the outline: its magenta taken out of the colour
    hole = Image.fromarray(np.where(alpha, 0, 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5))
    near = (np.asarray(hole) > 0) & alpha
    m = np.where(near, np.maximum(0, np.minimum(r, b) - g), 0)
    out = np.dstack([r - m, g, b - m, np.where(alpha, 255, 0)]).astype(np.uint8)
    out[~alpha, :3] = 0
    return Image.fromarray(out, 'RGBA')


def shrink(img, size):
    """Resize with premultiplied alpha, then make the alpha binary for crisp sprite edges."""
    down = size[0] <= img.width
    small = img.convert('RGBa').resize(size, Image.BOX if down else Image.LANCZOS).convert('RGBA')
    if down and size[0] < img.width * 0.8:
        # the soft painting loses its edges when shrunk: they are brought back
        alpha = small.getchannel('A')
        small = small.convert('RGB').filter(ImageFilter.UnsharpMask(radius=1.2, percent=90, threshold=2)).convert('RGBA')
        small.putalpha(alpha)
    px = small.load()
    for y in range(small.height):
        for x in range(small.width):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255) if a >= 128 else (0, 0, 0, 0)
    return small


def scaled(img, k):
    return shrink(img, (max(1, round(img.width * k)), max(1, round(img.height * k))))


def fit(sprite, w, h):
    return shrink(sprite, (w, h))


def fit_width(sprite, w):
    return shrink(sprite, (w, max(1, round(sprite.height * w / sprite.width))))


def fit_height(sprite, h):
    return shrink(sprite, (max(1, round(sprite.width * h / sprite.height)), h))


def components(img, cell=4, gap=2):
    """Bounding boxes of separate pictures on a sheet, small gaps are bridged."""
    alpha = img.getchannel('A')
    gw, gh = img.width // cell, img.height // cell
    small = alpha.resize((gw, gh), Image.BOX).load()
    occupied = [[small[x, y] > 40 for x in range(gw)] for y in range(gh)]
    seen = [[False] * gw for _ in range(gh)]
    found = []
    for y in range(gh):
        for x in range(gw):
            if not occupied[y][x] or seen[y][x]:
                continue
            queue = deque([(x, y)])
            seen[y][x] = True
            x0, y0, x1, y1, n = x, y, x, y, 0
            while queue:
                cx, cy = queue.popleft()
                n += 1
                x0, y0, x1, y1 = min(x0, cx), min(y0, cy), max(x1, cx), max(y1, cy)
                for dy in range(-gap, gap + 1):
                    for dx in range(-gap, gap + 1):
                        nx, ny = cx + dx, cy + dy
                        if 0 <= nx < gw and 0 <= ny < gh and occupied[ny][nx] and not seen[ny][nx]:
                            seen[ny][nx] = True
                            queue.append((nx, ny))
            box = (x0 * cell, y0 * cell, (x1 + 1) * cell, (y1 + 1) * cell)
            tight = img.crop(box).getbbox()
            if tight:
                found.append((n, (box[0] + tight[0], box[1] + tight[1], box[0] + tight[2], box[1] + tight[3])))
    return found


def grid_pick(img, rows, cols):
    """The biggest picture in every cell of a rows x cols sheet."""
    cw, ch = img.width / cols, img.height / rows
    best = {}
    for n, (x0, y0, x1, y1) in components(img):
        key = (int((y0 + y1) / 2 // ch), int((x0 + x1) / 2 // cw))
        if key not in best or best[key][0] < n:
            best[key] = (n, (x0, y0, x1, y1))
    picked = {k: img.crop(box) for k, (n, box) in best.items()}
    # pictures that touch a neighbour merge into it: fall back to what is inside the cell
    for key, cell in grid_cells(img, rows, cols).items():
        picked.setdefault(key, cell)
    return picked


# props redrawn at high resolution: a picture of four (left to right, top to bottom) -> their cells
HD_PARTS = {
    'forest': [
        ('fo_a.jpg', [(5, 0), (5, 2), (5, 3), (5, 5)]),
        ('fo_b.jpg', [(5, 6), (5, 4), (2, 2), (5, 7)]),
        ('fo_c.jpg', [(4, 7), (7, 3), (2, 6), None]),
    ],
    'dark': [
        ('df_critters_a.jpg', [(3, 3), (3, 4), (3, 5), (3, 6)]),
        ('df_critters_b.jpg', [(3, 2), (3, 7), (3, 0), None]),
        ('df_a.jpg', [(0, 1), (0, 2), (0, 3), (0, 4)]),
        ('df_b.jpg', [(0, 5), (0, 6), (0, 7), (1, 2)]),
        ('df_c.jpg', [(1, 1), (1, 4), (4, 0), (6, 3)]),
        ('df_d.jpg', [(4, 3), (4, 4), (6, 7), None]),
        ('df_e.jpg', [(5, 0), (5, 2), (5, 3), (5, 4)]),
        ('df_f.jpg', [(5, 5), (5, 6), None, None]),
    ],
    'mountain': [
        ('mt_a.jpg', [(1, 0), (1, 2), (2, 2), (2, 5)]),
        ('mt_b.jpg', [(2, 6), (2, 7), (3, 6), (3, 7)]),
        ('mt_c.jpg', [(3, 4), (3, 5), (4, 2), (4, 3)]),
        ('mt_d.jpg', [(4, 4), (4, 5), (4, 6), (4, 7)]),
        ('mt_e.jpg', [(5, 0), (5, 1), None, None]),
    ],
    'castle': [
        ('cs_a.jpg', [(2, 0), (2, 4), (2, 5), (6, 2)]),
        ('cs_b.jpg', [(3, 0), (3, 1), (3, 2), (3, 3)]),
        ('cs_c.jpg', [(3, 4), (3, 5), (3, 6), (4, 0)]),
        ('cs_d.jpg', [(4, 1), (4, 2), (4, 5), (4, 6)]),
        ('cs_e.jpg', [(5, 0), (5, 4), (5, 6), (5, 7)]),
        ('cs_f.jpg', [(6, 4), (6, 5), (6, 7), None]),
    ],
}


class Sheet:
    """The pictures of an 8x8 sheet of props. Those redrawn at high resolution (art/hd_src, four to a
    picture, see HD_PARTS) take the place of the old ones and come out the same size in the world."""

    def __init__(self, name, raw_name):
        self.old = grid_pick(key_out(raw(raw_name)), 8, 8)
        self.hd = {}
        for part, keys in HD_PARTS.get(name, []):
            path = HD_SRC / part
            if not path.exists():
                continue
            cells = grid_cells(key_out(Image.open(path)), 2, 2)
            for i, key in enumerate(keys):
                if key and (i // 2, i % 2) in cells:
                    self.hd[key] = cells[i // 2, i % 2]

    def __getitem__(self, key):
        return self.hd.get(key, self.old[key])

    def scaled(self, key, k):
        """The picture as big as the old one scaled by k (by area: a redrawn one may be a bit wider)."""
        old, img = self.old[key], self[key]
        f = k * ((old.width * old.height) / (img.width * img.height)) ** 0.5
        return scaled(img, f)


def grid_cells(img, rows, cols):
    """Everything inside every cell of a uniform sheet, trimmed: keeps sparks and halos with the picture
    but drops bits of the neighbours that reach over the cell border."""
    cw, ch = img.width // cols, img.height // rows
    cells = {}
    for r in range(rows):
        for c in range(cols):
            cell = img.crop((c * cw, r * ch, (c + 1) * cw, (r + 1) * ch))
            found = components(cell, cell=2, gap=2)
            if not found:
                cells[r, c] = Image.new('RGBA', (1, 1))
                continue
            main = max(found)[1]
            clean = Image.new('RGBA', cell.size)
            for n, (x0, y0, x1, y1) in found:
                touches = x0 <= 1 or y0 <= 1 or x1 >= cell.width - 1 or y1 >= cell.height - 1
                if (x0, y0, x1, y1) == main or not touches:
                    part = cell.crop((x0, y0, x1, y1))
                    clean.paste(part, (x0, y0), part)
            cells[r, c] = clean.crop(clean.getbbox())
    return cells


def on_tiles(sprite, w=None, h=None, align='bottom'):
    """Pads a sprite to a whole number of tiles: centred, standing on the bottom edge (or hanging from the top)."""
    w = w or ceil(sprite.width / T)
    h = h or ceil(sprite.height / T)
    canvas = Image.new('RGBA', (w * T, h * T))
    x = (canvas.width - sprite.width) // 2
    y = canvas.height - sprite.height if align == 'bottom' else 0
    canvas.paste(sprite, (x, y), sprite)
    return canvas


# ---------------------------------------------------------------- animation helpers

SWAY_FRAMES = 8


def sway(block, amp=2, hang=False):
    """A plant in the wind: the base stays, the far end leans by up to amp texels and back."""
    box = block.getbbox()
    top, bottom = box[1], box[3]
    span = max(1, bottom - top - 1)
    frames = []
    for a in (amp * sin(2 * pi * i / SWAY_FRAMES) for i in range(SWAY_FRAMES)):
        frame = Image.new('RGBA', block.size)
        for y in range(top, bottom):
            t = (y - top) / span if hang else (bottom - 1 - y) / span
            frame.paste(block.crop((0, y, block.width, y + 1)), (round(a * t), y))
        frames.append(frame)
    return frames


def wobble(block, frames=8, sx=0.04, sy=0.06):
    """Squash and stretch around the bottom centre: a springy mushroom, a breathing creature."""
    box = block.getbbox()
    sprite = block.crop(box)
    out = []
    for i in range(frames):
        s = sin(2 * pi * i / frames)
        w = max(1, round(sprite.width * (1 - sx * s)))
        h = max(1, round(sprite.height * (1 + sy * s)))
        frame = Image.new('RGBA', block.size)
        part = shrink(sprite, (w, h))
        frame.paste(part, (round((box[0] + box[2] - w) / 2), box[3] - h), part)
        out.append(frame)
    return out


def move_part(block, region, dx, dy):
    """The pixels of region (x0, y0, x1, y1, fractions of the picture's box) moved by dx, dy texels."""
    box = block.getbbox()
    bw, bh = box[2] - box[0], box[3] - box[1]
    r = (box[0] + round(region[0] * bw), box[1] + round(region[1] * bh),
         box[0] + round(region[2] * bw), box[1] + round(region[3] * bh))
    part = block.crop(r)
    out = block.copy()
    out.paste(Image.new('RGBA', part.size), r[:2])
    # pasted at every step of the way, so the moved part stretches over the seam instead of leaving a gap
    steps = max(abs(dx), abs(dy), 1)
    for k in range(steps + 1):
        out.paste(part, (r[0] + round(dx * k / steps), r[1] + round(dy * k / steps)), part)
    return out


def close_eyes(block, is_eye, band=(0.1, 0.36)):
    """Eyelids: the eyes (coloured irises and the dark pupils inside them) take the colour of the face
    around them, a dark line marks the shut eye. band: the rows of the picture's box with the eyes."""
    box = block.getbbox()
    p = block.load()
    top = round(box[1] + (box[3] - box[1]) * band[0])
    bottom = round(box[1] + (box[3] - box[1]) * band[1])
    iris = [(x, y) for y in range(top, bottom) for x in range(box[0], box[2]) if p[x, y][3] and is_eye(p[x, y])]
    if not iris:
        return block.copy()
    # two eyes: split at the widest gap between iris columns
    xs = sorted({x for x, _ in iris})
    gap = max(range(1, len(xs)), key=lambda i: xs[i] - xs[i - 1]) if len(xs) > 1 else 0
    split = xs[gap] if gap else xs[-1] + 1
    eyes = []
    for part in ([q for q in iris if q[0] < split], [q for q in iris if q[0] >= split]):
        if not part:
            continue
        x0, x1 = min(x for x, _ in part) - 1, max(x for x, _ in part) + 1
        y0, y1 = min(y for _, y in part) - 1, max(y for _, y in part) + 1
        eyes += [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)
                 if p[x, y][3] and (is_eye(p[x, y]) or sum(p[x, y][:3]) < 150)]
    eye_set = set(eyes)
    around = [p[x + dx, y + dy] for x, y in eyes for dx, dy in ((-2, 0), (2, 0), (0, -2), (0, 2))
              if (x + dx, y + dy) not in eye_set and p[x + dx, y + dy][3]]
    around.sort(key=sum)
    lid = around[len(around) // 2] if around else (90, 60, 40, 255)
    mid = sum(y for _, y in eyes) / len(eyes)
    out = block.copy()
    o = out.load()
    for x, y in eyes:
        o[x, y] = (40, 28, 22, 255) if abs(y - mid) < max(1, S / 2) else lid
    return out


def owl_frames(block):
    """Looks around and blinks now and then."""
    def is_eye(c):
        r, g, b, a = c
        return r > 150 and g > 90 and b < 90 and r - b > 80

    shut = close_eyes(block, is_eye)
    head = (0, 0, 1, 0.42)
    left, right = move_part(block, head, -px(0.7), 0), move_part(block, head, px(0.7), 0)
    return [block] * 6 + [shut] + [block] * 3 + [left] * 4 + [block] + [right] * 4 + [block] * 2 + [shut]


def goat_frames(block):
    """Grazing: dips its head and chews, then looks up again."""
    head = (0, 0, 0.42, 0.62)
    down = [move_part(block, head, 0, px(d)) for d in (0.7, 1.2, 1.5, 1.2, 1.5, 1.2, 1.5, 0.7)]
    return [block] * 8 + down + [block] * 4


def squash(block, sx=0.0, sy=0.0, dx=0, dy=0, anchor='bottom'):
    """The picture stretched by sx, sy (fractions) around its bottom centre (or its centre) and moved."""
    box = block.getbbox()
    sprite = block.crop(box)
    w, h = max(1, round(sprite.width * (1 + sx))), max(1, round(sprite.height * (1 + sy)))
    part = sprite if (w, h) == sprite.size else shrink(sprite, (w, h))
    x = round((box[0] + box[2] - w) / 2) + dx
    y = (box[3] - h if anchor == 'bottom' else round((box[1] + box[3] - h) / 2)) + dy
    frame = Image.new('RGBA', block.size)
    frame.paste(part, (x, y), part)
    return frame


def lit_pixels(block, is_lit):
    p = block.load()
    return [(x, y) for y in range(block.height) for x in range(block.width) if p[x, y][3] and is_lit(p[x, y])]


def relight(block, pixels, k, ripple=0.0, phase=0.0):
    """The pixels brighter (k > 1, towards white) or darker (k < 1); ripple makes the brightness
    run up and down the flame in waves."""
    out = block.copy()
    p, o = block.load(), out.load()
    for x, y in pixels:
        r, g, b, a = p[x, y]
        kk = k * (1 + ripple * sin(y * 0.55 + phase))
        if kk >= 1:
            t = min(1.0, (kk - 1) * 1.2)
            c = (r + (255 - r) * t, g + (255 - g) * t * 0.9, b + (255 - b) * t * 0.6)
        else:
            c = (r * kk, g * kk, b * kk)
        o[x, y] = tuple(min(255, round(v)) for v in c) + (a,)
    return out


def is_flame(c):
    r, g, b, a = c
    return r > 200 and g > 140 and b < 170


def hung_on_chain(block):
    """A lamp with a tile of iron chain above it: hung from a ledge, the chain goes up behind the stone."""
    box = block.getbbox()
    a = block.getchannel('A').load()
    top = box[1]
    xs = [x for x in range(box[0], box[2]) if a[x, top] > 0]
    cx = (xs[0] + xs[-1]) // 2 if xs else block.width // 2
    out = Image.new('RGBA', (block.width, block.height + T))
    out.paste(block, (0, T), block)
    d = ImageDraw.Draw(out)
    link, y = px(2.2), 0
    end = T + top + 2
    k = 0
    while y < end:
        h = min(link, end - y)
        if k % 2 == 0:
            d.ellipse((cx - px(0.9), y, cx + px(0.9), y + h), outline=(38, 30, 26, 255), width=3)
            d.line((cx - px(0.5), y + 2, cx - px(0.5), y + h - 2), fill=(120, 108, 96, 255), width=1)
        else:
            d.line((cx, y - 1, cx, y + h + 1), fill=(38, 30, 26, 255), width=4)
            d.line((cx, y, cx, y + h), fill=(96, 86, 76, 255), width=2)
        y += link - 2
        k += 1
    return out


def flame_frames(block, frames=8):
    """A lamp or candle that burns: its flame flickers and shimmers."""
    flame = lit_pixels(block, is_flame)
    levels = (1.0, 1.12, 0.9, 1.05, 0.82, 1.15, 0.95, 1.08)
    return [relight(block, flame, levels[i % len(levels)], 0.12, i * 1.9) for i in range(frames)]


def window_frames(block, is_window):
    """Somebody is home: the windows glow unevenly and now and then a shadow passes behind them."""
    lit = lit_pixels(block, is_window)
    if not lit:
        return [block]
    xs = sorted(x for x, _ in lit)
    mid = (xs[0] + xs[-1]) / 2
    left = [q for q in lit if q[0] < mid]
    right = [q for q in lit if q[0] >= mid]
    out = [relight(block, lit, k, 0.05, i) for i, k in enumerate((1.0, 1.08, 1.15, 1.08, 1.0, 0.92, 0.88, 0.95))]
    for side, other in ((left, right), (right, left)):
        f = relight(block, other, 1.0)
        out.append(relight(f, side, 0.45))
    out += [relight(block, lit, 0.95), relight(block, lit, 1.05)]
    return out


def bubble_frames(block, is_brew, frames=8):
    """The brew boils: bubbles swell on the surface and burst, drops jump out of the pot."""
    from PIL import ImageDraw
    brew = lit_pixels(block, is_brew)
    if not brew:
        return [block] * frames
    box = block.getbbox()
    top = [q for q in brew if q[1] < box[1] + (box[3] - box[1]) * 0.6]
    x0, x1 = min(x for x, _ in top), max(x for x, _ in top)
    surface = sorted(y for _, y in top)[len(top) // 2]
    light, shine, dark = (170, 255, 110, 255), (235, 255, 200, 255), (50, 130, 40, 255)
    bubbles = [(x0 + (x1 - x0) * f, ph, rr) for f, ph, rr in ((0.25, 0, 1.6), (0.55, 3, 2.2), (0.8, 5, 1.3), (0.4, 6, 1.0))]
    out = []
    for i in range(frames):
        f = block.copy()
        d = ImageDraw.Draw(f)
        for bx, ph, rr in bubbles:
            t = ((i + ph) % frames) / frames
            if t < 0.75:
                r = px(rr) * (0.3 + t / 0.75 * 0.7)
                d.ellipse((bx - r, surface - r, bx + r, surface + r * 0.6), fill=light, outline=dark)
                d.point((round(bx - r / 2), round(surface - r / 2)), fill=shine)
            elif t < 0.875:
                r = px(rr) * 1.1
                d.arc((bx - r, surface - r, bx + r, surface + r * 0.4), 200, 340, fill=shine)
        for j, bx in enumerate((x0 + (x1 - x0) * 0.35, x0 + (x1 - x0) * 0.7)):
            t = ((i + j * 4) % frames) / frames
            y = surface - px(1.5) - t * px(7)
            r = max(1, round(px(0.6) * (1 - t * 0.6)))
            d.ellipse((bx - r, y - r, bx + r, y + r), fill=light)
        out.append(f)
    return out


BRIDGE_TILES = 6


def rope_frames(post_l, post_r, span, frames=8):
    """The handrail of the rope bridge, span tiles from the left post to the right one (two tiles high,
    the planks right under it): a sagging rope tied to the stubs of the posts with hangers down to every
    plank, swaying a little."""
    def stub(post, right):
        a = post.getchannel('A').load()
        cols = [x for x in range(post.width) if any(a[x, y] for y in range(post.height))]
        x = cols[-1] if right else cols[0]
        ys = [y for y in range(post.height) if a[x, y]]
        return x, sum(ys) / len(ys)

    (xl, yl), (xr, yr) = stub(post_l, True), stub(post_r, False)
    xr += (span - 1) * T
    dark, mid, light, shade = (60, 38, 20, 255), (150, 108, 58, 255), (206, 164, 100, 255), (112, 78, 40, 255)
    out = []
    for i in range(frames):
        img = Image.new('RGBA', (span * T, 2 * T))
        p = img.load()
        sag = px(6) + px(0.8) * sin(2 * pi * i / frames)

        def rope_y(x):
            t = (x - xl) / (xr - xl)
            return yl + (yr - yl) * t + sag * 4 * t * (1 - t)

        def hanger(x):
            for y in range(round(rope_y(x)) + 2, 2 * T):
                for dx, c in ((-1, dark), (0, mid), (1, shade), (2, dark)):
                    p[x + dx, y] = light if dx == 0 and y % 5 == 0 else c

        for c in range(1, span - 1):
            hanger(c * T + T // 2)
        for x in range(round(xl) - 1, round(xr) + 2):
            yc = round(rope_y(x))
            # a twisted rope: light strands run across it
            for dy, c in ((-2, dark), (-1, mid), (0, mid), (1, shade), (2, dark)):
                if 0 <= yc + dy < img.height:
                    p[x, yc + dy] = light if dy in (-1, 0) and (x + dy * 2) % 6 < 2 else c
        out.append(img)
    return out


def bright_spot(img, warm=True):
    """Centre of the brightest flame (or of a cold blue glow) of a picture, in texels."""
    p = img.load()
    pts = []
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = p[x, y]
            if a and ((warm and r > 220 and g > 150 and b < 140) or (not warm and b > 200 and r < 170)):
                pts.append((x, y))
    if not pts:
        box = img.getbbox()
        return (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
    return sum(x for x, _ in pts) / len(pts), sum(y for _, y in pts) / len(pts)


# ---------------------------------------------------------------- hero

def body_center(img):
    """Centre of the hero's golden body, keeps him steady between frames whatever his arms and scarf do."""
    px = img.load()
    sx = sy = n = 0
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a and r > 160 and 80 < g < 200 and b < 110 and r > g + 30:
                sx, sy, n = sx + x, sy + y, n + 1
    return (sx / n, sy / n) if n else (img.width / 2, img.height / 2)


FOOT_H = px(4.5)    # texels of shoes at the bottom of a hero picture
STRIDE = px(2.5)    # how far a foot swings forward and back
FOOT_LIFT = px(1.5)
BOB = px(1)


def walk_cycle(bodies):
    """On the generated walk frames the stubby legs hardly move, which reads as sliding.
    The bodies (arms, scarf) stay; the shoes are cut from the first frame and stepped:
    one foot swings forward lifted while the other pushes back, the body rises as they pass."""
    ref = bodies[0]
    feet = ref.crop((0, ref.height - FOOT_H, ref.width, ref.height))
    a = feet.getchannel('A').load()
    cols = [x for x in range(feet.width) if any(a[x, y] for y in range(FOOT_H))]
    gaps = [x for x in range(cols[0], cols[-1]) if x not in cols]
    split = gaps[len(gaps) // 2] if gaps else (cols[0] + cols[-1]) // 2
    back = feet.crop((0, 0, split, FOOT_H))
    front = feet.crop((split, 0, feet.width, FOOT_H))
    feet_x = round(HERO_CENTER_X - body_center(ref)[0])

    frames = []
    for i, body in enumerate(bodies):
        phase = 2 * pi * i / len(bodies)
        swing = round(STRIDE * cos(phase))
        # a foot is lifted while it swings forward and pushes back on the ground
        lift_front = round(FOOT_LIFT * max(0.0, -sin(phase)))
        lift_back = round(FOOT_LIFT * max(0.0, sin(phase)))
        bob = round(BOB * abs(sin(phase)))

        frame = Image.new('RGBA', (FRAME_W, FRAME_H))
        y = FRAME_H - FOOT_H
        frame.paste(back, (feet_x - swing, y - lift_back), back)
        frame.paste(front, (feet_x + split + swing, y - lift_front), front)
        # the body's own shoes are dropped, a little of its legs overlaps the new feet
        top = body.crop((0, 0, body.width, body.height - FOOT_H + BOB))
        frame.paste(top, (round(HERO_CENTER_X - body_center(body)[0]), FRAME_H - body.height - bob), top)
        frames.append(frame)
    return frames


CHAR = (34, 26, 24)


def charred(frame, t, eyes=True):
    """The hero blackened by fire by t (0..1), a little of his shading still shows.
    Fully burnt he keeps the whites of his eyes, unless he blinks."""
    out = frame.copy()
    p = out.load()
    box = frame.getbbox()
    eye_top, eye_bottom = box[1] + (box[3] - box[1]) * 0.15, box[1] + (box[3] - box[1]) * 0.5
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = p[x, y]
            if not a:
                continue
            white = min(r, g, b) > 170 and max(r, g, b) - min(r, g, b) < 60
            if t >= 1 and white and eye_top <= y <= eye_bottom:
                p[x, y] = (240, 238, 228, 255) if eyes else (60, 48, 44, 255)
                continue
            k = 0.88 * t
            p[x, y] = tuple(round(v + (c - v) * k) for v, c in zip((r, g, b), CHAR)) + (255,)
    return out


def crumble(frame, k, seed):
    """A burnt hero falling to ash: the shape sags and spreads by k (0..1), bits drop off."""
    box = frame.getbbox()
    body = frame.crop(box)
    w, h = round(body.width * (1 + 0.35 * k)), max(1, round(body.height * (1 - 0.7 * k)))
    body = body.resize((w, h), Image.NEAREST)
    out = Image.new('RGBA', frame.size)
    out.paste(body, (round((frame.width - w) / 2), frame.height - h), body)
    p = out.load()
    state = seed
    for y in range(out.height):
        for x in range(out.width):
            state = (state * 1103515245 + 12345) & 0x7fffffff
            if p[x, y][3] and (state % 100) < 35 * k:
                p[x, y] = (0, 0, 0, 0)
            elif p[x, y][3] and (state % 100) > 96:
                p[x, y] = (210, 90, 30, 255)    # embers
    return out


def ash_pile(seed):
    out = Image.new('RGBA', (FRAME_W, FRAME_H))
    p = out.load()
    half, height = px(9), px(5)
    state = seed
    for dx in range(-half, half + 1):
        top = FRAME_H - round(height * (1 - (dx / half) ** 2) ** 0.5) - 1
        for y in range(top, FRAME_H):
            state = (state * 1103515245 + 12345) & 0x7fffffff
            v = 50 + state % 45
            ember = state % 100 > 94 and y > top + 2
            p[HERO_CENTER_X + dx, y] = (220, 100, 30, 255) if ember else (v, v - 4, v - 8, 255)
    return out


def burn_row(idle):
    """Row 8: catching fire, burnt black with blinking eyes, crumbling to a pile of ash."""
    burnt = charred(idle, 1)
    return [charred(idle, 0.3), charred(idle, 0.65), burnt, charred(idle, 1, eyes=False), burnt,
            crumble(burnt, 0.45, 7), crumble(burnt, 0.85, 11), ash_pile(5)]


def build_hero():
    """9 rows x 8 frames: idle, walk, roll, misc (crouch, fall, land), defeat, bored, talk/wave, cheer, burn."""
    # jumping poses on sheet a reach into the row above, so its pictures are picked whole
    a = grid_pick(key_out(raw('hero_sheet_a.jpg')), 4, 8)
    b = grid_cells(key_out(raw('hero_sheet_b.jpg')), 4, 8)
    k = HERO_HEIGHT / a[0, 0].height
    rows = [
        [a[0, c] for c in range(8)],
        None,   # walk, see walk_cycle
        None,
        [a[3, 6], a[3, 7], a[3, 2], a[3, 3], a[3, 4], a[3, 6], a[3, 7], a[3, 5]],
        [b[0, c] for c in range(8)],
        [b[1, c] for c in range(8)],
        [b[2, c] for c in range(8)],
        [b[3, 0], b[3, 1], b[3, 2], b[3, 1], b[3, 0], b[3, 1], b[3, 2], b[3, 0]],
    ]
    out = Image.new('RGBA', (FRAME_W * 8, FRAME_H * HERO_ROWS))
    idle = scaled(a[0, 0], k)
    center_y = FRAME_H - idle.height + body_center(idle)[1]

    walk = walk_cycle([scaled(a[1, c], k) for c in range(8)])
    # two defeat poses were drawn without legs: they get the shoes of the standing pose
    legless = {(4, 2), (4, 3)}
    idle_feet = idle.crop((0, idle.height - FOOT_H, idle.width, idle.height))
    idle_feet_x = round(HERO_CENTER_X - body_center(idle)[0])

    for r, cells in enumerate(rows):
        for c in range(8):
            frame = Image.new('RGBA', (FRAME_W, FRAME_H))
            if r == 1:
                out.paste(walk[c], (c * FRAME_W, r * FRAME_H))
                continue
            if cells is None:
                # the somersault: a curled-up pose turned clockwise around the body, 45 degrees a frame
                ball = a[2, 4]
                cx, cy = body_center(ball)
                d = 2 * ceil(max(hypot(x - cx, y - cy) for x in (0, ball.width) for y in (0, ball.height)))
                pad = Image.new('RGBA', (d, d))
                pad.paste(ball, (round(d / 2 - cx), round(d / 2 - cy)))
                sprite = scaled(pad.rotate(-45 * c, resample=Image.NEAREST), k)
                x = round(HERO_CENTER_X - sprite.width / 2)
                y = round(center_y - sprite.height / 2)
            elif (r, c) in legless:
                cell = cells[c]
                bottom = FRAME_H - FOOT_H + BOB
                sprite = scaled(cell, min(k, (bottom - 1) / cell.height))
                frame.paste(idle_feet, (idle_feet_x, FRAME_H - FOOT_H), idle_feet)
                x = round(HERO_CENTER_X - body_center(sprite)[0])
                y = bottom - sprite.height
            else:
                cell = cells[c]
                # arms thrown up or a halo: shrink the pose a little rather than cut off its head
                sprite = scaled(cell, min(k, (FRAME_H - 1) / cell.height, (FRAME_W - 2) / cell.width))
                x = round(HERO_CENTER_X - body_center(sprite)[0])
                y = FRAME_H - sprite.height
            frame.paste(sprite, (x, y), sprite)
            out.paste(frame, (c * FRAME_W, r * FRAME_H))

    standing = out.crop((0, 0, FRAME_W, FRAME_H))
    for c, frame in enumerate(burn_row(standing)):
        out.paste(frame, (c * FRAME_W, 8 * FRAME_H))
    return out


# ---------------------------------------------------------------- effects

def leaf_frames():
    """A pale leaf tumbling in the air; the game tints it autumn colours."""
    from PIL import ImageDraw
    frames = []
    big = 4      # drawn large, then shrunk for smooth edges
    for i in range(8):
        a = 2 * pi * i / 8
        img = Image.new('RGBA', (FX * big, FX * big))
        d = ImageDraw.Draw(img)
        cx = cy = FX * big / 2
        length, width = FX * big * 0.36, FX * big * 0.2 * max(0.18, abs(cos(a * 1.0)))
        tilt = a / 2 + 0.6
        ux, uy = cos(tilt), sin(tilt)
        vx, vy = -uy, ux
        outline = []
        for k in range(24):
            t = k / 23 * 2 - 1           # along the leaf, tip to stem
            w = width * (1 - t * t) ** 0.8
            outline.append((cx + ux * length * t + vx * w, cy + uy * length * t + vy * w))
        for k in range(23, -1, -1):
            t = k / 23 * 2 - 1
            w = width * (1 - t * t) ** 0.8
            outline.append((cx + ux * length * t - vx * w, cy + uy * length * t - vy * w))
        shade = 255 if cos(a) >= 0 else 205
        d.polygon(outline, fill=(shade, shade, round(shade * 0.85), 255))
        d.line([(cx - ux * length * 1.15, cy - uy * length * 1.15), (cx + ux * length, cy + uy * length)],
               fill=(150, 130, 90, 255), width=big)
        frames.append(shrink(img, (FX, FX)))
    return frames


def build_fx():
    """fx.png rows: campfire, spinning coin, wall torch, sparkle burst, bare flames, a tumbling leaf;
    8 frames of FX x FX each."""
    cells = grid_cells(key_out(raw('fx_sheet.jpg')), 4, 8)
    out = Image.new('RGBA', (FX * 8, FX * 6))
    for c, leaf in enumerate(leaf_frames()):
        out.paste(leaf, (c * FX, 5 * FX))
    # the campfire without its logs: flames to set the hero on fire
    flames = [cells[0, c].crop((0, 0, cells[0, c].width, round(cells[0, c].height * 0.62))) for c in range(8)]
    rows = [[cells[r, c] for c in range(8)] for r in range(4)] + [flames]
    for r, (size, anchor) in enumerate([(15, 'bottom'), (13, 'center'), (15, 'bottom'), (15, 'center'), (15, 'bottom')]):
        size = px(size)
        row = rows[r]
        # one scale per row so a spinning coin keeps its height
        k = size / max(max(i.width, i.height) for i in row)
        for c, cell in enumerate(row):
            s = scaled(cell, k)
            x = (FX - s.width) // 2
            y = FX - 1 - s.height if anchor == 'bottom' else (FX - s.height) // 2
            out.paste(s, (c * FX + x, r * FX + y), s)
    return out, cells


def anim_on_tiles(cells, height, w, h):
    k = height / max(i.height for i in cells)
    return [on_tiles(scaled(c, k), w, h) for c in cells]


# ---------------------------------------------------------------- tileset

class Packer:
    """Puts multi-tile pictures on a COLUMNS wide tile sheet and remembers their tile ids."""

    def __init__(self):
        self.blocks = {}
        self.images = []        # (image, col, row)
        self.meta = {}          # tile id -> collision=(x, y, w, h) texels, damage, animation=([ids], ms), desync
        self.empty = set()      # fully transparent tiles
        self.boxes = {}         # bounding box of every block's picture, texels
        self.col = self.row = self.shelf = 0

    def add(self, name, img, solid=False, damage=False, collision=None, hazard=None, material=None):
        """img is a whole number of tiles big. collision: None, 'alpha' or an (x, y, w, h) per tile.
        hazard (water, fire, spikes) picks how the hero dies on a damage tile;
        material (grass, wood, stone, snow) the sound of his steps on it."""
        w, h = img.width // T, img.height // T
        if self.col + w > COLUMNS:
            self.col, self.row, self.shelf = 0, self.row + self.shelf, 0
        base = self.row * COLUMNS + self.col
        self.images.append((img, self.col, self.row))
        self.blocks[name] = (base, w, h)
        self.boxes[name] = img.getbbox()
        for r in range(h):
            for c in range(w):
                tid = base + r * COLUMNS + c
                tile = img.crop((c * T, r * T, (c + 1) * T, (r + 1) * T))
                if not tile.getbbox():
                    self.empty.add(tid)
                rect = None
                if collision == 'alpha' or ((solid or damage) and collision is None):
                    rect = tile.getbbox()
                    if rect:
                        rect = (rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1])
                        if damage:
                            rect = (rect[0] + px(2), rect[1] + px(3), max(S, rect[2] - px(4)), max(S, rect[3] - px(3)))
                elif callable(collision):
                    rect = collision(r, c)
                elif collision:
                    rect = collision
                if rect:
                    self.meta[tid] = {'collision': rect, 'damage': damage, 'hazard': hazard, 'material': material}
        self.col += w
        self.shelf = max(self.shelf, h)
        return base

    def add_anim(self, name, frames, duration, desync=False, blend=0, **kw):
        """Every tile of the first frame cycles through the matching tiles of all frames.
        blend > 0 cross-fades the frames in the game; it is the opacity of the pictures' pixels."""
        # held poses repeat a frame: it is packed once
        packed, names = {}, []
        for f in frames:
            key = f.tobytes()
            if key not in packed:
                packed[key] = name if not packed else f'{name}#{len(packed)}'
                self.add(packed[key], f, **kw)
            names.append(packed[key])
        base, w, h = self.blocks[name]
        for r in range(h):
            for c in range(w):
                ids = [self.tile(n, r, c) for n in names]
                m = self.meta.setdefault(ids[0], {})
                m['animation'] = (ids, duration)
                if desync:
                    m['desync'] = True
                if blend:
                    m['blend'] = blend

    def light(self, name, img, color, radius, flicker=True, warm=True, spot=None, flame=0, crackle=False):
        """A light source at the brightest spot of the block (or at spot, texels): the game draws
        a soft glow there. radius is in world pixels; flame > 0: the game also draws a live flame
        that tall standing on the spot."""
        x, y = spot or bright_spot(img, warm)
        c, r = int(x // T), int(y // T)
        m = self.meta.setdefault(self.tile(name, r, c), {})
        m['light'] = (x - c * T, y - r * T, px(radius), color, flicker, px(flame), crackle)

    def tile(self, name, r=0, c=0):
        base, w, h = self.blocks[name]
        return base + r * COLUMNS + c

    def image(self):
        rows = self.row + self.shelf
        sheet = Image.new('RGBA', (COLUMNS * T, rows * T))
        for img, c, r in self.images:
            sheet.paste(img, (c * T, r * T))
        return sheet

    def tileset_json(self, rows):
        tiles = []
        for tid in sorted(self.meta):
            m = self.meta[tid]
            entry = {'id': tid}
            props = []
            if 'collision' in m:
                x, y, w, h = m['collision']
                entry['objectgroup'] = {'draworder': 'index', 'name': '', 'opacity': 1, 'type': 'objectgroup',
                                        'visible': True, 'x': 0, 'y': 0,
                                        'objects': [{'id': 1, 'name': '', 'type': '', 'rotation': 0, 'visible': True,
                                                     'x': x, 'y': y, 'width': w, 'height': h}]}
                if m.get('damage'):
                    props.append({'name': 'damage', 'type': 'bool', 'value': True})
                if m.get('hazard'):
                    props.append({'name': 'hazard', 'type': 'string', 'value': m['hazard']})
                if m.get('material'):
                    props.append({'name': 'material', 'type': 'string', 'value': m['material']})
            if m.get('desync'):
                props.append({'name': 'desync', 'type': 'bool', 'value': True})
            if m.get('blend'):
                props.append({'name': 'blend', 'type': 'float', 'value': round(m['blend'], 3)})
            if m.get('light'):
                x, y, radius, color, flicker, flame, crackle = m['light']
                if flame:
                    props.append({'name': 'lightFlame', 'type': 'float', 'value': flame})
                if crackle:
                    props.append({'name': 'lightCrackle', 'type': 'bool', 'value': True})
                props += [{'name': 'lightX', 'type': 'float', 'value': round(x, 1)},
                          {'name': 'lightY', 'type': 'float', 'value': round(y, 1)},
                          {'name': 'lightRadius', 'type': 'float', 'value': radius},
                          {'name': 'lightColor', 'type': 'color', 'value': color},
                          {'name': 'lightFlicker', 'type': 'bool', 'value': flicker}]
            if props:
                entry['properties'] = props
            if 'animation' in m:
                frames, duration = m['animation']
                entry['animation'] = [{'tileid': f, 'duration': duration} for f in frames]
            tiles.append(entry)
        return {
            'type': 'tileset', 'version': '1.6', 'tiledversion': '1.7.2', 'name': 'hd_world',
            'image': 'hd/tiles.png', 'imagewidth': COLUMNS * T, 'imageheight': rows * T,
            'tilewidth': T, 'tileheight': T, 'columns': COLUMNS, 'tilecount': COLUMNS * rows,
            'margin': 0, 'spacing': 0,
            'properties': [{'name': 'scale', 'type': 'int', 'value': S}],
            'tiles': tiles,
        }


PLATFORM = (0, px(1), T, px(7))
FULL = (0, 0, T, T)


def add_sway(packer, name, block, duration=260, hang=False):
    """duration: how long the plant takes to lean one way, ms."""
    amp = px(1) if block.height <= T else px(1.5)
    packer.add_anim(name, sway(block, amp, hang), duration * 4 // SWAY_FRAMES, blend=1,
                    desync=block.width <= T and block.height <= T)


WATER = {   # surface colour, colour at the bottom, foam and ripples
    'clear': ((118, 196, 238), (26, 82, 152), (226, 248, 255)),
    'swamp': ((62, 112, 92), (12, 30, 34), (150, 204, 160)),
    'moat': ((74, 120, 194), (16, 34, 80), (178, 212, 250)),
}


def water_frames(light, dark, foam, frames=8):
    """Two rows of water drawn from scratch. Everything repeats every tile width,
    so a pool of any width has no seams, and the waves roll along in all tiles at once."""
    surface, deep = [], []
    for f in range(frames):
        img = Image.new('RGBA', (T, 2 * T))
        p = img.load()
        phase = f / frames
        for x in range(T):
            top = px(3) + round(px(0.75) * sin(2 * pi * (x / T - phase)))
            for y in range(top, 2 * T):
                t = ((y - top) / (2 * T - top)) ** 0.7
                c = tuple(round(light[i] + (dark[i] - light[i]) * t) for i in range(3))
                if y - top < S:
                    c = foam
                else:
                    # light dashes drifting left and right on alternate bands
                    for band, (row, speed) in enumerate(((6.5, 1), (11, -1), (17, 1), (23.5, -1))):
                        if px(row) <= y < px(row) + max(1, S // 2) and \
                                (x - speed * phase * T + band * px(4.5)) % T < px(3.5):
                            k = 0.55 - band * 0.1
                            c = tuple(round(c[i] + (foam[i] - c[i]) * k) for i in range(3))
                p[x, y] = c + (255,)
        surface.append(img.crop((0, 0, T, T)))
        deep.append(img.crop((0, T, T, 2 * T)))
    return surface, deep


GLASS = 150


def glass(img):
    out = img.copy()
    out.putalpha(img.getchannel('A').point(lambda a: GLASS if a else 0))
    return out


def add_water(packer, name, kind):
    """Opaque water behind the hero, a see-through copy in front of him (so he sinks into it)
    and invisible tiles in between that drown him."""
    surface, deep = water_frames(*WATER[kind])
    packer.add_anim(name, surface, 120, blend=1)
    packer.add_anim(name + '_deep', deep, 120, blend=1)
    packer.add_anim(name + '_glass', [glass(f) for f in surface], 120, blend=GLASS / 255)
    packer.add_anim(name + '_deep_glass', [glass(f) for f in deep], 120, blend=GLASS / 255)
    blank = Image.new('RGBA', (T, T))
    packer.add(name + '_hit', blank, damage=True, collision=(0, px(5), T, T - px(5)), hazard='water')
    packer.add(name + '_deep_hit', blank, damage=True, collision=FULL, hazard='water')


# ---------------------------------------------------------------- ground strips

def strip_bands(img):
    """Separate horizontal strips of one sheet."""
    a = img.getchannel('A').load()
    filled = [sum(1 for x in range(0, img.width, 4) if a[x, y]) > 8 for y in range(img.height)]
    bands, start = [], None
    for y, f in enumerate(filled + [False]):
        if f and start is None:
            start = y
        elif not f and start is not None:
            if y - start > 20:
                bands.append(img.crop((0, start, img.width, y)))
            start = None
    return bands


def build_ground(strip):
    """Up to 10 x 3 tiles of seamless ground: a top row drawn over the hero's feet, then two rows of earth."""
    box = strip.getbbox()
    margin = round((box[2] - box[0]) * 0.05)
    strip = strip.crop((box[0] + margin, box[1], box[2] - margin, box[3]))
    a = strip.getchannel('A').load()
    surface = next(y for y in range(strip.height)
                   if sum(1 for x in range(strip.width) if a[x, y]) > 0.9 * strip.width)
    k = 2 * T / (strip.height - surface)
    top = max(0, surface - round(T / k))
    part = strip.crop((0, top, strip.width, strip.height))
    part = shrink(part, (round(part.width * k), 3 * T))
    blend = px(8)
    period = min(10, (part.width - blend) // T) * T
    part = part.crop((0, 0, period + blend, 3 * T))
    out = part.crop((0, 0, period, 3 * T))
    # cross-fade the overlap so that the strip repeats without a seam
    src, dst = part.load(), out.load()
    for x in range(blend):
        t = (x + 0.5) / blend
        for y in range(out.height):
            p, q = src[period + x, y], src[x, y]
            if p[3] and q[3]:
                dst[x, y] = tuple(round(p[i] * (1 - t) + q[i] * t) for i in range(3)) + (255,)
            elif p[3] and t < 0.5:
                dst[x, y] = p
    # the earth rows are solid walls: no holes
    for x in range(out.width):
        for y in range(T, 3 * T):
            if not dst[x, y][3]:
                dst[x, y] = dst[x, y - 1] if y > T else (60, 45, 35, 255)
    return out


def add_ground(packer, name, ground):
    packer.add(name + '_top', ground.crop((0, 0, ground.width, T)))
    material = 'grass' if name in ('g_meadow', 'g_df') else 'stone'
    packer.add(name + '_body', ground.crop((0, T, ground.width, 3 * T)), collision=FULL, material=material)


# ---------------------------------------------------------------- big pictures

def build_oak():
    """The meadow oak with a log ring around its trunk; returns the block, deck y and ring x range in texels."""
    tree = key_out(raw('oak_tree_raw.jpg'))
    tree = tree.crop(tree.getbbox())
    sprite = scaled(tree, (12 * T + px(8)) / tree.height)
    block = on_tiles(sprite, h=13)

    # the log ring is the widest band between the crown and the roots
    a = sprite.getchannel('A').load()
    spans = {}
    for y in range(int(sprite.height * 0.45), int(sprite.height * 0.85)):
        xs = [x for x in range(sprite.width) if a[x, y]]
        if xs:
            spans[y] = (xs[0], xs[-1] + 1)
    widths = sorted(x1 - x0 for x0, x1 in spans.values())
    trunk = widths[len(widths) // 4]
    ring = [y for y, (x0, x1) in spans.items() if x1 - x0 > trunk * 1.5]
    top = ring[0]
    bottom = next((y for y in ring if y + 1 not in spans or spans[y + 1][1] - spans[y + 1][0] <= trunk * 1.5), ring[-1])
    # the railing takes the upper part of the ring, the hero walks on the deck below it
    deck_y = top + round((bottom - top) * 0.45)
    x0 = min(spans[y][0] for y in range(top, bottom + 1))
    x1 = max(spans[y][1] for y in range(top, bottom + 1))
    ox = (block.width - sprite.width) // 2
    oy = block.height - sprite.height
    return block, deck_y + oy, x0 + ox + px(2), x1 + ox - px(2)


def build_dark_trees():
    names = ('df_oak', 'df_spruce', 'df_spooky')
    sheet = key_out(raw('dark_trees_raw.jpg'))
    found = sorted(components(sheet), reverse=True)[:3]
    boxes = sorted((box for n, box in found), key=lambda b: b[0])
    trees = dict(zip(names, (sheet.crop(box) for box in boxes)))
    # redrawn one to a picture at high resolution
    for name in names:
        if (HD_SRC / f'{name}.jpg').exists():
            tree = np.asarray(key_out(Image.open(HD_SRC / f'{name}.jpg'))).copy()
            # pink patches the background left inside the crown go the colour of the bark
            r, g, b = (tree[..., i].astype(int) for i in range(3))
            pink = (tree[..., 3] > 0) & (r > 100) & (b > 50) & (r > g + 50) & (b > g + 15)
            tree[pink, :3] = (70, 48, 32)
            tree = Image.fromarray(tree, 'RGBA')
            trees[name] = tree.crop(tree.getbbox())
    height = 12 * T
    return {name: on_tiles(scaled(tree, height / tree.height), h=12) for name, tree in trees.items()}


def build_facade(width_tiles=18, height_tiles=11):
    """Castle front (its gate in the middle of the picture); returns the block and the gate centre
    in texels from its left edge."""
    img = key_out(raw('castle_facade_raw.jpg'))
    middle = img.width / 2
    box = img.getbbox()
    img = img.crop(box)
    sprite = fit(img, width_tiles * T, height_tiles * T)
    block = on_tiles(sprite, w=width_tiles)
    gate = (block.width - sprite.width) // 2 + sprite.width * (middle - box[0]) / img.width
    return block, gate


def ledge_block(img, tiles):
    """A painted ledge or log `tiles` wide and two tiles tall: its walkable top (the first row filled
    across most of its width) lies where PLATFORM collision begins in the lower tile, grass and
    mushrooms growing on it reach into the upper one."""
    img = img.crop(img.getbbox())
    a = np.asarray(img.getchannel('A')) > 0
    surface = next(y for y in range(img.height) if a[y].sum() > 0.6 * img.width)
    k = min(tiles * T / img.width, (T - px(1)) / (img.height - surface))
    sprite = scaled(img, k)
    canvas = Image.new('RGBA', (tiles * T, 2 * T))
    canvas.paste(sprite, ((canvas.width - sprite.width) // 2, T + px(1) - round(surface * k)), sprite)
    return canvas


def add_ledges(packer, prefix, sheet, material):
    """<prefix>_2 and <prefix>_3: whole painted platforms (Map.platform picks them by width)
    from a picture of a long one over a short one (art/hd_src/plat_*.jpg)."""
    cells = grid_cells(key_out(Image.open(HD_SRC / sheet)), 2, 1)
    for tiles, cell in ((3, cells[0, 0]), (2, cells[1, 0])):
        packer.add(f'{prefix}_{tiles}', ledge_block(cell, tiles),
                   collision=lambda r, c: PLATFORM if r == 1 else None, material=material)
    return cells


def build_backdrop(screen):
    """The screen's backdrop at full resolution, joined from two redrawn halves (bg_<screen>_L/R.jpg)."""
    halves = [f'bg_{screen}_{side}.jpg' for side in 'LR']
    for h in halves:
        raw(h)
    from stitch_backdrop import stitch
    return stitch(RAW / halves[0], RAW / halves[1]).resize((W * T, H * T), Image.LANCZOS)


# ---------------------------------------------------------------- props

def build_tileset(fx_cells):
    packer = Packer()

    for name, strip in zip(('df', 'mt', 'cs'), strip_bands(key_out(raw('ground_strips_raw.jpg')))):
        add_ground(packer, 'g_' + name, build_ground(strip))
    add_ground(packer, 'g_meadow', build_ground(key_out(raw('ground_strip_raw.jpg'))))

    # campfire 2x2 tiles: the logs with glowing coals, the game draws a live flame on them;
    # only the logs and the base of the flame burn
    logs = anim_on_tiles([fx_cells[0, 0]], px(22), 2, 2)[0]
    box = logs.getbbox()
    top = box[1] + round((box[3] - box[1]) * 0.66)
    p = logs.load()
    for y in range(logs.height):
        for x in range(logs.width):
            if p[x, y][3] and y < top:
                p[x, y] = (0, 0, 0, 0)
            elif p[x, y][3] and (is_flame(p[x, y]) or p[x, y][0] > 200 and p[x, y][2] < 90):
                p[x, y] = (150, 46, 12, 255) if (x + y) % 3 else (230, 110, 30, 255)
    packer.add('campfire', logs, damage=True, hazard='fire',
               collision=lambda r, c: ((px(9), px(3), px(7), px(13)) if c == 0 else (0, px(3), px(7), px(13)))
               if r == 1 else None)
    # the same fire to cook on, out of the hero's way: it doesn't burn
    packer.add('hearth', logs)
    box = logs.getbbox()
    for name in ('campfire', 'hearth'):
        packer.light(name, logs, '#ff9a40', 46, flame=16, crackle=True,
                     spot=((box[0] + box[2]) / 2, box[1] + (box[3] - box[1]) * 0.3))

    # -- meadow
    forest = Sheet('forest', 'forest_tiles_raw.jpg')

    def fp(r, c, k=0.4):
        return on_tiles(forest.scaled((r, c), k * S / 2))

    for name, (r, c) in {'bush_small': (5, 0), 'bush_big': (5, 2), 'flowers': (5, 3),
                         'grass_tall': (5, 5), 'fern': (5, 6)}.items():
        add_sway(packer, name, fp(r, c))
    packer.add_anim('mushrooms', wobble(fp(5, 4)), 140, blend=1)
    packer.add('stump', fp(2, 2))
    packer.add('boulder', fp(5, 7), solid=True, material='stone')
    packer.add('sign', fp(4, 7))
    lantern = hung_on_chain(on_tiles(forest.scaled((7, 3), 0.3 * S / 2), align='top'))
    packer.add_anim('lantern', flame_frames(lantern), 90, blend=1)
    packer.light('lantern', lantern, '#ffc060', 26)
    logs = add_ledges(packer, 'ledge', 'plat_meadow.jpg', 'wood')
    packer.add('log', ledge_block(logs[1, 0], 2), collision=lambda r, c: PLATFORM if r == 1 else None, material='wood')
    for name, c in (('ledge_l', 3), ('ledge_m', 4), ('ledge_r', 5)):
        packer.add(name, on_tiles(fit_width(forest[6, c], T), align='top'), collision=PLATFORM, material='stone')
    add_water(packer, 'water', 'clear')

    oak, deck, x0, x1 = build_oak()
    deck_row = deck // T
    base = packer.add('oak', oak)
    ring_cols = []
    for c in range(oak.width // T):
        lo, hi = max(x0, c * T), min(x1, (c + 1) * T)
        if hi - lo > px(2):
            packer.meta[base + deck_row * COLUMNS + c] = {
                'collision': (lo - c * T, deck - deck_row * T, hi - lo, px(4)), 'damage': False, 'material': 'wood'}
            ring_cols.append(c)
    oak_info = {'deck_row': deck_row, 'deck_y': deck / S, 'ring_cols': ring_cols}
    home = grid_cells(key_out(Image.open(HD_SRC / 'meadow_home.jpg')), 2, 2)
    packer.add('ded_izba', on_tiles(fit_height(home[0, 0], px(92))))
    # smaller than the soldier, two tiles wide like the hearth under it; the tripod's legs are lengthened
    # so that the pot hangs above the flame
    pot = fit_height(home[0, 1], px(22))
    tall = Image.new('RGBA', (pot.width, pot.height + px(11)))
    tall.paste(pot, (0, 0))
    leg = pot.crop((0, pot.height - 1, pot.width, pot.height))
    for y in range(pot.height, tall.height):
        tall.paste(leg, (0, y))
    packer.add('kasha_pot', on_tiles(tall, w=2))

    # -- dark forest
    dark = Sheet('dark', 'darkforest_tiles_raw.jpg')

    def dp(r, c, k=0.4, align='bottom'):
        return on_tiles(dark.scaled((r, c), k * S / 2), align=align)

    for name, (r, c) in {'df_violets': (0, 3), 'df_fern': (0, 4), 'df_bush': (5, 0),
                         'df_berries': (5, 2), 'df_grass': (5, 3), 'df_daisies': (5, 4), 'df_bluebells': (5, 5),
                         'df_cattails': (5, 6)}.items():
        add_sway(packer, name, dp(r, c))
    add_sway(packer, 'df_vine', dp(0, 5, align='top'), hang=True, duration=320)
    add_sway(packer, 'df_moss', dp(0, 6, 0.35, align='top'), hang=True, duration=340)
    bluecap = dp(0, 1)
    packer.add_anim('df_bluecap', wobble(bluecap), 170, blend=1)
    packer.light('df_bluecap', bluecap, '#60c8ff', 20, flicker=False, warm=False)
    packer.add_anim('df_toadstool', wobble(dp(0, 2, 0.35)), 150, blend=1)
    packer.add('df_web', dp(0, 7, align='top'))
    packer.add('df_hollow', on_tiles(fit_width(dark[1, 1], 2 * T)), solid=True, material='wood')
    packer.add('df_stump', dp(1, 2))
    packer.add('df_sign', dp(1, 4))
    packer.add_anim('df_owl', owl_frames(dp(3, 0, 0.45)), 160, blend=1)
    df_lantern = dp(4, 0, 0.3, align='top')
    packer.add_anim('df_lantern', flame_frames(df_lantern), 90, blend=1)
    packer.light('df_lantern', df_lantern, '#ffb850', 30)

    def is_window(c):
        r, g, b, a = c
        return b > 150 and r > 100 and g < 140 and b - g > 60

    hut = dp(4, 3, 0.8)
    packer.add_anim('df_hut', window_frames(hut, is_window), 260, blend=1)
    windows = lit_pixels(hut, is_window)
    packer.light('df_hut', hut, '#c890ff', 30, flicker=False,
                 spot=(sum(x for x, _ in windows) / len(windows), sum(y for _, y in windows) / len(windows)))

    def is_brew(c):
        r, g, b, a = c
        return g > 140 and g > r + 40 and g > b + 40

    cauldron = dp(4, 4, 0.4)
    packer.add_anim('df_cauldron', bubble_frames(cauldron, is_brew), 110, blend=1)
    brew = lit_pixels(cauldron, is_brew)
    packer.light('df_cauldron', cauldron, '#90ff60', 24, flicker=False,
                 spot=(sum(x for x, _ in brew) / len(brew), min(y for _, y in brew)))
    shrooms = dp(6, 7, 0.35)
    packer.add_anim('df_shrooms', wobble(shrooms, sx=0.03, sy=0.05), 160, blend=1)
    packer.light('df_shrooms', shrooms, '#b0e0ff', 18, flicker=False, warm=False)
    add_ledges(packer, 'df_ledge', 'plat_dark.jpg', 'wood')
    for name, c in (('df_ledge_l', 3), ('df_ledge_m', 4), ('df_ledge_r', 5)):
        packer.add(name, on_tiles(fit_width(dark[2, c], T), align='top'), collision=PLATFORM, material='stone')
    add_water(packer, 'df_swamp', 'swamp')
    packer.add('df_stone', fit(dark[6, 3], T, T), collision=(0, px(2), T, T - px(2)), material='stone')
    for name, tree in build_dark_trees().items():
        packer.add(name, tree)

    # -- mountains
    mountain = Sheet('mountain', 'mountain_tiles_raw.jpg')

    def mp(r, c, k=0.4, align='bottom'):
        return on_tiles(mountain.scaled((r, c), k * S / 2), align=align)

    for name, (r, c) in {'mt_sapling': (2, 6), 'mt_drybush': (2, 7), 'mt_edelweiss': (3, 6),
                         'mt_heather': (3, 7)}.items():
        add_sway(packer, name, mp(r, c))
    add_sway(packer, 'mt_flags', mp(4, 4, 0.5), duration=200)
    packer.add('mt_rock', fit(mountain[0, 0], T, T), collision=FULL, material='stone')
    packer.add('mt_rock_snow', fit(mountain[0, 1], T, T), collision=FULL, material='snow')
    packer.add('mt_rock_grass', fit(mountain[0, 2], T, T), collision=FULL, material='grass')
    packer.add('mt_ledge', on_tiles(fit_width(mountain[0, 6], T), align='top'), collision=PLATFORM, material='stone')
    add_ledges(packer, 'mt_ledge', 'plat_mountain.jpg', 'snow')
    post_l = on_tiles(fit_height(mountain[1, 0], 2 * T - px(4)), 1, 2)
    post_r = on_tiles(fit_height(mountain[1, 2], 2 * T - px(4)), 1, 2)
    packer.add('mt_post_l', post_l)
    packer.add('mt_post_r', post_r)
    packer.add_anim('mt_rope', rope_frames(post_l, post_r, BRIDGE_TILES + 2), 200, blend=1)
    packer.add('mt_boulders', mp(2, 2))
    packer.add('mt_snow', mp(2, 5, 0.35))
    packer.add_anim('mt_goat', goat_frames(mp(3, 4, 0.5)), 150, blend=1)
    packer.add('mt_sign', mp(4, 2, 0.35))
    packer.add('mt_cairn', mp(4, 3, 0.35))
    packer.add('mt_bell', mp(4, 5, 0.4))
    firepit = mp(4, 6, 0.35)
    packer.add('mt_firepit', firepit)
    box = firepit.getbbox()
    packer.light('mt_firepit', firepit, '#ff9a40', 34, flame=14, crackle=True,
                 spot=((box[0] + box[2]) / 2, box[1] + (box[3] - box[1]) * 0.55))
    packer.add('mt_tent', mp(4, 7, 0.5))
    packer.add('mt_icespikes', on_tiles(fit_width(mountain[5, 0], T), 1, 1), damage=True, hazard='spikes')
    packer.add('mt_spikes', on_tiles(fit_width(mountain[5, 1], T), 1, 1), damage=True, hazard='spikes')

    # -- castle
    castle = Sheet('castle', 'castle_tiles_raw.jpg')

    def cp(r, c, k=0.4, align='bottom'):
        return on_tiles(castle.scaled((r, c), k * S / 2), align=align)

    # the wall torch: the bracket of the picture, its painted fire gives way to the game's live flame
    sconce = castle[6, 5].copy()
    box = sconce.getbbox()
    p = sconce.load()
    for y in range(box[1], box[1] + round((box[3] - box[1]) * 0.6)):
        for x in range(box[0], box[2]):
            r, g, b, a = p[x, y]
            if a and r > 185 and r > b + 80 and g > 40:
                p[x, y] = (0, 0, 0, 0)
    holder = fit_height(sconce.crop(sconce.getbbox()), px(15))
    torch = on_tiles(holder, 1, 2)
    hb = torch.getbbox()
    packer.add('torch', torch)
    packer.light('torch', torch, '#ffa850', 40, flame=15, crackle=True, spot=((hb[0] + hb[2]) / 2, hb[1] + px(1.5)))

    add_sway(packer, 'cs_flag', cp(6, 2, 0.45), duration=180)
    add_sway(packer, 'cs_banner_red', cp(2, 4, 0.45, align='top'), hang=True, duration=360)
    add_sway(packer, 'cs_banner_blue', cp(2, 5, 0.45, align='top'), hang=True, duration=380)
    add_sway(packer, 'cs_ivy', cp(6, 4, 0.4, align='top'), hang=True, duration=330)
    packer.add('cs_plank', on_tiles(fit(castle[1, 2], T, px(8)), 1, 1, align='top'), collision=(0, px(0.5), T, px(6)),
               material='wood')
    add_ledges(packer, 'cs_ledge', 'plat_castle.jpg', 'stone')
    for name, c in (('cs_ledge_l', 4), ('cs_ledge_m', 5), ('cs_ledge_r', 6)):
        packer.add(name, on_tiles(fit_width(castle[1, c], T), align='top'), collision=PLATFORM, material='stone')
    packer.add('cs_door', on_tiles(fit(castle[2, 0], 2 * T, 3 * T - px(4)), 2, 3))
    packer.add('cs_armor', cp(3, 0, 0.45))
    packer.add('cs_throne', cp(3, 1, 0.55))
    chandelier = cp(3, 2, 0.5, align='top')
    packer.add_anim('cs_chandelier', flame_frames(chandelier), 90, blend=1)
    packer.light('cs_chandelier', chandelier, '#ffc070', 56)
    candle = cp(3, 3, 0.3)
    packer.add_anim('cs_candle', flame_frames(candle), 80, blend=1)
    packer.light('cs_candle', candle, '#ffc070', 22)
    packer.add('cs_bookshelf', cp(3, 4, 0.55))
    packer.add('cs_table', cp(3, 5, 0.45))
    packer.add('cs_chest', cp(3, 6, 0.35))
    packer.add('cs_barrel', cp(4, 0, 0.35))
    packer.add('cs_crate', cp(4, 1, 0.35))
    packer.add('cs_sack', cp(4, 2, 0.35))
    packer.add('cs_cage', cp(4, 5, 0.7))    # the Firebird sits in it
    packer.add('cs_lever', cp(4, 6, 0.3))
    packer.add('cs_skull', cp(5, 4, 0.25))
    packer.add('cs_gargoyle', cp(6, 7, 0.4))
    packer.add('cs_spikes', on_tiles(fit_width(castle[5, 0], T), 1, 1), damage=True, hazard='spikes')
    add_water(packer, 'cs_moat', 'moat')
    facade, gate = build_facade()
    packer.add('cs_facade', facade)

    import halloween
    halloween.add_tiles(packer)

    return packer, oak_info, gate, build_critters(dark, mountain, castle)


# ---------------------------------------------------------------- critters

CRITTER_W, CRITTER_H = 32 * S, 24 * S   # a cell of critters.png, Critter.cpp draws it over 32x24 world pixels
CRITTER_COLUMNS = 16

# how each animal lives in the game (Critter.h): frames = moving frames + resting frames
CRITTERS = {
    'crow': dict(mode='idle', moving=0, frameMs=150, react='watch'),
    'frog': dict(mode='hop', moving=4, frameMs=180, speed=16, burst=2, react='flee'),
    'snail': dict(mode='walk', moving=8, frameMs=160, speed=2.5, react='hide'),
    'squirrel': dict(mode='hop', moving=4, frameMs=140, speed=14, burst=4, react='flee'),
    'hedgehog': dict(mode='walk', moving=4, frameMs=110, speed=9, react='hide'),
    'beetle': dict(mode='walk', moving=4, frameMs=70, speed=12, react='flee'),
    'eagle': dict(mode='idle', moving=0, frameMs=160, react='watch'),
    'rat': dict(mode='walk', moving=4, frameMs=60, speed=30, react='flee'),
    'bat': dict(mode='fly', moving=4, frameMs=70, speed=38),
}


def split_perch(img, is_perch, is_bird, along):
    """What a bird sits on (a branch, a rock) cut off it, so that the bird can turn round on a perch
    that stays put. is_perch, is_bird(rgb, yf) -> the pixels sure to be one or the other (yf: the row as
    a fraction of the height), the rest (outlines) goes to the nearer one. Under the feet the perch is
    painted on from either side along the direction along. -> (bird mask, perch picture)."""
    a = np.array(img)
    rgb = a[..., :3].astype(int)
    alpha = a[..., 3] > 0
    yf = np.linspace(0, 1, a.shape[0])[:, None].repeat(a.shape[1], 1)
    label = np.zeros(alpha.shape, np.int8)   # 1: the bird, 2: the perch
    label[alpha & is_bird(rgb, yf)] = 1
    label[alpha & (label == 0) & is_perch(rgb, yf)] = 2
    while True:
        grown = label.copy()
        for shift in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            n = np.roll(label, shift, (0, 1))
            grown = np.where(alpha & (grown == 0) & (n > 0), n, grown)
        if (grown == label).all():
            break
        label = grown
    bird = label == 1
    # the toes and the outlines around them are painted over
    hole = bird.copy()
    for _ in range(4):
        hole = hole | np.roll(hole, 1, 0) | np.roll(hole, -1, 0) | np.roll(hole, 1, 1) | np.roll(hole, -1, 1)
    hole &= alpha
    h, w = label.shape
    d = np.array(along, float) / hypot(*along)
    ys, xs = np.nonzero(hole)
    found = []
    for sign in (1, -1):
        dist = np.full(len(xs), -1)
        colour = np.zeros((len(xs), 4), np.uint8)
        going = np.ones(len(xs), bool)
        for k in range(1, w // 6):
            x = np.round(xs + sign * k * d[0]).astype(int)
            y = np.round(ys + sign * k * d[1]).astype(int)
            going &= (x >= 0) & (x < w) & (y >= 0) & (y < h)
            x, y = x.clip(0, w - 1), y.clip(0, h - 1)
            going &= alpha[y, x]
            hit = going & (dist < 0) & (label[y, x] == 2) & ~hole[y, x]
            dist[hit] = k
            colour[hit] = a[y[hit], x[hit]]
        found.append((dist, colour))
    (d1, c1), (d2, c2) = found
    inside = (d1 > 0) & (d2 > 0)
    perch = a.copy()
    perch[bird] = 0
    perch[ys[inside], xs[inside]] = np.where((d1 <= d2)[:, None], c1, c2)[inside]
    return bird, Image.fromarray(perch)


def critter_cell(img, width, flip, perch=None):
    """The animal fitted to width world pixels, facing right, standing on the bottom of a cell.
    perch: (is_perch, is_bird, along) of split_perch -> (the bird, its perch), the bird's feet over the
    middle of the cell, so that it turns round on the spot."""
    img = img.crop(img.getbbox())
    sprite = fit_width(img, px(width))
    if sprite.height > CRITTER_H:
        sprite = fit_height(sprite, CRITTER_H)
    parts = [sprite]
    if perch:
        bird, seat = split_perch(img, *perch)
        parts.append(shrink(seat, sprite.size))
        cover = Image.fromarray(bird.astype(np.uint8) * 255).resize(sprite.size, Image.BOX)
        mine = np.array(cover) >= 128
        # where the feet hold on
        near = np.zeros_like(bird)
        for dy in range(-3, 4):
            for dx in range(-3, 4):
                near |= np.roll(bird, (dy, dx), (0, 1))
        feet = near & ~bird & (np.array(img)[..., 3] > 0)
        feet_x = np.nonzero(feet)[1].mean() * sprite.width / img.width
        a = np.array(sprite)
        a[~mine] = 0
        parts[0] = Image.fromarray(a)
    if flip:
        parts = [part.transpose(Image.FLIP_LEFT_RIGHT) for part in parts]
    # the sheet's magenta shows through as a pink shadow under the feet
    for part in parts:
        p = part.load()
        for y in range(part.height * 3 // 4, part.height):
            for x in range(part.width):
                r, g, b, a = p[x, y]
                if a and r > 90 and b > 60 and g < min(r, b) - 25:
                    p[x, y] = (0, 0, 0, 0)
    box = parts[0].getbbox()
    for part in parts[1:]:
        b = part.getbbox()
        box = (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    x = (CRITTER_W - (box[2] - box[0])) // 2
    if perch:
        middle = (sprite.width - feet_x if flip else feet_x) - box[0]
        x = max(0, min(CRITTER_W - (box[2] - box[0]), round(CRITTER_W / 2 - middle)))
    cells = []
    for part in parts:
        part = part.crop(box)
        cell = Image.new('RGBA', (CRITTER_W, CRITTER_H))
        cell.paste(part, (x, CRITTER_H - part.height), part)
        cells.append(cell)
    return cells[0] if len(cells) == 1 else tuple(cells)


def jump_frames(c):
    """Crouch, push off stretched, fly, land: played over one jump."""
    return [squash(c, 0.1, -0.14), squash(c, -0.08, 0.14), squash(c, -0.04, 0.06), squash(c, 0.08, -0.1)]


def build_critters(dark, mountain, castle):
    o = 1   # a texel

    def grey(rgb):
        return rgb.max(-1) - rgb.min(-1)

    def wood(rgb, yf):
        return (rgb[..., 0] - rgb[..., 2] > 14) & (rgb[..., 0] > 40) & (yf > 0.4)

    def rock(rgb, yf):
        return (grey(rgb) < 20) & (rgb.max(-1) > 55) & (yf > 0.68)

    crow, branch = critter_cell(dark[3, 2], 22, True, (
        wood, lambda rgb, yf: ((rgb[..., 2] - rgb[..., 0] >= 6) | (yf < 0.4)) & ~wood(rgb, yf), (2, 1)))
    head = (0.5, 0, 1, 0.42)
    peck = move_part(crow, head, o, px(1))
    caw = move_part(crow, head, 0, -px(0.7))
    tail = move_part(crow, (0, 0.35, 0.35, 0.8), 0, -o * 2)
    frog = critter_cell(dark[3, 3], 14, True)
    snail = critter_cell(dark[3, 4], 15, True)
    squirrel = critter_cell(dark[3, 5], 15, True)
    hedgehog = critter_cell(dark[3, 6], 15, True)
    beetle = critter_cell(dark[3, 7], 12, True)
    eagle, stone = critter_cell(mountain[3, 5], 18, True, (
        rock, lambda rgb, yf: ((grey(rgb) >= 24) | (yf < 0.6)) & ~rock(rgb, yf), (1, 0)))
    rat = critter_cell(castle[5, 6], 15, True)
    bat = critter_cell(castle[5, 7], 16, False)
    snout = (0.78, 0.35, 1, 1)
    frames = {
        'crow': [crow] * 4 + [peck, move_part(crow, head, o, px(1.6)), peck] + [crow] * 2 + [caw] * 2
                + [crow] * 2 + [tail, crow],
        'frog': jump_frames(frog) + [frog, squash(frog, 0.03, -0.04), squash(frog, 0.05, -0.06), squash(frog, 0.03, -0.04)],
        'snail': [squash(snail, 0.07 * sin(2 * pi * i / 8), -0.03 * sin(2 * pi * i / 8)) for i in range(8)],
        'squirrel': jump_frames(squirrel) + [squirrel, move_part(squirrel, (0, 0, 0.5, 0.9), 0, -px(1)),
                                             squirrel, move_part(squirrel, snout, 0, o * 2)],
        'hedgehog': [squash(hedgehog, 0, 0, dy=d) for d in (0, -o, 0, -o)]
                    + [hedgehog, move_part(hedgehog, snout, o, 0), hedgehog, move_part(hedgehog, snout, o, -o)],
        'beetle': [squash(beetle, 0, 0, dx=dx, dy=dy) for dx, dy in ((0, 0), (o, -o), (0, 0), (-o, -o))] + [beetle] * 2,
        'eagle': [eagle] * 5 + [move_part(eagle, (0.45, 0, 1, 0.38), -px(0.8), 0)] * 3 + [eagle] * 2
                 + [squash(eagle, 0.05, -0.02), squash(eagle, 0.08, -0.03), squash(eagle, 0.05, -0.02)] + [eagle] * 2,
        'rat': [squash(rat, 0, 0, dy=d) for d in (0, -o, -o * 2, -o)]
               + [rat, move_part(rat, snout, o, 0), rat, move_part(rat, snout, o, -o)],
        'bat': [squash(bat, 0, k, anchor='center') for k in (0, -0.35, -0.6, -0.35)],
    }
    def keep(block, region):
        """Only the pixels inside region (fractions of the picture's box)."""
        box = block.getbbox()
        bw, bh = box[2] - box[0], box[3] - box[1]
        r = (box[0] + round(region[0] * bw), box[1] + round(region[1] * bh),
             box[0] + round(region[2] * bw), box[1] + round(region[3] * bh))
        out = Image.new('RGBA', block.size)
        part = block.crop(r)
        out.paste(part, r[:2], part)
        return squash(out, 0, 0, dy=box[3] - out.getbbox()[3])

    def ball(block):
        """The round spiny back mirrored into a whole ball."""
        box = block.getbbox()
        half = block.crop((box[0], box[1], (box[0] + box[2]) // 2, box[1] + round((box[3] - box[1]) * 0.88)))
        whole = Image.new('RGBA', (half.width * 2, half.height))
        whole.paste(half, (0, 0), half)
        mirror = half.transpose(Image.FLIP_LEFT_RIGHT)
        whole.paste(mirror, (half.width, 0), mirror)
        out = Image.new('RGBA', block.size)
        out.paste(whole, ((block.width - whole.width) // 2, box[3] - whole.height), whole)
        return squash(out, -0.18, 0)

    # hidden: the hedgehog rolled into a spiky ball, the snail gone into its shell
    hidden = {
        'hedgehog': ball(hedgehog),
        'snail': keep(snail, (0, 0, 0.64, 0.88)),
    }
    # drawn under the bird and never turned round with it
    perches = {'crow': branch, 'eagle': stone}
    sheet = Image.new('RGBA', (CRITTER_W * CRITTER_COLUMNS, CRITTER_H * len(frames)))
    for row, (name, cells) in enumerate(frames.items()):
        CRITTERS[name].update(row=row, frames=len(cells))
        if name in hidden:
            CRITTERS[name]['hideFrame'] = len(cells)
            cells = cells + [hidden[name]]
        if name in perches:
            CRITTERS[name]['perchFrame'] = len(cells)
            cells = cells + [perches[name]]
        assert len(cells) <= CRITTER_COLUMNS, name
        for i, cell in enumerate(cells):
            sheet.paste(cell, (i * CRITTER_W, row * CRITTER_H))
    return sheet


# ---------------------------------------------------------------- maps

class Map:
    def __init__(self, packer):
        self.packer = packer
        self.layers = {name: [[0] * W for _ in range(H)] for name in ('Back', 'Main', 'Deco', 'Front')}
        self.coins = []
        self.apples = []
        self.doors = []
        self.critters = []
        self.people = []

    def put(self, layer, r, c, tid):
        if not (0 <= r < H and 0 <= c < W):
            return
        if tid in self.packer.empty and tid not in self.packer.meta:
            return
        # scenery over scenery: the later picture goes on Main, which only blocks where a tile has collision,
        # then on Deco, drawn over Main but still behind the hero
        if layer == 'Back' and self.layers['Back'][r][c]:
            layer = 'Main' if not self.layers['Main'][r][c] else 'Deco'
        self.layers[layer][r][c] = tid + 1

    def block(self, layer, name, r, c):
        """Places a block with its bottom-left tile at (r, c)."""
        base, w, h = self.packer.blocks[name]
        for dr in range(h):
            for dc in range(w):
                self.put(layer, r - h + 1 + dr, c + dc, base + dr * COLUMNS + dc)

    def top(self, name, r):
        """World y of the top of a block placed with its bottom row at r."""
        h = self.packer.blocks[name][2]
        return (r - h + 1) * 16 + self.packer.boxes[name][1] / S

    def hang(self, layer, name, r, c):
        """Places a block with its top-left tile at (r, c)."""
        self.block(layer, name, r + self.packer.blocks[name][2] - 1, c)

    def ground(self, kind, cols):
        period = self.packer.blocks[kind + '_body'][1]
        for c in cols:
            # grass and pebbles stay behind the hero: walking through it hid his feet
            self.put('Back', GROUND_ROW - 1, c, self.packer.tile(kind + '_top', 0, c % period))
            self.put('Main', GROUND_ROW, c, self.packer.tile(kind + '_body', 0, c % period))
            self.put('Main', GROUND_ROW + 1, c, self.packer.tile(kind + '_body', 1, c % period))

    def water(self, kind, cols):
        for c in cols:
            self.put('Back', GROUND_ROW, c, self.packer.tile(kind))
            self.put('Main', GROUND_ROW, c, self.packer.tile(kind + '_hit'))
            self.put('Front', GROUND_ROW, c, self.packer.tile(kind + '_glass'))
            self.deep_water(kind, c)

    def deep_water(self, kind, c):
        self.put('Back', GROUND_ROW + 1, c, self.packer.tile(kind + '_deep'))
        self.put('Main', GROUND_ROW + 1, c, self.packer.tile(kind + '_deep_hit'))
        self.put('Front', GROUND_ROW + 1, c, self.packer.tile(kind + '_deep_glass'))

    def platform(self, prefix, r, c0, c1):
        whole = f'{prefix}_{c1 - c0 + 1}'
        if whole in self.packer.blocks:
            # a painted platform: what grows on top stays scenery, only the lower row stands in the way
            base = self.packer.blocks[whole][0]
            for c in range(c1 - c0 + 1):
                self.put('Back', r - 1, c0 + c, base + c)
                self.put('Main', r, c0 + c, base + COLUMNS + c)
            return
        for c in range(c0, c1 + 1):
            name = prefix + ('_l' if c == c0 and c1 > c0 else '_r' if c == c1 and c1 > c0 else '_m')
            self.block('Main', name if name in self.packer.blocks else prefix, r, c)

    def coin(self, r, c):
        self.coins.append((r, c))

    def apple(self, r, c):
        """A молодильное яблоко: gives the hero half of his strength back."""
        self.apples.append((r, c))

    def door(self, x, y, w, h, target, spawn):
        """A door to the screen named target (assets/hd/<target>.json), the hero comes out at spawn."""
        self.doors.append((x, y, w, h, target, spawn))

    def critter(self, name, x0, x1, feet, face_left=False):
        """An animal living between world x0 and x1 (the same for one that stays) with its feet at y = feet."""
        self.critters.append((name, x0, x1, feet, face_left))

    def person(self, name, x0, x1, feet, **extra):
        """One of the family or an enemy (people.PEOPLE) between world x0 and x1, feet at y = feet."""
        self.people.append((name, x0, x1, feet, extra))

    def collision_maps(self):
        """World-pixel bitmaps of what Kolobok stands on and of what kills him, as GameMap sees the Main layer."""
        solid = [[0] * 640 for _ in range(240)]
        damage = [[0] * 640 for _ in range(240)]
        for r in range(H):
            for c in range(W):
                t = self.layers['Main'][r][c]
                m = self.packer.meta.get(t - 1) if t else None
                if not m or 'collision' not in m:
                    continue
                x, y, w, h = (v // S for v in m['collision'])
                cells = damage if m.get('damage') else solid
                for yy in range(max(0, r * 16 + y), min(240, r * 16 + y + h)):
                    row = cells[yy]
                    for xx in range(max(0, c * 16 + x), min(640, c * 16 + x + w)):
                        row[xx] = 1
        return solid, damage

    def fix_coins(self, starts):
        """Coins out of Kolobok's reach or stuck in a platform move to the nearest free cell he can touch."""
        from reach import reachable, HB_X, HB_Y, HB_W, HB_H
        solid, damage = self.collision_maps()
        seen = self.seen = reachable(solid, damage, starts)
        # cells touched by the hitbox from some reachable position, with the coins' 3 px inset
        touched = set()
        for x, y in seen:
            hx, hy = x + HB_X, y + HB_Y
            for r in range((hy - 13) // 16, (hy + HB_H) // 16 + 1):
                if not (r * 16 + 13 > hy and r * 16 + 3 < hy + HB_H):
                    continue
                for c in range((hx - 13) // 16, (hx + HB_W) // 16 + 1):
                    if c * 16 + 13 > hx and c * 16 + 3 < hx + HB_W:
                        touched.add((r, c))

        def free(r, c):
            if not (0 <= r < H and 0 <= c < W) or (r, c) not in touched:
                return False
            return not any(solid[y][x] or damage[y][x] for y in range(r * 16 + 3, r * 16 + 13)
                           for x in range(c * 16 + 3, c * 16 + 13))

        fixed = []
        for i, (r, c) in enumerate(self.coins):
            if free(r, c):
                continue
            others = set(self.coins[:i] + self.coins[i + 1:])
            near = sorted(((dr, dc) for dr in range(-6, 7) for dc in range(-6, 7)),
                          key=lambda d: abs(d[0]) + 1.5 * abs(d[1]) + (0.25 if d[0] < 0 else 0))
            for dr, dc in near:
                if free(r + dr, c + dc) and (r + dr, c + dc) not in others:
                    self.coins[i] = (r + dr, c + dc)
                    fixed.append(((r, c), self.coins[i]))
                    break
            else:
                fixed.append(((r, c), None))
        return fixed

    def to_json(self, backdrop, spawn, background, props=()):
        exits = dict(props)
        starts = [spawn]
        if exits.get('exitLeft', True):
            starts.append((0, STAND))
        if exits.get('exitRight', True):
            starts.append((640 - 25, STAND))
        for old, new in self.fix_coins(starts):
            print(f'  {backdrop}: coin {old} -> {new}')
        layers = [{'id': 1, 'name': 'Backdrop', 'type': 'imagelayer', 'image': f'hd/{backdrop}',
                   'x': 0, 'y': 0, 'opacity': 1, 'visible': True}]
        for i, name in enumerate(('Back', 'Main', 'Deco', 'Front')):
            layers.append({'id': i + 2, 'name': name, 'type': 'tilelayer', 'width': W, 'height': H, 'x': 0, 'y': 0,
                           'opacity': 1, 'visible': True, 'data': [t for row in self.layers[name] for t in row]})
        objects = []
        for r, c in self.coins:
            objects.append({'id': len(objects) + 1, 'name': '', 'type': 'coin', 'x': c * 16, 'y': r * 16,
                            'width': 16, 'height': 16, 'rotation': 0, 'visible': True})
        for r, c in self.apples:
            objects.append({'id': len(objects) + 1, 'name': '', 'type': 'apple', 'x': c * 16, 'y': r * 16,
                            'width': 16, 'height': 16, 'rotation': 0, 'visible': True})
        for x, y, w, h, target, (sx, sy) in self.doors:
            objects.append({'id': len(objects) + 1, 'name': '', 'type': 'door', 'x': x, 'y': y,
                            'width': w, 'height': h, 'rotation': 0, 'visible': True,
                            'properties': [{'name': 'target', 'type': 'string' if isinstance(target, str) else 'int',
                                            'value': target},
                                           {'name': 'spawnX', 'type': 'int', 'value': sx},
                                           {'name': 'spawnY', 'type': 'int', 'value': sy}]})
        for name, x0, x1, feet, face_left in self.critters:
            spec = CRITTERS[name]
            traits = [{'name': n, 'type': 'string' if n in ('mode', 'react') else 'float' if n == 'speed' else 'int',
                       'value': spec[n]}
                      for n in ('row', 'frames', 'moving', 'frameMs', 'mode', 'speed', 'react', 'hideFrame', 'perchFrame', 'burst')
                      if n in spec]
            traits.append({'name': 'faceLeft', 'type': 'bool', 'value': face_left})
            objects.append({'id': len(objects) + 1, 'name': name, 'type': 'critter', 'x': x0, 'y': feet - 16,
                            'width': x1 - x0, 'height': 16, 'rotation': 0, 'visible': True, 'properties': traits})
        import people
        for name, x0, x1, feet, extra in self.people:
            objects.append({'id': len(objects) + 1, 'name': people.PEOPLE[name]['name'], 'type': 'npc',
                            'x': x0, 'y': feet - 16, 'width': max(1, x1 - x0), 'height': 16, 'rotation': 0,
                            'visible': True, 'properties': people.traits(name, extra)})
        layers.append({'id': 6, 'name': 'Items', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
                       'opacity': 1, 'visible': True, 'objects': objects})
        layers.append({'id': 7, 'name': 'Hero', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
                       'opacity': 1, 'visible': True,
                       'objects': [{'id': len(objects) + 1, 'name': 'Hero', 'type': 'spawn',
                                    'x': spawn[0], 'y': spawn[1], 'width': 25, 'height': 22,
                                    'rotation': 0, 'visible': True}]})
        level = {
            'type': 'map', 'version': '1.6', 'tiledversion': '1.7.2', 'orientation': 'orthogonal',
            'renderorder': 'right-down', 'width': W, 'height': H, 'tilewidth': 16, 'tileheight': 16,
            'infinite': False, 'backgroundcolor': background, 'nextlayerid': 8, 'nextobjectid': len(objects) + 2,
            'layers': layers, 'tilesets': [{'firstgid': 1, 'source': 'hd/tiles.json'}],
        }
        if props:
            level['properties'] = [{'name': n, 'type': 'bool' if isinstance(v, bool) else 'string', 'value': v}
                                   for n, v in props]
        return level


STAND = GROUND_ROW * 16 - 22    # y of a hero standing on the ground


# the screens are laid out in regions.py and halloween.py


# ---------------------------------------------------------------- preview

def preview(m, tiles, backdrop, hero, fx, path):
    img = backdrop.copy().convert('RGBA')

    def draw(name):
        for r in range(H):
            for c in range(W):
                t = m.layers[name][r][c]
                if t:
                    t -= 1
                    tile = tiles.crop(((t % COLUMNS) * T, (t // COLUMNS) * T,
                                       (t % COLUMNS + 1) * T, (t // COLUMNS + 1) * T))
                    img.alpha_composite(tile, (c * T, r * T))

    draw('Back')
    draw('Main')
    draw('Deco')
    coin = fx.crop((0, FX, FX, 2 * FX))
    for r, c in m.coins:
        img.alpha_composite(coin, (c * T, r * T))
    img.alpha_composite(hero.crop((0, 0, FRAME_W, FRAME_H)), ((4 - 4) * S, (STAND - 2) * S))
    draw('Front')
    from PIL import ImageDraw
    d = ImageDraw.Draw(img)
    # where Kolobok's feet can be: shows what reach.py thinks is reachable
    for x, y in getattr(m, 'seen', ()):
        fx_, fy_ = (x + 12) * S, (y + 22) * S
        d.point((fx_, fy_), fill=(255, 0, 255, 255))
    for x, y, w, h, *_ in m.doors:
        d.rectangle((x * S, y * S, (x + w) * S - 1, (y + h) * S - 1), outline=(255, 255, 0, 255), width=2)
    img.save(path)


def build_touch():
    """Wooden pads from art/hd_src/touch_*.jpg -> assets/hd/touch.png (4x2 cells)."""
    a_path, b_path = HD_SRC / 'touch_a.jpg', HD_SRC / 'touch_b.jpg'
    if not a_path.exists() or not b_path.exists():
        print('touch pads missing, skip')
        return
    cell = 128
    a = grid_cells(key_out(Image.open(a_path)), 2, 2)
    b = grid_cells(key_out(Image.open(b_path)), 2, 2)
    # row0: left, right, up, down; row1: jump-left, jump-right, circle, blank pad
    sprites = [a[0, 0], a[0, 1], a[1, 0], b[1, 0], b[0, 0], b[0, 1], a[1, 1], b[1, 1]]
    sheet = Image.new('RGBA', (cell * 4, cell * 2))
    for i, sprite in enumerate(sprites):
        margin = 8
        k = min((cell - margin) / max(1, sprite.width), (cell - margin) / max(1, sprite.height))
        w, h = max(1, round(sprite.width * k)), max(1, round(sprite.height * k))
        small = sprite.resize((w, h), Image.LANCZOS)
        x = (i % 4) * cell + (cell - w) // 2
        y = (i // 4) * cell + (cell - h) // 2
        sheet.paste(small, (x, y), small)
    OUT.mkdir(parents=True, exist_ok=True)
    PREVIEW.mkdir(exist_ok=True)
    sheet.save(OUT / 'touch.png')
    preview = Image.new('RGBA', sheet.size, (40, 24, 48, 255))
    preview.alpha_composite(sheet)
    preview.save(PREVIEW / 'touch.png')
    print(f'touch pads {sheet.size}')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    PREVIEW.mkdir(exist_ok=True)
    build_touch()

    hero = build_hero()
    hero.save(OUT / 'hero.png')
    fx, fx_cells = build_fx()
    fx.save(OUT / 'fx.png')

    packer, oak, gate, critters = build_tileset(fx_cells)
    critters.save(OUT / 'critters.png')
    import people
    sheet = people.build_people()
    sheet.save(OUT / 'people.png')
    big = Image.new('RGBA', sheet.size, (90, 120, 150, 255))
    big.alpha_composite(sheet)
    big.save(PREVIEW / 'people.png')
    tiles = packer.image()
    tiles.save(OUT / 'tiles.png')
    json.dump(packer.tileset_json(tiles.height // T), open(OUT / 'tiles.json', 'w', encoding='utf-8'), indent=1)

    import regions
    import halloween
    screens, backdrops = {}, {}
    overworld, gate_x = regions.build(packer, Map, oak, gate)
    for name, (m, level, backdrop) in (overworld | halloween.build(packer, Map)).items():
        screens[name] = (m, level)
        backdrops[name] = backdrop
    # the story over the screens (quests.py), its items and the screens of its own
    import items
    import quests
    items.save(OUT)
    quests.save(OUT)
    for name, (m, level, backdrop) in quests.apply(screens, packer, Map, oak).items():
        screens[name] = (m, level)
        backdrops[name] = backdrop
    for name, (m, level) in screens.items():
        backdrops[name].save(OUT / f'{name}_bg.png')
        for attempt in range(20):
            # a scanner or a running game may hold the file for a moment
            try:
                with open(OUT / f'{name}.json', 'w', encoding='utf-8') as f:
                    json.dump(level, f)
                break
            except OSError:
                if attempt == 19:
                    raise
                time.sleep(0.25)
        preview(m, tiles, backdrops[name], hero, fx, PREVIEW / f'world_{name}.png')
        print(f'{name}: {len(m.coins)} coins, doors {[d[:4] for d in m.doors]}')

    big = hero.resize((hero.width * 2, hero.height * 2), Image.NEAREST)
    bg = Image.new('RGBA', big.size, (127, 184, 232, 255))
    bg.alpha_composite(big)
    bg.save(PREVIEW / 'hero.png')
    big = fx.resize((fx.width * 3, fx.height * 3), Image.NEAREST)
    bg = Image.new('RGBA', big.size, (40, 40, 60, 255))
    bg.alpha_composite(big)
    bg.save(PREVIEW / 'fx.png')
    print(f'tiles {tiles.size}, oak deck y={oak["deck_y"]:.0f} row {oak["deck_row"]}, castle gate x={gate_x}')


if __name__ == '__main__':
    import sys
    if '--touch' in sys.argv:
        build_touch()
    else:
        main()
