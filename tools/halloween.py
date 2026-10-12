"""The Halloween region (Navya night): a pumpkin field, a graveyard and a haunted swamp.

    pumpkins <-> pogost <-> boloto, one after another in ScreenManager; the gate on the pumpkin field
    is a door to and from the dark forest.

Props are painted four to a picture (art/hd_src/hw_*.jpg, magenta background), the dead trees two to one,
the backdrops are single 16:9 paintings (art/hd_src/hw_bg_<screen>.jpg).
"""
from PIL import Image

import build_world as b

S, T = b.S, b.T

# picture -> the names of its quadrants, left to right, top to bottom
SHEETS = {
    'hw_a.jpg': ('hw_jack', 'hw_pumpkins', 'hw_pumpkin', 'hw_scarecrow'),
    'hw_b.jpg': ('hw_cross_roof', 'hw_cross', 'hw_tomb', 'hw_slab'),
    'hw_c.jpg': ('hw_gate', 'hw_fence', 'hw_candles', 'hw_web'),
    'hw_d.jpg': ('hw_chapel', 'hw_haystack', 'hw_stump', 'hw_lamppost'),
}

# height in world pixels of every prop
HEIGHTS = {
    'hw_jack': 16, 'hw_pumpkins': 21, 'hw_pumpkin': 13, 'hw_scarecrow': 44,
    'hw_cross_roof': 42, 'hw_cross': 37, 'hw_tomb': 20, 'hw_slab': 26,
    'hw_gate': 44, 'hw_fence': 16, 'hw_candles': 14, 'hw_web': 30,
    'hw_chapel': 84, 'hw_haystack': 30, 'hw_stump': 18, 'hw_lamppost': 40,
}

GROUND = b.GROUND_ROW * 16
STAND = GROUND - 22
GATE_COL = 1            # where the gate stands on the pumpkin field
FOREST_GATE_COL = 6     # and in the dark forest


def night(img, k=(0.62, 0.6, 0.82)):
    """The picture as seen by moonlight: darker and bluer."""
    r, g, bl, a = img.split()
    r, g, bl = (c.point(lambda v, f=f: round(v * f)) for c, f in zip((r, g, bl), k))
    return Image.merge('RGBA', (r, g, bl, a))


def is_glow(c):
    """The candle light in a window."""
    r, g, bl, a = c
    return r > 200 and g > 130 and bl < 140


def props():
    out = {}
    for sheet, names in SHEETS.items():
        cells = b.grid_cells(b.key_out(Image.open(b.HD_SRC / sheet)), 2, 2)
        for i, name in enumerate(names):
            out[name] = cells[i // 2, i % 2]
    trees = b.grid_cells(b.key_out(Image.open(b.HD_SRC / 'hw_trees.jpg')), 1, 2)
    out['hw_deadoak'], out['hw_birch'] = trees[0, 0], trees[0, 1]
    return out


def add_tiles(packer):
    pics = props()

    def prop(name, align='bottom'):
        return b.on_tiles(b.fit_height(pics[name], b.px(HEIGHTS[name])), align=align)

    # the dark forest's ground by moonlight
    strip = b.strip_bands(b.key_out(b.raw('ground_strips_raw.jpg')))[0]
    ground = night(b.build_ground(strip))
    packer.add('g_hw_top', ground.crop((0, 0, ground.width, T)))
    packer.add('g_hw_body', ground.crop((0, T, ground.width, 3 * T)), collision=b.FULL, material='grass')

    # carved pumpkins, candles and lanterns: their painted fire flickers, the game adds a warm glow
    for name, color, radius in (('hw_jack', '#ff9028', 30), ('hw_pumpkins', '#ff9028', 28),
                                ('hw_candles', '#ffc060', 26), ('hw_lamppost', '#ffb040', 36)):
        block = prop(name)
        packer.add_anim(name, b.flame_frames(block), 90, blend=1)
        packer.light(name, block, color, radius)
    chapel = prop('hw_chapel')
    packer.add_anim('hw_chapel', b.window_frames(chapel, is_glow), 260, blend=1)
    packer.light('hw_chapel', chapel, '#ffb050', 24)

    b.add_sway(packer, 'hw_scarecrow', prop('hw_scarecrow'), duration=420)
    b.add_sway(packer, 'hw_web', prop('hw_web', align='top'), hang=True, duration=520)
    for name in ('hw_pumpkin', 'hw_cross_roof', 'hw_cross', 'hw_gate', 'hw_fence'):
        packer.add(name, prop(name))
    # stones, hay and the stump can be stood on
    packer.add('hw_tomb', prop('hw_tomb'), solid=True, material='stone')
    packer.add('hw_slab', prop('hw_slab'), solid=True, material='stone')
    packer.add('hw_haystack', prop('hw_haystack'), solid=True, material='grass')
    packer.add('hw_stump', prop('hw_stump'), solid=True, material='wood')
    for name in ('hw_deadoak', 'hw_birch'):
        packer.add(name, b.on_tiles(b.fit_height(pics[name], 10 * T), h=10))


def backdrop(screen, top_frac):
    """One 16:9 painting cut to the 8:3 screen; top_frac picks which part of its height is kept."""
    bg = Image.open(b.HD_SRC / f'hw_bg_{screen}.jpg').convert('RGB')
    h = round(bg.width * 3 / 8)
    top = round((bg.height - h) * top_frac)
    return bg.crop((0, top, bg.width, top + h)).resize((b.W * T, b.H * T), Image.LANCZOS)


def gate_x(packer, col):
    """World x of the middle of a gate placed at col."""
    return col * 16 + packer.blocks['hw_gate'][1] * 8


def forest_gate(m, packer):
    """The graveyard gate in the dark forest, a door to the pumpkin field."""
    m.block('Back', 'hw_gate', 12, FOREST_GATE_COL)
    x = gate_x(packer, FOREST_GATE_COL)
    m.door(x - 16, GROUND - 44, 32, 44, 'pumpkins', (gate_x(packer, GATE_COL) - 12, STAND))


# Platforms: their top is at row * 16 + 1 and a jump lifts the hero 39 px, so they climb 32 px a step:
# row 11 from the ground, then 9, then 7.

def pumpkins(packer, Map):
    m = Map(packer)
    m.ground('g_hw', range(b.W))

    m.block('Back', 'hw_gate', 12, GATE_COL)
    gx = gate_x(packer, GATE_COL)
    m.door(gx - 16, GROUND - 44, 32, 44, 'darkforest', (gate_x(packer, FOREST_GATE_COL) - 12, STAND))
    m.block('Back', 'hw_lamppost', 12, 5)
    m.block('Back', 'hw_fence', 12, 8)
    m.block('Back', 'hw_scarecrow', 12, 11)
    m.block('Back', 'hw_pumpkins', 12, 14)
    m.block('Back', 'hw_jack', 12, 17)
    m.block('Main', 'hw_haystack', 12, 20)
    m.block('Back', 'hw_pumpkin', 12, 24)
    m.block('Back', 'hw_fence', 12, 27)
    m.block('Back', 'hw_pumpkin', 12, 30)
    m.block('Back', 'hw_pumpkins', 12, 32)
    m.block('Main', 'hw_stump', 12, 35)
    m.block('Back', 'hw_jack', 12, 38)

    # old logs over the field and stones up to the moon
    m.block('Main', 'log', 11, 13)
    m.block('Main', 'log', 9, 16)
    m.platform('df_ledge', 11, 25, 26)
    m.platform('df_ledge', 9, 28, 29)
    m.platform('df_ledge', 7, 31, 32)
    m.platform('df_ledge', 10, 35, 36)

    m.coin(12, 9)
    m.coin(9, 13)
    m.coin(7, 16)
    m.coin(7, 17)
    m.coin(10, 21)
    m.coin(12, 24)
    m.coin(10, 25)
    m.coin(8, 28)
    m.coin(6, 31)
    m.coin(6, 32)
    m.coin(9, 36)
    m.coin(12, 38)

    m.critter('bat', 160, 520, 60)
    m.person('leshy', 104, 104, GROUND)
    # the pumpkin hops between the haystack and the stump
    m.person('tykva', 23 * 16 + 8, 35 * 16 - 8, GROUND)
    return m, m.to_json('pumpkins_bg.png', (gx - 12, STAND), '#2a1c3a',
                        props=[('title', 'ТЫКВЕННОЕ ПОЛЕ'), ('ambient', 'fireflies'), ('sound', 'breeze'),
                               ('exitLeft', False)])


def pogost(packer, Map):
    m = Map(packer)
    m.ground('g_hw', range(b.W))

    m.block('Back', 'hw_deadoak', 12, -2)
    m.block('Back', 'df_owl', 6, 3)
    m.hang('Back', 'hw_web', 0, 7)
    m.block('Back', 'hw_cross_roof', 12, 9)
    m.block('Main', 'hw_tomb', 12, 12)
    m.block('Back', 'hw_candles', 12, 14)
    m.block('Back', 'hw_cross', 12, 16)
    m.block('Main', 'hw_slab', 12, 18)
    m.block('Back', 'hw_cross_roof', 12, 21)
    m.block('Back', 'hw_fence', 12, 23)
    m.block('Main', 'hw_tomb', 12, 26)
    m.block('Back', 'hw_birch', 12, 28)
    m.block('Back', 'hw_jack', 12, 30)
    m.block('Back', 'hw_cross', 12, 32)
    m.block('Main', 'hw_slab', 12, 35)
    m.block('Back', 'hw_candles', 12, 37)
    m.block('Back', 'hw_cross_roof', 12, 38)

    # mossy stones over the graves, where the ghost flies
    m.platform('df_ledge', 11, 14, 15)
    m.platform('df_ledge', 9, 17, 19)
    m.platform('df_ledge', 7, 21, 22)
    m.platform('df_ledge', 9, 24, 25)
    m.platform('df_ledge', 11, 31, 32)

    m.coin(12, 5)
    m.coin(10, 12)
    m.coin(10, 14)
    m.coin(8, 17)
    m.coin(8, 18)
    m.coin(8, 19)
    m.coin(6, 21)
    m.coin(6, 22)
    m.coin(8, 25)
    m.coin(10, 32)
    m.coin(10, 35)
    m.coin(12, 39)

    m.critter('bat', 300, 620, 50)
    m.person('domovoy', 72, 72, GROUND)
    m.person('prizrak', 200, 470, 132)
    m.person('tykva', 28 * 16 + 8, 35 * 16 - 8, GROUND)
    return m, m.to_json('pogost_bg.png', (8, STAND), '#140f26',
                        props=[('title', 'НАВИЙ ПОГОСТ'), ('ambient', 'mist'), ('sound', 'wind')])


def boloto(packer, Map):
    m = Map(packer)
    swamp = range(13, 23)
    m.ground('g_hw', [c for c in range(b.W) if c not in swamp])
    m.water('df_swamp', swamp)

    m.block('Back', 'hw_birch', 12, -2)
    m.hang('Back', 'hw_web', 0, 4)
    m.block('Back', 'df_cattails', 12, 6)
    m.block('Back', 'df_bluecap', 12, 8)
    m.block('Back', 'hw_cross', 12, 10)
    m.block('Back', 'df_cattails', 12, 12)
    m.block('Back', 'df_cattails', 12, 23)
    m.block('Main', 'hw_stump', 12, 26)
    m.block('Back', 'hw_lamppost', 12, 28)
    m.block('Back', 'hw_chapel', 12, 31)
    m.block('Back', 'hw_candles', 12, 37)
    m.block('Back', 'df_shrooms', 12, 38)

    # two mossy hummocks over the swamp, a short hop apart (the ground ends at col 12, starts again at 23)
    m.platform('df_ledge', 12, 15, 16)
    m.platform('df_ledge', 12, 19, 20)

    m.coin(12, 4)
    m.coin(12, 9)
    m.coin(10, 13)
    m.coin(11, 15)
    m.coin(11, 16)
    m.coin(10, 17)
    m.coin(10, 18)
    m.coin(11, 19)
    m.coin(11, 20)
    m.coin(10, 22)
    m.coin(10, 26)
    m.coin(12, 36)
    # strength for the swamp crossing, before the hag
    m.apple(12, 5)

    m.critter('bat', 60, 360, 56)
    # the hag wanders by the swamp, away from where the hero comes in
    m.person('kikimora', 128, 200, GROUND)
    # the wisp hovers high over the swamp, out of reach; only over the middle gap it sinks low enough
    # to touch a jump, so the hop between the hummocks waits until it fades away
    m.person('ogonek', 232, 232, 100, spots='232,100;288,150;352,100;300,84')
    m.person('bayun', 568, 568, GROUND)
    return m, m.to_json('boloto_bg.png', (8, STAND), '#0f1420',
                        props=[('title', 'ЧЁРТОВО БОЛОТО'), ('ambient', 'mist'), ('sound', 'night'),
                               ('exitRight', False)])


def build(packer, Map):
    """The three screens in ScreenManager order: name -> (map, level, backdrop)."""
    return {
        'pumpkins': (*pumpkins(packer, Map), backdrop('pumpkins', 0.25)),
        'pogost': (*pogost(packer, Map), backdrop('pogost', 0.3)),
        'boloto': (*boloto(packer, Map), backdrop('boloto', 0.45)),
    }
