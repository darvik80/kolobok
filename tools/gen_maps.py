"""Builds the Dizzy world maps (Tiled JSON) from tile prefabs.

    python tools/gen_maps.py            # writes assets/*.json and patches tile collisions
    python tools/gen_maps.py --preview  # also renders tmp_view/<map>.png previews

Every map is 40x15 tiles (640x240 px). Layers:
    Back   - decoration, drawn first, no collision
    Main   - drawn over Back, the only layer used for collision
    Family - object layer with NPCs (Dizzy's family)
    Hero   - object layer with the player spawn point
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets'

W, H = 40, 15
TILE = 16
E = -1  # empty cell in prefabs: keeps whatever is under it

# Collision rectangles (x, y, w, h) added to tiles that have none in the tileset.
SOLID = (0, 0, 16, 16)
EXTRA_COLLISIONS = {
    # castle masonry used as floors / walls
    **{t: SOLID for t in (528, 529, 543, 548, 549, 572, 573, 587, 588, 606, 607, 631, 632, 690, 691,
                          558, 559, 563, 564, 515, 516, 517, 518, 531, 532, 612, 613, 614,
                          635, 636, 637, 651, 652, 484, 485, 486, 487, 660, 704, 706, 707, 750, 751)},
    # dolmen slabs in the forest
    **{t: (0, 2, 16, 14) for t in (51, 52, 53, 54, 128, 129, 130, 131)},
    # golden balcony
    **{t: (0, 0, 16, 6) for t in (656, 657, 658)},
}
# Tiles that kill Dizzy (water and spikes in the castle).
EXTRA_DAMAGE = {
    692: (0, 8, 16, 8), 693: (0, 8, 16, 8), 694: (0, 8, 16, 8), 695: (0, 8, 16, 8),
    734: (0, 6, 16, 10),
    739: (2, 4, 12, 12),
}
# Decorative animations: wall torch flame.
EXTRA_ANIMATIONS = {1524: [1524, 1525, 1526, 1527]}


def load_map1():
    m = json.load(open(ASSETS / 'dizzy_map.json', encoding='utf-8'))
    d = m['layers'][0]['data']
    return [[d[r * m['width'] + c] - 1 for c in range(m['width'])] for r in range(m['height'])]


MAP1 = load_map1()


def block(r0, r1, c0, c1, src=MAP1):
    return [[src[r][c] for c in range(c0, c1 + 1)] for r in range(r0, r1 + 1)]


class Map:
    def __init__(self, name, background):
        self.name = name
        self.background = background
        self.back = [[E] * W for _ in range(H)]
        self.main = [[E] * W for _ in range(H)]
        self.family = []
        self.hero = None

    def layer(self, name):
        return self.back if name == 'back' else self.main

    def put(self, r, c, t, layer='main'):
        if 0 <= r < H and 0 <= c < W and t != E:
            self.layer(layer)[r][c] = t

    def stamp(self, r, c, rows, layer='main'):
        for dr, row in enumerate(rows):
            for dc, t in enumerate(row):
                self.put(r + dr, c + dc, t, layer)

    def row(self, r, c, tiles, layer='main'):
        self.stamp(r, c, [tiles], layer)

    def clear(self, r0, r1, c0, c1, layer='main'):
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                if 0 <= r < H and 0 <= c < W:
                    self.layer(layer)[r][c] = E

    def fill(self, r0, r1, c0, c1, tiles, layer='main'):
        """Fills a rectangle cycling through `tiles` (list of rows or a flat list)."""
        if not isinstance(tiles[0], list):
            tiles = [tiles]
        for r in range(r0, r1 + 1):
            pattern = tiles[(r - r0) % len(tiles)]
            for c in range(c0, c1 + 1):
                self.put(r, c, pattern[(c - c0) % len(pattern)], layer)

    def npc(self, name, sprite, col, feet_y, text, flip=False):
        self.family.append({'name': name, 'sprite': sprite, 'x': int(col * TILE), 'y': int(feet_y - 22),
                            'text': text})

    def to_json(self):
        def data(grid):
            return [t + 1 if t != E else 0 for row in grid for t in row]

        objects = []
        next_id = 1
        for n in self.family:
            objects.append({
                'id': next_id, 'name': n['name'], 'type': 'npc', 'x': n['x'], 'y': n['y'],
                'width': 25, 'height': 22, 'rotation': 0, 'visible': True,
                'properties': [
                    {'name': 'sprite', 'type': 'int', 'value': n['sprite']},
                    {'name': 'text', 'type': 'string', 'value': n['text']},
                ],
            })
            next_id += 1
        layers = [
            {'id': 1, 'name': 'Back', 'type': 'tilelayer', 'width': W, 'height': H, 'x': 0, 'y': 0,
             'opacity': 1, 'visible': True, 'data': data(self.back)},
            {'id': 2, 'name': 'Main', 'type': 'tilelayer', 'width': W, 'height': H, 'x': 0, 'y': 0,
             'opacity': 1, 'visible': True, 'data': data(self.main)},
            {'id': 3, 'name': 'Family', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
             'opacity': 1, 'visible': True, 'objects': objects},
        ]
        hero_objects = []
        if self.hero:
            hero_objects.append({'id': next_id, 'name': 'Hero', 'type': 'spawn', 'x': self.hero[0],
                                 'y': self.hero[1], 'width': 25, 'height': 22, 'rotation': 0,
                                 'visible': True})
            next_id += 1
        layers.append({'id': 4, 'name': 'Hero', 'type': 'objectgroup', 'draworder': 'topdown', 'x': 0, 'y': 0,
                       'opacity': 1, 'visible': True, 'objects': hero_objects})
        return {
            'backgroundcolor': self.background, 'compressionlevel': -1, 'width': W, 'height': H,
            'infinite': False, 'layers': layers, 'nextlayerid': 5, 'nextobjectid': next_id,
            'orientation': 'orthogonal', 'renderorder': 'right-down', 'tiledversion': '1.7.2',
            'tileheight': TILE, 'tilewidth': TILE, 'type': 'map', 'version': '1.6',
            'tilesets': [{'firstgid': 1, 'source': 'dizzy_tiles.json'}],
        }


# ---------------------------------------------------------------- prefabs (palette 1, daylight)

MOUNTAINS = [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]
GRASS_FLAT = [34, 35, 36, 37, 38, 39, 40, 41, 42]          # full-height collision
GRASS_BUMPY = [16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 32, 33]
CLOUD_SMALL = [[93, 94, 95, E], [108, 143, 110, 111]]       # decor top + cloud platform
CLOUD_LONG = [[E, 93, 94, 94, 95], [108, 109, 110, 110, 111]]
TORCH_L = [[739], [1023]]                                  # flame (damage) on a bracket
TORCH_R = [[739], [1540]]
BUSH = [[264, 265, 266, 267]]
BUSH_SMALL = [[268, 269, 270, 271]]
WATER = [241, 15, 243]                                     # animated, kills

TREEHOUSE = [                                               # house around a 340/341 trunk at cols 2..3
    [176, 177, 178, 179, 180],
    [181, 182, 183, 184, 185],
    [251, 252, 253, 254, 255],
    [356, 356, 304, 305, 356],
]
TRUNK = [340, 341]
TREE_ROOTS = [309, 310, 311, 312]                           # under a TRUNK, cols -1..2

BRIDGE_RAIL = lambda n: [1249] + [1250] * (n - 2) + [1251]
BRIDGE_LOGS = lambda n: [240] + [242] * (n - 2) + [1270]

GOLD_TREE = block(0, 14, 30, 39)                            # golden tree with a house and a ring platform


def stairs_down(m, r, c, steps):
    """Rope stairs going down to the right; (r + 1, c) is level with a platform top, 8 px lower per column."""
    m.put(r, c, 1252)
    m.row(r + 1, c, [1268, 1253, 1254])
    for i in range(steps):
        rr, cc = r + 2 + i, c + 1 + 2 * i
        m.row(rr, cc, [1269, 242])
        if i < steps - 1:
            m.row(rr, cc + 2, [1421, 230])


def stairs_up(m, r, c, steps):
    """Rope stairs going up to the right starting at row r, 8 px higher per column."""
    for i in range(steps):
        rr, cc = r - i, c + 2 * i
        m.row(rr, cc, [240, 1273])
        m.row(rr - 1, cc, [1256, 1257])


def ground(m, c0=0, c1=W - 1, pattern=GRASS_FLAT, row=14):
    m.fill(row, row, c0, c1, pattern)


def mountains(m, c0=0, c1=W - 1, row=13):
    m.fill(row, row, c0, c1, MOUNTAINS, 'back')


def trunk(m, col, r0, r1, layer='main'):
    for r in range(r0, r1 + 1):
        m.row(r, col, TRUNK, layer)


# ---------------------------------------------------------------- village

def build_village():
    m = Map('village', '#51a2f3')
    mountains(m)
    ground(m)
    m.row(14, 9, [22, 23, 24, 25])                         # small dips and rises on the path
    m.row(14, 32, [33, 34, 35, 43])

    m.stamp(1, 7, [[93, 94, 95]], 'back')
    m.stamp(0, 22, [[93, 94, 94, 95]], 'back')

    # --- Grand Dizzy's house on the left tree (porch at row 10)
    trunk(m, 2, 0, 12, 'back')
    m.row(13, 1, TREE_ROOTS, 'back')
    m.stamp(7, 0, TREEHOUSE)
    m.put(10, 5, 356)
    stairs_down(m, 9, 5, 3)
    m.stamp(1, 1, TORCH_L)
    m.stamp(1, 4, TORCH_R)
    m.stamp(0, 3, [[297, 298, 299]], 'back')

    # --- rope bridge to the middle tree, where Dozy sleeps
    m.row(7, 6, BRIDGE_RAIL(7))
    m.row(8, 6, BRIDGE_LOGS(7))
    trunk(m, 15, 0, 12, 'back')
    m.row(13, 14, TREE_ROOTS, 'back')
    m.row(8, 13, [356, 356, 304, 305, 356, 356])
    m.stamp(0, 14, [[297, 298, 299]], 'back')
    m.stamp(1, 14, TORCH_L)

    # --- stairs from the middle tree up to Daisy's golden tree
    stairs_up(m, 7, 19, 3)
    m.row(4, 25, [1249, 1250, 1250, 1250, 1251])
    m.row(5, 25, [356] * 5)
    m.stamp(0, 30, GOLD_TREE)
    m.clear(8, 9, 30, 33)
    m.clear(6, 7, 33, 33)
    m.row(14, 38, [41, 42])

    # --- ground floor: pond, Denzil's cottage, meadow
    m.row(14, 18, [241, 243])
    m.stamp(11, 20, TREEHOUSE[:3])
    m.row(13, 12, [89, 74, 75], 'back')
    m.row(13, 25, [91, 89], 'back')
    m.row(13, 9, [3, 4], 'back')
    stairs_up(m, 13, 25, 3)                                 # towards the ring platform of the golden tree

    # --- family
    ground_y = 14 * TILE
    m.npc('ДЕДУШКА ДИЗЗИ', 0, 13.2, ground_y, 'ДОБРОЕ УТРО, ВНУЧЕК!|ГОВОРЯТ, В ЗАМКЕ ЗА ЛЕСОМ|ЗАВЁЛСЯ ЗЛОЙ КОЛДУН.')
    m.npc('ДОРА', 5, 3.2, 10 * TILE, 'ПРИВЕТ, ДИЗЗИ!|СПУСКАЙСЯ ПО ЛЕСЕНКЕ,|ДЕДУШКА ТЕБЯ ЖДЁТ.')
    m.npc('ДОЗИ', 4, 9.2, 8 * TILE + 8, 'ХРРР... ЗЗЗ...|НЕ БУДИ МЕНЯ,|Я ДОСМОТРЮ СОН.')
    m.npc('ДИЛАН', 3, 20.3, ground_y, 'МИР, БРАТ!|НЕ ПРЫГАЙ В ПРУД,|ВОДА ТУТ ОПАСНАЯ.')
    m.npc('ДЕНЗИЛ', 2, 23.4, ground_y, 'ЙО, ДИЗЗИ!|ЗАЦЕНИ МОЙ ДОМ.|ЭТО КРУТО!')
    m.npc('ДЕЙЗИ', 1, 31.2, 5 * TILE, 'ДИЗЗИ, ТЫ ПРИШЁЛ!|БУДЬ ОСТОРОЖЕН В ЛЕСУ|И ВОЗВРАЩАЙСЯ СКОРЕЕ!')
    m.hero = (6, 10 * TILE - 22)
    return m


# ---------------------------------------------------------------- forest

def build_forest():
    m = Map('forest', '#51a2f3')
    mountains(m)
    ground(m)
    m.row(14, 3, [16, 17, 18, 19, 20, 21])
    m.row(14, 28, [24, 25, 26, 27])

    # giant trunks behind Dizzy
    for col in (1, 9, 27, 36):
        trunk(m, col, 0, 12, 'back')
        m.row(13, col - 1, TREE_ROOTS, 'back')
        m.stamp(0, col - 1, [[297, 298, 299]], 'back')
    m.stamp(2, 11, [[1406, 1407]], 'back')
    m.stamp(4, 29, [[1406, 1407]], 'back')
    m.fill(0, 0, 3, 7, [137, 138, 139, 140, 141], 'back')
    m.fill(0, 0, 29, 34, [137, 138, 139, 140, 141], 'back')
    m.stamp(1, 15, [[93, 94, 95]], 'back')
    m.stamp(2, 22, [[93, 94, 94, 95]], 'back')

    # undergrowth
    m.stamp(12, 4, BUSH, 'back')
    m.stamp(12, 23, BUSH_SMALL, 'back')
    m.stamp(12, 31, BUSH, 'back')
    m.row(13, 6, [89, 91], 'back')
    m.row(13, 16, [72, 73, 74, 75], 'back')
    m.row(13, 30, [90, 89], 'back')
    m.row(13, 39, [91], 'back')

    # dolmen: a stone slab on two standing stones
    m.row(12, 12, [51, 52, 53, 54])
    m.row(13, 12, [96, E, E, 99], 'back')

    # treetop path: log ring on the trunk, rope bridge, clouds
    m.row(10, 8, [356, 304, 305, 356])
    m.row(7, 12, BRIDGE_RAIL(7))
    m.row(8, 12, BRIDGE_LOGS(7))
    m.stamp(6, 20, CLOUD_SMALL)
    m.row(7, 26, [356, 304, 305, 356])
    m.stamp(4, 31, CLOUD_SMALL)

    # creek and campfire: both deadly, jump over them
    m.row(14, 20, [241, 243])
    m.put(13, 33, 739)
    m.put(14, 33, 37)
    return m


# ---------------------------------------------------------------- castle

def build_castle():
    m = Map('castle', '#2071f3')
    # outside: meadow, moat with a broken drawbridge
    ground(m, 0, 7)
    m.stamp(12, 1, BUSH, 'back')
    m.row(13, 5, [89, 91], 'back')
    m.row(14, 8, [692, 693, 694])
    m.row(13, 7, [240, 242])

    light = [[684, 707], [707, 684]]
    dark = [[528, 529], [543, 528]]

    # gate tower (cols 11-12) with the raised portcullis
    m.fill(2, 10, 11, 12, light)
    m.row(1, 11, [483, 483])
    m.row(0, 11, [470, 470], 'back')
    m.row(11, 11, [576, 576], 'back')
    m.fill(12, 13, 11, 12, dark, 'back')
    m.row(14, 11, [572, 573])

    # hall: dark back wall under the battlements
    m.fill(3, 13, 13, 37, dark, 'back')
    m.fill(2, 2, 13, 37, [482, 483], 'back')
    m.fill(14, 14, 13, 37, [572, 573])

    # windows, coats of arms and torches
    for c in (15, 23, 31):
        m.row(4, c, [533, 534], 'back')
    m.row(11, 16, [648, 649], 'back')
    m.row(11, 29, [648, 649], 'back')
    m.row(8, 16, [581, 582], 'back')
    m.row(8, 22, [583, 584], 'back')
    m.row(4, 27, [585, 586], 'back')
    for r, c in ((3, 20), (3, 28), (11, 14), (11, 26), (7, 35)):
        m.stamp(r, c, [[1524], [1023]])

    # floors: ground -> step -> first floor (gold) -> step -> second floor (stone)
    m.row(12, 19, [558, 559])
    m.fill(10, 10, 13, 17, [635, 636])
    m.fill(10, 10, 22, 30, [635, 636])
    m.row(8, 13, [558, 559])
    m.fill(6, 6, 17, 22, [563, 564])
    m.row(8, 31, [558, 559])
    m.fill(6, 6, 33, 37, [563, 564])

    # hazards: fireplace on the first floor and fire pit in the hall
    m.put(9, 25, 739)
    m.put(14, 34, 739)
    m.put(14, 34, 528, 'back')

    # right tower (cols 38-39): solid, with a door at the bottom
    m.fill(1, 13, 38, 39, light)
    m.row(0, 38, [483, 483])
    m.clear(12, 13, 38, 39)
    m.stamp(12, 38, [[682, 683], [688, 689]], 'back')
    m.row(14, 38, [572, 573])
    return m




# ---------------------------------------------------------------- output

def patch_tileset():
    path = ASSETS / 'dizzy_tiles.json'
    ts = json.load(open(path, encoding='utf-8'))
    tiles = {t['id']: t for t in ts['tiles']}
    changed = False

    def add(tid, rect, damage):
        nonlocal changed
        if tid in tiles and 'objectgroup' in tiles[tid] and not damage:
            return
        if damage and any(p.get('name') == 'damage' for p in tiles.get(tid, {}).get('properties', [])):
            return
        x, y, w, h = rect
        t = tiles.setdefault(tid, {'id': tid})
        t['objectgroup'] = {
            'draworder': 'index', 'name': '', 'opacity': 1, 'type': 'objectgroup', 'visible': True,
            'x': 0, 'y': 0,
            'objects': [{'height': h, 'id': 1, 'name': '', 'rotation': 0, 'type': '', 'visible': True,
                         'width': w, 'x': x, 'y': y}],
        }
        if damage:
            t['properties'] = [{'name': 'damage', 'type': 'bool', 'value': True}]
        changed = True

    for tid, rect in EXTRA_COLLISIONS.items():
        add(tid, rect, False)
    for tid, rect in EXTRA_DAMAGE.items():
        add(tid, rect, True)
    for tid, frames in EXTRA_ANIMATIONS.items():
        t = tiles.setdefault(tid, {'id': tid})
        if 'animation' not in t:
            t['animation'] = [{'duration': 120, 'tileid': f} for f in frames]
            changed = True
    if changed:
        ts['tiles'] = [tiles[k] for k in sorted(tiles)]
        with open(path, 'w', encoding='utf-8') as f:
            json.dump(ts, f, ensure_ascii=False, indent=1)
        print('patched', path)


def main():
    patch_tileset()
    maps = [build_village(), build_forest(), build_castle()]
    for m in maps:
        out = ASSETS / f'{m.name}.json'
        with open(out, 'w', encoding='utf-8') as f:
            json.dump(m.to_json(), f, ensure_ascii=False)
        print('written', out)
    world = {'maps': [{'fileName': f'{m.name}.json', 'x': i * W * TILE, 'y': 0, 'width': W * TILE,
                       'height': H * TILE} for i, m in enumerate(maps)],
             'onlyShowAdjacentMaps': False, 'type': 'world'}
    with open(ASSETS / 'dizzy_world.world', 'w', encoding='utf-8') as f:
        json.dump(world, f, indent=4)
    if '--preview' in sys.argv:
        import render_map
        for m in maps:
            render_map.render(ASSETS / f'{m.name}.json', ROOT / 'tmp_view' / f'{m.name}.png',
                              collisions='--collisions' in sys.argv)


if __name__ == '__main__':
    main()
