"""Builds the HD world from generated art: the hero, effects, one shared tileset and five screens.

    python tools/build_world.py     # writes assets/hd/*, previews go to tmp_view/world_*.png

The game world keeps its 640x240 coordinates; HD art has S = 3 texels per world pixel,
so on a 1920x1080 display (the 640x360 logical screen times 3) every texel is exactly one pixel:
a 48x48 tile covers a 16x16 map cell and the hero's 96x72 frame covers 32x24.
Screens: meadow -> dark forest -> mountains -> castle gate (door) <-> castle hall.
"""
import json
import shutil
from collections import deque
from math import ceil, cos, hypot, pi, sin
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / 'art' / 'raw'
GENERATED = Path.home() / '.cursor' / 'projects' / 'd-Projects-cpp-dizzy' / 'assets'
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
    w, h = img.size
    px = img.load()
    patch = [px[x, y] for x in range(2, 10) for y in range(2, 10)]
    bg = tuple(sorted(p[i] for p in patch)[len(patch) // 2] for i in range(3))
    out = Image.new('RGBA', img.size)
    o = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            d = (r - bg[0]) ** 2 + (g - bg[1]) ** 2 + (b - bg[2]) ** 2
            magenta = r > 150 and b > 100 and g < r - 80 and g < b - 40
            o[x, y] = (0, 0, 0, 0) if d < tol * tol or magenta else (r, g, b, 255)
    # the background bleeds into the outline: peel pinkish edge pixels
    for _ in range(2):
        edge = []
        for y in range(1, h - 1):
            for x in range(1, w - 1):
                r, g, b, a = o[x, y]
                if a and r > 80 and b > 50 and g < r - 35 and g < b - 15 and \
                        not (o[x - 1, y][3] and o[x + 1, y][3] and o[x, y - 1][3] and o[x, y + 1][3]):
                    edge.append((x, y))
        for p in edge:
            o[p] = (0, 0, 0, 0)
    return out


def shrink(img, size):
    """Resize with premultiplied alpha, then make the alpha binary for crisp sprite edges."""
    method = Image.BOX if size[0] <= img.width else Image.LANCZOS
    small = img.convert('RGBa').resize(size, method).convert('RGBA')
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
    out.paste(part, (r[0] + dx, r[1] + dy), part)
    return out


def close_eyes(block, is_eye, top_frac=0.6):
    """Eyelids: the eye pixels take the colour of the face around them, a dark line marks the shut eye."""
    box = block.getbbox()
    p = block.load()
    limit = box[1] + (box[3] - box[1]) * top_frac
    eyes = [(x, y) for y in range(box[1], round(limit)) for x in range(box[0], box[2])
            if p[x, y][3] and is_eye(p[x, y])]
    if not eyes:
        return block.copy()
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
        return r > 170 and g > 120 and b < 110 and r - b > 90

    shut = close_eyes(block, is_eye)
    head = (0, 0, 1, 0.42)
    left, right = move_part(block, head, -px(0.7), 0), move_part(block, head, px(0.7), 0)
    return [block] * 6 + [shut] + [block] * 3 + [left] * 4 + [block] + [right] * 4 + [block] * 2 + [shut]


def goat_frames(block):
    """Grazing: dips its head and chews, then looks up again."""
    head = (0, 0, 0.42, 0.62)
    down = [move_part(block, head, 0, px(d)) for d in (0.7, 1.2, 1.5, 1.2, 1.5, 1.2, 1.5, 0.7)]
    return [block] * 8 + down + [block] * 4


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
        lift_front = round(FOOT_LIFT * max(0.0, sin(phase)))
        lift_back = round(FOOT_LIFT * max(0.0, -sin(phase)))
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
        self.col = self.row = self.shelf = 0

    def add(self, name, img, solid=False, damage=False, collision=None, hazard=None):
        """img is a whole number of tiles big. collision: None, 'alpha' or an (x, y, w, h) per tile.
        hazard (water, fire, spikes) picks how the hero dies on a damage tile."""
        w, h = img.width // T, img.height // T
        if self.col + w > COLUMNS:
            self.col, self.row, self.shelf = 0, self.row + self.shelf, 0
        base = self.row * COLUMNS + self.col
        self.images.append((img, self.col, self.row))
        self.blocks[name] = (base, w, h)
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
                    self.meta[tid] = {'collision': rect, 'damage': damage, 'hazard': hazard}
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

    def light(self, name, img, color, radius, flicker=True, warm=True):
        """A light source at the brightest spot of the block: the game draws a soft glow there.
        radius is in world pixels."""
        x, y = bright_spot(img, warm)
        c, r = int(x // T), int(y // T)
        m = self.meta.setdefault(self.tile(name, r, c), {})
        m['light'] = (x - c * T, y - r * T, px(radius), color, flicker)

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
            if m.get('desync'):
                props.append({'name': 'desync', 'type': 'bool', 'value': True})
            if m.get('blend'):
                props.append({'name': 'blend', 'type': 'float', 'value': round(m['blend'], 3)})
            if m.get('light'):
                x, y, radius, color, flicker = m['light']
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
    packer.add(name + '_body', ground.crop((0, T, ground.width, 3 * T)), collision=FULL)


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
    sheet = key_out(raw('dark_trees_raw.jpg'))
    found = sorted(components(sheet), reverse=True)[:3]
    boxes = sorted((box for n, box in found), key=lambda b: b[0])
    trees = [sheet.crop(box) for box in boxes]
    height = 12 * T
    return {name: on_tiles(scaled(tree, height / tree.height), h=12)
            for name, tree in zip(('df_oak', 'df_spruce', 'df_spooky'), trees)}


def build_facade(width_tiles=18):
    """Castle front; returns the block and the gate centre in texels from its left edge."""
    img = key_out(raw('castle_facade_raw.jpg'))
    box = img.getbbox()
    img = img.crop(box)
    sprite = fit_width(img, width_tiles * T)
    block = on_tiles(sprite, w=width_tiles)
    gate = (block.width - sprite.width) // 2 + sprite.width * (512 - box[0]) / img.width
    return block, gate


def build_backdrop(name, top_frac):
    """16:9 picture -> 8:3 screen; top_frac picks which part of the height is kept."""
    bg = raw(name)
    h = round(bg.width * 3 / 8)
    top = round((bg.height - h) * top_frac)
    return bg.crop((0, top, bg.width, top + h)).resize((W * T, H * T), Image.LANCZOS)


# ---------------------------------------------------------------- props

def build_tileset(fx_cells):
    packer = Packer()

    for name, strip in zip(('df', 'mt', 'cs'), strip_bands(key_out(raw('ground_strips_raw.jpg')))):
        add_ground(packer, 'g_' + name, build_ground(strip))
    add_ground(packer, 'g_meadow', build_ground(key_out(raw('ground_strip_raw.jpg'))))

    # campfire 2x2 tiles, only its logs and the base of the flame burn
    fire = anim_on_tiles([fx_cells[0, c] for c in range(8)], px(22), 2, 2)
    packer.add_anim('campfire', fire, 110, blend=1, damage=True, hazard='fire',
                    collision=lambda r, c: ((px(9), px(3), px(7), px(13)) if c == 0 else (0, px(3), px(7), px(13)))
                    if r == 1 else None)
    torch = anim_on_tiles([fx_cells[2, c] for c in range(8)], px(26), 1, 2)
    packer.add_anim('torch', torch, 110, blend=1)
    packer.light('campfire', fire[0], '#ff9a40', 46)
    packer.light('torch', torch[0], '#ffa850', 38)

    # -- meadow
    forest = grid_pick(key_out(raw('forest_tiles_raw.jpg')), 8, 8)

    def fp(r, c, k=0.4):
        return on_tiles(scaled(forest[r, c], k * S / 2))

    for name, (r, c) in {'bush_small': (5, 0), 'bush_big': (5, 2), 'flowers': (5, 3),
                         'grass_tall': (5, 5), 'fern': (5, 6)}.items():
        add_sway(packer, name, fp(r, c))
    packer.add_anim('mushrooms', wobble(fp(5, 4)), 140, blend=1)
    packer.add('stump', fp(2, 2))
    packer.add('boulder', fp(5, 7), solid=True)
    packer.add('sign', fp(4, 7))
    lantern = on_tiles(scaled(forest[7, 3], 0.3 * S / 2), align='top')
    packer.add('lantern', lantern)
    packer.light('lantern', lantern, '#ffc060', 26)
    packer.add('log', on_tiles(fit_width(forest[2, 6], 2 * T), align='top'), collision=PLATFORM)
    for name, c in (('ledge_l', 3), ('ledge_m', 4), ('ledge_r', 5)):
        packer.add(name, on_tiles(fit_width(forest[6, c], T), align='top'), collision=PLATFORM)
    add_water(packer, 'water', 'clear')

    oak, deck, x0, x1 = build_oak()
    deck_row = deck // T
    base = packer.add('oak', oak)
    ring_cols = []
    for c in range(oak.width // T):
        lo, hi = max(x0, c * T), min(x1, (c + 1) * T)
        if hi - lo > px(2):
            packer.meta[base + deck_row * COLUMNS + c] = {
                'collision': (lo - c * T, deck - deck_row * T, hi - lo, px(4)), 'damage': False}
            ring_cols.append(c)
    oak_info = {'deck_row': deck_row, 'deck_y': deck / S, 'ring_cols': ring_cols}

    # -- dark forest
    dark = grid_pick(key_out(raw('darkforest_tiles_raw.jpg')), 8, 8)

    def dp(r, c, k=0.4, align='bottom'):
        return on_tiles(scaled(dark[r, c], k * S / 2), align=align)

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
    packer.add('df_hollow', on_tiles(fit_width(dark[1, 1], 2 * T)), solid=True)
    packer.add('df_stump', dp(1, 2))
    packer.add('df_sign', dp(1, 4))
    packer.add_anim('df_owl', owl_frames(dp(3, 0, 0.45)), 160, blend=1)
    df_lantern = dp(4, 0, 0.3, align='top')
    packer.add('df_lantern', df_lantern)
    packer.light('df_lantern', df_lantern, '#ffb850', 30)
    packer.add('df_hut', dp(4, 3, 0.6))
    packer.add_anim('df_cauldron', wobble(dp(4, 4, 0.3), sx=0.02, sy=0.03), 120, blend=1)
    shrooms = dp(6, 7, 0.35)
    packer.add_anim('df_shrooms', wobble(shrooms, sx=0.03, sy=0.05), 160, blend=1)
    packer.light('df_shrooms', shrooms, '#b0e0ff', 18, flicker=False, warm=False)
    for name, c in (('df_ledge_l', 3), ('df_ledge_m', 4), ('df_ledge_r', 5)):
        packer.add(name, on_tiles(fit_width(dark[2, c], T), align='top'), collision=PLATFORM)
    add_water(packer, 'df_swamp', 'swamp')
    packer.add('df_stone', fit(dark[6, 3], T, T), collision=(0, px(2), T, T - px(2)))
    for name, tree in build_dark_trees().items():
        packer.add(name, tree)

    # -- mountains
    mountain = grid_pick(key_out(raw('mountain_tiles_raw.jpg')), 8, 8)

    def mp(r, c, k=0.4, align='bottom'):
        return on_tiles(scaled(mountain[r, c], k * S / 2), align=align)

    for name, (r, c) in {'mt_sapling': (2, 6), 'mt_drybush': (2, 7), 'mt_edelweiss': (3, 6),
                         'mt_heather': (3, 7)}.items():
        add_sway(packer, name, mp(r, c))
    add_sway(packer, 'mt_flags', mp(4, 4, 0.5), duration=200)
    packer.add('mt_rock', fit(mountain[0, 0], T, T), collision=FULL)
    packer.add('mt_rock_snow', fit(mountain[0, 1], T, T), collision=FULL)
    packer.add('mt_rock_grass', fit(mountain[0, 2], T, T), collision=FULL)
    packer.add('mt_ledge', on_tiles(fit_width(mountain[0, 6], T), align='top'), collision=PLATFORM)
    packer.add('mt_post_l', on_tiles(fit_height(mountain[1, 0], 2 * T - px(4)), 1, 2))
    packer.add('mt_post_r', on_tiles(fit_height(mountain[1, 2], 2 * T - px(4)), 1, 2))
    packer.add('mt_boulders', mp(2, 2))
    packer.add('mt_snow', mp(2, 5, 0.35))
    packer.add_anim('mt_goat', goat_frames(mp(3, 4, 0.5)), 150, blend=1)
    packer.add('mt_sign', mp(4, 2, 0.35))
    packer.add('mt_cairn', mp(4, 3, 0.35))
    packer.add('mt_bell', mp(4, 5, 0.4))
    firepit = mp(4, 6, 0.35)
    packer.add('mt_firepit', firepit)
    packer.light('mt_firepit', firepit, '#ff9a40', 30)
    packer.add('mt_tent', mp(4, 7, 0.5))
    packer.add('mt_icespikes', on_tiles(fit_width(mountain[5, 0], T), 1, 1), damage=True, hazard='spikes')
    packer.add('mt_spikes', on_tiles(fit_width(mountain[5, 1], T), 1, 1), damage=True, hazard='spikes')

    # -- castle
    castle = grid_pick(key_out(raw('castle_tiles_raw.jpg')), 8, 8)

    def cp(r, c, k=0.4, align='bottom'):
        return on_tiles(scaled(castle[r, c], k * S / 2), align=align)

    add_sway(packer, 'cs_flag', cp(6, 2, 0.45), duration=180)
    add_sway(packer, 'cs_banner_red', cp(2, 4, 0.45, align='top'), hang=True, duration=360)
    add_sway(packer, 'cs_banner_blue', cp(2, 5, 0.45, align='top'), hang=True, duration=380)
    add_sway(packer, 'cs_ivy', cp(6, 4, 0.4, align='top'), hang=True, duration=330)
    packer.add('cs_plank', on_tiles(fit(castle[1, 2], T, px(8)), 1, 1, align='top'), collision=(0, px(0.5), T, px(6)))
    for name, c in (('cs_ledge_l', 4), ('cs_ledge_m', 5), ('cs_ledge_r', 6)):
        packer.add(name, on_tiles(fit_width(castle[1, c], T), align='top'), collision=PLATFORM)
    packer.add('cs_door', on_tiles(fit(castle[2, 0], 2 * T, 3 * T - px(4)), 2, 3))
    packer.add('cs_armor', cp(3, 0, 0.45))
    packer.add('cs_throne', cp(3, 1, 0.55))
    chandelier = cp(3, 2, 0.5, align='top')
    packer.add('cs_chandelier', chandelier)
    packer.light('cs_chandelier', chandelier, '#ffc070', 56)
    candle = cp(3, 3, 0.3)
    packer.add('cs_candle', candle)
    packer.light('cs_candle', candle, '#ffc070', 22)
    packer.add('cs_bookshelf', cp(3, 4, 0.55))
    packer.add('cs_table', cp(3, 5, 0.45))
    packer.add('cs_chest', cp(3, 6, 0.35))
    packer.add('cs_barrel', cp(4, 0, 0.35))
    packer.add('cs_crate', cp(4, 1, 0.35))
    packer.add('cs_sack', cp(4, 2, 0.35))
    packer.add('cs_cage', cp(4, 5, 0.45))
    packer.add('cs_lever', cp(4, 6, 0.3))
    packer.add('cs_skull', cp(5, 4, 0.25))
    packer.add('cs_gargoyle', cp(6, 7, 0.4))
    packer.add('cs_spikes', on_tiles(fit_width(castle[5, 0], T), 1, 1), damage=True, hazard='spikes')
    add_water(packer, 'cs_moat', 'moat')
    facade, gate = build_facade()
    packer.add('cs_facade', facade)

    return packer, oak_info, gate


# ---------------------------------------------------------------- maps

class Map:
    def __init__(self, packer):
        self.packer = packer
        self.layers = {name: [[0] * W for _ in range(H)] for name in ('Back', 'Main', 'Front')}
        self.coins = []
        self.doors = []

    def put(self, layer, r, c, tid):
        if not (0 <= r < H and 0 <= c < W):
            return
        if tid in self.packer.empty and tid not in self.packer.meta:
            return
        # scenery over scenery: the later picture goes on Main, which only blocks where a tile has collision
        if layer == 'Back' and self.layers['Back'][r][c] and not self.layers['Main'][r][c]:
            layer = 'Main'
        self.layers[layer][r][c] = tid + 1

    def block(self, layer, name, r, c):
        """Places a block with its bottom-left tile at (r, c)."""
        base, w, h = self.packer.blocks[name]
        for dr in range(h):
            for dc in range(w):
                self.put(layer, r - h + 1 + dr, c + dc, base + dr * COLUMNS + dc)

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
        for c in range(c0, c1 + 1):
            name = prefix + ('_l' if c == c0 and c1 > c0 else '_r' if c == c1 and c1 > c0 else '_m')
            self.block('Main', name if name in self.packer.blocks else prefix, r, c)

    def coin(self, r, c):
        self.coins.append((r, c))

    def door(self, x, y, w, h, target, spawn):
        self.doors.append((x, y, w, h, target, spawn))

    def to_json(self, backdrop, spawn, background, props=()):
        layers = [{'id': 1, 'name': 'Backdrop', 'type': 'imagelayer', 'image': f'hd/{backdrop}',
                   'x': 0, 'y': 0, 'opacity': 1, 'visible': True}]
        for i, name in enumerate(('Back', 'Main', 'Front')):
            layers.append({'id': i + 2, 'name': name, 'type': 'tilelayer', 'width': W, 'height': H, 'x': 0, 'y': 0,
                           'opacity': 1, 'visible': True, 'data': [t for row in self.layers[name] for t in row]})
        objects = []
        for r, c in self.coins:
            objects.append({'id': len(objects) + 1, 'name': '', 'type': 'coin', 'x': c * 16, 'y': r * 16,
                            'width': 16, 'height': 16, 'rotation': 0, 'visible': True})
        for x, y, w, h, target, (sx, sy) in self.doors:
            objects.append({'id': len(objects) + 1, 'name': '', 'type': 'door', 'x': x, 'y': y,
                            'width': w, 'height': h, 'rotation': 0, 'visible': True,
                            'properties': [{'name': 'target', 'type': 'int', 'value': target},
                                           {'name': 'spawnX', 'type': 'int', 'value': sx},
                                           {'name': 'spawnY', 'type': 'int', 'value': sy}]})
        layers.append({'id': 5, 'name': 'Items', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
                       'opacity': 1, 'visible': True, 'objects': objects})
        layers.append({'id': 6, 'name': 'Hero', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
                       'opacity': 1, 'visible': True,
                       'objects': [{'id': len(objects) + 1, 'name': 'Hero', 'type': 'spawn',
                                    'x': spawn[0], 'y': spawn[1], 'width': 25, 'height': 22,
                                    'rotation': 0, 'visible': True}]})
        level = {
            'type': 'map', 'version': '1.6', 'tiledversion': '1.7.2', 'orientation': 'orthogonal',
            'renderorder': 'right-down', 'width': W, 'height': H, 'tilewidth': 16, 'tileheight': 16,
            'infinite': False, 'backgroundcolor': background, 'nextlayerid': 7, 'nextobjectid': len(objects) + 2,
            'layers': layers, 'tilesets': [{'firstgid': 1, 'source': 'hd/tiles.json'}],
        }
        if props:
            level['properties'] = [{'name': n, 'type': 'bool' if isinstance(v, bool) else 'string', 'value': v}
                                   for n, v in props]
        return level


STAND = GROUND_ROW * 16 - 22    # y of a hero standing on the ground


def meadow(packer, oak):
    m = Map(packer)
    creek = (25, 26)
    m.ground('g_meadow', [c for c in range(W) if c not in creek])
    m.water('water', creek)

    # the great oak: its ring row is solid, the rest is scenery
    tree_col = 2
    base, w, h = packer.blocks['oak']
    for dr in range(h):
        for dc in range(w):
            tid = base + dr * COLUMNS + dc
            m.put('Main' if tid in packer.meta else 'Back', dr, tree_col + dc, tid)
    ring_cols = [tree_col + c for c in oak['ring_cols']]

    # stepping stones up to the ring: at most 32 px apart, zigzagging away from the tree
    ground, deck = GROUND_ROW * 16, oak['deck_y']
    steps = max(1, ceil((ground - deck) / 32)) - 1
    for i in range(1, steps + 1):
        row = int((ground - (ground - deck) * i / (steps + 1)) // 16)
        col = ring_cols[-1] + 2 + 3 * (steps - i)
        m.platform('ledge', row, col, col + 1)
        m.coin(row - 1, col)

    m.block('Back', 'bush_small', 12, 0)
    m.block('Back', 'flowers', 12, 10)
    m.block('Back', 'bush_big', 12, 14)
    m.block('Back', 'mushrooms', 12, 17)
    m.block('Back', 'fern', 12, 20)
    m.block('Back', 'stump', 12, 22)
    m.block('Back', 'grass_tall', 12, 24)
    m.block('Back', 'flowers', 12, 27)
    m.block('Main', 'boulder', 12, 28)
    m.block('Main', 'campfire', 12, 34)
    m.block('Back', 'sign', 12, 38)

    # floating logs from the boulder up over the campfire, 32 px per step
    m.block('Main', 'log', 10, 31)
    m.block('Main', 'log', 8, 35)
    m.platform('ledge', 6, 37, 39)
    m.hang('Back', 'lantern', 7, 38)

    m.coin(oak['deck_row'] - 1, ring_cols[0] + 1)
    m.coin(12, 12)
    m.coin(12, 16)
    m.coin(10, 25)
    m.coin(9, 32)
    m.coin(10, 35)
    m.coin(7, 36)
    m.coin(5, 38)
    m.coin(5, 39)
    return m, m.to_json('meadow_bg.png', (4, STAND), '#7fb8e8', props=[('title', 'ДУБОВЫЙ ЛУГ'), ('ambient', 'leaves')])


def darkforest(packer):
    m = Map(packer)
    swamp = (11, 12, 14, 15)
    m.ground('g_df', [c for c in range(W) if c not in swamp and c != 13])
    m.water('df_swamp', swamp)
    m.put('Main', GROUND_ROW, 13, packer.tile('df_stone'))
    m.deep_water('df_swamp', 13)

    m.block('Back', 'df_spooky', 12, -1)
    m.block('Back', 'df_spruce', 12, 16)
    m.block('Back', 'df_oak', 12, 28)
    m.hang('Back', 'df_web', 0, 9)
    m.hang('Back', 'df_vine', 0, 13)
    m.hang('Back', 'df_moss', 0, 20)
    m.hang('Back', 'df_vine', 0, 26)
    m.hang('Back', 'df_lantern', 3, 33)

    m.block('Back', 'df_fern', 12, 1)
    m.block('Back', 'df_bluecap', 12, 4)
    m.block('Back', 'df_daisies', 12, 7)
    m.block('Back', 'df_cattails', 12, 9)
    m.block('Back', 'df_cattails', 12, 16)
    m.block('Back', 'df_grass', 12, 18)
    m.block('Back', 'df_toadstool', 12, 21)
    m.block('Back', 'df_bluebells', 12, 23)
    m.block('Main', 'df_hollow', 12, 25)
    m.block('Back', 'df_violets', 12, 29)
    m.block('Back', 'df_berries', 12, 31)
    m.block('Back', 'df_shrooms', 12, 33)
    m.block('Back', 'df_hut', 12, 35)
    m.block('Back', 'df_sign', 12, 39)

    # a climb along mossy ledges into the canopy and down again
    m.platform('df_ledge', 11, 18, 19)
    m.platform('df_ledge', 9, 21, 23)
    m.platform('df_ledge', 7, 25, 26)
    m.platform('df_ledge', 9, 29, 30)
    m.platform('df_ledge', 11, 33, 34)
    m.block('Back', 'df_owl', 8, 23)

    m.coin(12, 5)
    m.coin(12, 13)
    m.coin(10, 19)
    m.coin(8, 21)
    m.coin(8, 22)
    m.coin(6, 25)
    m.coin(6, 26)
    m.coin(4, 26)
    m.coin(8, 30)
    m.coin(10, 34)
    m.coin(12, 37)
    return m, m.to_json('darkforest_bg.png', (4, STAND), '#0e1d1c', props=[('title', 'ДРЕМУЧИЙ ЛЕС'), ('ambient', 'fireflies')])


def mountains(packer):
    m = Map(packer)
    bridge = range(14, 20)
    m.ground('g_mt', [c for c in range(W) if c not in bridge])
    for c in bridge:
        m.put('Main', GROUND_ROW, c, packer.tile('cs_plank'))
    m.block('Back', 'mt_post_l', 12, 13)
    m.block('Back', 'mt_post_r', 12, 20)

    m.block('Back', 'mt_sign', 12, 1)
    m.block('Back', 'mt_edelweiss', 12, 3)
    m.block('Back', 'mt_heather', 12, 5)
    m.block('Main', 'mt_spikes', 12, 8)
    m.block('Back', 'mt_sapling', 12, 10)
    m.block('Back', 'mt_drybush', 12, 21)

    # a rock pass: 32 px steps up to the snowy top and down again, climbable both ways
    for c in (22, 23, 28, 29):
        m.put('Main', 11, c, packer.tile('mt_rock_grass'))
        m.put('Main', 12, c, packer.tile('mt_rock'))
    for c in range(24, 28):
        m.put('Main', 9, c, packer.tile('mt_rock_snow'))
        for r in (10, 11, 12):
            m.put('Main', r, c, packer.tile('mt_rock'))
    m.block('Back', 'mt_goat', 10, 22)
    m.block('Back', 'mt_flags', 8, 24)
    m.block('Back', 'mt_bell', 8, 27)

    m.block('Back', 'mt_snow', 12, 30)
    m.block('Main', 'mt_icespikes', 12, 33)
    m.block('Back', 'mt_cairn', 12, 35)
    m.block('Back', 'mt_tent', 12, 36)
    m.block('Back', 'mt_firepit', 12, 39)

    m.coin(12, 4)
    m.coin(10, 8)
    m.coin(12, 15)
    m.coin(12, 18)
    m.coin(10, 22)
    m.coin(8, 25)
    m.coin(8, 26)
    m.coin(6, 26)
    m.coin(10, 29)
    m.coin(10, 33)
    return m, m.to_json('mountains_bg.png', (4, STAND), '#6fa8e0', props=[('title', 'СНЕЖНЫЙ ПЕРЕВАЛ'), ('ambient', 'snow')])


def castle(packer, gate):
    m = Map(packer)
    moat = (9, 10)
    m.ground('g_cs', [c for c in range(W) if c not in moat])
    m.water('cs_moat', moat)

    facade_col = 16
    m.block('Back', 'cs_facade', 12, facade_col)
    gate_x = round(facade_col * 16 + gate / S)
    m.door(gate_x - 20, GROUND_ROW * 16 - 48, 40, 48, 4, (56, STAND))
    m.block('Back', 'torch', 11, (gate_x - 40) // 16)
    m.block('Back', 'torch', 11, (gate_x + 28) // 16)

    m.block('Back', 'cs_flag', 12, 0)
    m.platform('cs_ledge', 10, 2, 4)
    m.platform('cs_ledge', 8, 6, 7)
    m.block('Back', 'cs_barrel', 12, 6)
    m.block('Back', 'cs_crate', 12, 12)
    m.block('Back', 'cs_sack', 12, 14)
    m.block('Main', 'cs_spikes', 12, 36)
    m.block('Back', 'cs_gargoyle', 12, 38)

    m.coin(9, 3)
    m.coin(9, 4)
    m.coin(7, 6)
    m.coin(7, 7)
    m.coin(5, 7)
    m.coin(10, 9)
    m.coin(12, 13)
    m.coin(12, 34)
    m.coin(10, 36)
    level = m.to_json('castle_bg.png', (4, STAND), '#3b2a5a', props=[('title', 'ЗАМОК'), ('ambient', 'petals'), ('exitRight', False)])
    return m, level, gate_x


def hall(packer, gate_x):
    m = Map(packer)
    m.ground('g_cs', range(W))

    m.block('Back', 'cs_door', 12, 1)
    m.door(16, GROUND_ROW * 16 - 48, 32, 48, 3, (gate_x - 12, STAND))
    m.block('Back', 'torch', 10, 4)
    m.hang('Back', 'cs_banner_red', 1, 7)
    m.block('Back', 'cs_armor', 12, 5)
    m.platform('cs_ledge', 10, 8, 10)
    m.platform('cs_ledge', 8, 12, 14)
    m.platform('cs_ledge', 6, 16, 18)
    m.block('Back', 'cs_chest', 5, 18)
    m.hang('Back', 'cs_chandelier', 0, 20)
    m.block('Back', 'torch', 10, 20)
    m.block('Main', 'cs_spikes', 12, 22)
    m.block('Main', 'cs_spikes', 12, 23)
    m.block('Back', 'cs_bookshelf', 12, 25)
    m.block('Back', 'cs_table', 12, 28)
    m.block('Back', 'cs_candle', 11, 28)
    m.hang('Back', 'cs_banner_blue', 1, 31)
    m.block('Back', 'torch', 10, 30)
    m.block('Back', 'cs_cage', 12, 31)
    m.block('Back', 'cs_throne', 12, 34)
    m.block('Back', 'cs_lever', 12, 37)
    m.hang('Back', 'cs_ivy', 0, 38)

    m.coin(12, 6)
    m.coin(9, 9)
    m.coin(7, 13)
    m.coin(5, 16)
    m.coin(5, 17)
    m.coin(10, 22)
    m.coin(10, 23)
    m.coin(12, 27)
    m.coin(12, 33)
    level = m.to_json('hall_bg.png', (56, STAND), '#151018', props=[('title', 'ТРОННЫЙ ЗАЛ'), ('ambient', 'dust'), ('exitLeft', False), ('exitRight', False)])
    return m, level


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
    coin = fx.crop((0, FX, FX, 2 * FX))
    for r, c in m.coins:
        img.alpha_composite(coin, (c * T, r * T))
    img.alpha_composite(hero.crop((0, 0, FRAME_W, FRAME_H)), ((4 - 4) * S, (STAND - 2) * S))
    draw('Front')
    from PIL import ImageDraw
    d = ImageDraw.Draw(img)
    for x, y, w, h, *_ in m.doors:
        d.rectangle((x * S, y * S, (x + w) * S - 1, (y + h) * S - 1), outline=(255, 255, 0, 255), width=2)
    img.save(path)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    PREVIEW.mkdir(exist_ok=True)

    hero = build_hero()
    hero.save(OUT / 'hero.png')
    fx, fx_cells = build_fx()
    fx.save(OUT / 'fx.png')

    packer, oak, gate = build_tileset(fx_cells)
    tiles = packer.image()
    tiles.save(OUT / 'tiles.png')
    json.dump(packer.tileset_json(tiles.height // T), open(OUT / 'tiles.json', 'w', encoding='utf-8'), indent=1)

    backdrops = {
        'meadow': build_backdrop('forest_bg_raw.jpg', 0.8),
        'darkforest': build_backdrop('bg_darkforest_raw.jpg', 0.6),
        'mountains': build_backdrop('bg_mountains_raw.jpg', 0.5),
        'castle': build_backdrop('bg_castle_raw.jpg', 0.5),
        'hall': build_backdrop('bg_hall_raw.jpg', 0.4),
    }
    m_castle, l_castle, gate_x = castle(packer, gate)
    screens = {
        'meadow': meadow(packer, oak),
        'darkforest': darkforest(packer),
        'mountains': mountains(packer),
        'castle': (m_castle, l_castle),
        'hall': hall(packer, gate_x),
    }
    for name, (m, level) in screens.items():
        backdrops[name].save(OUT / f'{name}_bg.png')
        json.dump(level, open(OUT / f'{name}.json', 'w', encoding='utf-8'))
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
    main()
