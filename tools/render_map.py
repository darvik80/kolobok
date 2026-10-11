"""Renders a Tiled map to PNG the same way the game does (useful to review generated maps).

    python tools/render_map.py assets/village.json out.png [--collisions]
"""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets'
KEY = (0x51, 0xa2, 0xf3)
TW = TH = 16

_cache = {}


def _load_tiles():
    if 'tiles' in _cache:
        return _cache['tiles'], _cache['ts']
    img = Image.open(ASSETS / 'images/tiles.png').convert('RGBA')
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            if px[x, y][:3] == KEY:
                px[x, y] = (0, 0, 0, 0)
    ts = json.load(open(ASSETS / 'dizzy_tiles.json', encoding='utf-8'))
    _cache['tiles'], _cache['ts'] = img, ts
    return img, ts


def _sprite(path, index, w=25, h=22):
    img = Image.open(path).convert('RGBA')
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            if px[x, y][:3] == KEY:
                px[x, y] = (0, 0, 0, 0)
    return img.crop((index * w, 0, index * w + w, h))


def tile_img(tid):
    tiles, ts = _load_tiles()
    cols, m, s = ts['columns'], ts['margin'], ts['spacing']
    x, y = m + (tid % cols) * (TW + s), m + (tid // cols) * (TH + s)
    return tiles.crop((x, y, x + TW, y + TH))


def render(path, out, collisions=False, scale=2):
    m = json.load(open(path, encoding='utf-8'))
    _, ts = _load_tiles()
    props = {t['id']: t for t in ts['tiles']}
    w, h = m['width'], m['height']
    bg = m.get('backgroundcolor', '#51a2f3').lstrip('#')[-6:]
    img = Image.new('RGBA', (w * TW, h * TH), tuple(int(bg[i:i + 2], 16) for i in (0, 2, 4)) + (255,))
    overlay = Image.new('RGBA', img.size, (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay)
    for layer in m['layers']:
        if layer['type'] == 'tilelayer':
            for i, gid in enumerate(layer['data']):
                if not gid:
                    continue
                x, y = (i % w) * TW, (i // w) * TH
                t = tile_img(gid - 1)
                img.paste(t, (x, y), t)
                p = props.get(gid - 1)
                if collisions and layer['name'] == 'Main' and p and 'objectgroup' in p:
                    o = p['objectgroup']['objects'][0]
                    flags = {q['name'] for q in p.get('properties', []) if q.get('value')}
                    color = (255, 0, 0, 110) if 'damage' in flags else (255, 255, 255, 120) if 'cloud' in flags \
                        else (0, 255, 0, 90)
                    od.rectangle((x + o['x'], y + o['y'], x + o['x'] + o['width'] - 1,
                                  y + o['y'] + o['height'] - 1), fill=color)
        elif layer['name'] == 'Family':
            for o in layer['objects']:
                sprite = next(q['value'] for q in o['properties'] if q['name'] == 'sprite')
                s = _sprite(ASSETS / 'images/family.png', sprite * 2)
                img.paste(s, (int(o['x']), int(o['y'])), s)
        elif layer['name'] == 'Hero':
            for o in layer['objects']:
                s = _sprite(ASSETS / 'images/dizzy.png', 0)
                img.paste(s, (int(o['x']), int(o['y'])), s)
    img = Image.alpha_composite(img, overlay)
    img = img.resize((w * TW * scale, h * TH * scale), Image.NEAREST)
    if collisions:
        d = ImageDraw.Draw(img)
        for c in range(0, w, 5):
            d.text((c * TW * scale + 2, 2), str(c), fill=(255, 255, 0))
        for r in range(h):
            d.text((2, r * TH * scale + 2), str(r), fill=(255, 255, 0))
    img.convert('RGB').save(out)


if __name__ == '__main__':
    render(Path(sys.argv[1]), Path(sys.argv[2]), collisions='--collisions' in sys.argv)
