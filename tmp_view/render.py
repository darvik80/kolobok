import json, sys
from PIL import Image, ImageDraw, ImageFont

ASSETS = 'assets/'
tiles = Image.open(ASSETS + 'images/tiles.png').convert('RGBA')
ts = json.load(open(ASSETS + 'dizzy_tiles.json'))
COLS, TW, TH, M, S = ts['columns'], 16, 16, 1, 2
ROWS = (tiles.height - M) // (TH + S)
KEY = (0x51, 0xa2, 0xf3)
_px = tiles.load()
for _y in range(tiles.height):
    for _x in range(tiles.width):
        if _px[_x, _y][:3] == KEY:
            _px[_x, _y] = (0, 0, 0, 0)


def tile_img(tid):
    c, r = tid % COLS, tid // COLS
    x, y = M + c * (TW + S), M + r * (TH + S)
    return tiles.crop((x, y, x + TW, y + TH))


def atlas(row_from, row_to, scale=3, out='tmp_view/atlas.png'):
    cell = TW * scale + 2
    img = Image.new('RGB', (COLS * cell + 30, (row_to - row_from) * (cell + 10) + 10), (40, 40, 40))
    d = ImageDraw.Draw(img)
    for r in range(row_from, row_to):
        for c in range(COLS):
            tid = r * COLS + c
            t = tile_img(tid).resize((TW * scale, TH * scale), Image.NEAREST)
            px, py = 30 + c * cell, (r - row_from) * (cell + 10)
            img.paste(t, (px, py))
            d.text((px, py + TH * scale), str(tid), fill=(255, 255, 0))
        d.text((0, (r - row_from) * (cell + 10) + 10), str(r), fill=(255, 255, 255))
    img.save(out)


def chunk(row_from, row_to, col_from, col_to, out, scale=3):
    cell = TW * scale + 4
    img = Image.new('RGB', ((col_to - col_from) * cell + 4, (row_to - row_from) * (cell + 12)), (255, 0, 255))
    d = ImageDraw.Draw(img)
    for r in range(row_from, row_to):
        for c in range(col_from, col_to):
            tid = r * COLS + c
            t = tile_img(tid).resize((TW * scale, TH * scale), Image.NEAREST)
            px, py = (c - col_from) * cell + 2, (r - row_from) * (cell + 12)
            img.paste(t, (px, py), t)
            d.rectangle((px, py + TH * scale, px + cell - 4, py + TH * scale + 11), fill=(0, 0, 0))
            d.text((px + 2, py + TH * scale), str(tid), fill=(255, 255, 0))
    img.save(out)


def render_map(path, out, scale=2):
    m = json.load(open(path))
    w, h = m['width'], m['height']
    img = Image.new('RGB', (w * TW, h * TH), KEY)
    for layer in m['layers']:
        if layer['type'] != 'tilelayer':
            continue
        for i, gid in enumerate(layer['data']):
            if gid:
                t = tile_img(gid - 1)
                img.paste(t, ((i % w) * TW, (i // w) * TH), t)
    img = img.resize((w * TW * scale, h * TH * scale), Image.NEAREST)
    img.save(out)


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'atlas':
        atlas(int(sys.argv[2]), int(sys.argv[3]), out=sys.argv[4])
    elif cmd == 'raw':
        r0, r1, c0, c1, sc = map(int, sys.argv[2:7])
        out = sys.argv[7]
        img = Image.new('RGB', ((c1 - c0) * TW * sc + 40, (r1 - r0) * TH * sc + 20), (255, 0, 255))
        d = ImageDraw.Draw(img)
        for r in range(r0, r1):
            d.text((2, 20 + (r - r0) * TH * sc + 4), str(r * COLS + c0), fill=(0, 0, 0))
            for c in range(c0, c1):
                t = tile_img(r * COLS + c).resize((TW * sc, TH * sc), Image.NEAREST)
                img.paste(t, (40 + (c - c0) * TW * sc, 20 + (r - r0) * TH * sc), t)
        for c in range(c0, c1):
            d.text((40 + (c - c0) * TW * sc + 2, 4), str(c), fill=(0, 0, 0))
        img.save(out)
    elif cmd == 'chunks':
        for r in range(0, ROWS, 8):
            for c in (0, 22):
                chunk(r, min(r + 8, ROWS), c, c + 22, f'tmp_view/c_{r:02d}_{c:02d}.png')
    elif cmd == 'map':
        render_map(sys.argv[2], sys.argv[3])
