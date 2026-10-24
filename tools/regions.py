"""The overworld in regions of two or three screens in one style, in ScreenManager order:

    oak meadow:   meadow -> meadow_edge -> meadow_creek
    dark forest:  darkforest -> darkforest_thicket -> darkforest_glade   (+ the gate to the Halloween region)
    snowy pass:   mountains_foot -> mountains
    castle:       castle_moat (a path to reka) -> kalinov -> castle (gate, a door) <-> hall -> hall_throne

The screens of a region share their props and critters, each has its own landmark and keeps free room
for the quests: the spots are marked `# quest spot:` below. The backdrops are 16:9 paintings
(art/hd_src/bg_<screen>.jpg; the meadow's is joined from bg_meadow_L/R.jpg), the region's siblings are
brought to the colours of its first screen.
"""
import numpy as np
from PIL import Image

import build_world as b
import halloween

W, T = b.W, b.T
GROUND = b.GROUND_ROW * 16
STAND = b.STAND


# ---------------------------------------------------------------- backdrops

def matched(img, ref, k=0.5):
    """The colours of img pulled k of the way to those of ref (mean and spread of every channel)."""
    a = np.asarray(img.resize((img.width // 8, img.height // 8)), dtype=np.float32).reshape(-1, 3)
    r = np.asarray(ref.resize((ref.width // 8, ref.height // 8)), dtype=np.float32).reshape(-1, 3)
    scale = r.std(axis=0) / (a.std(axis=0) + 1e-3)
    channels = []
    for ch, s, ma, mr in zip(img.split(), scale, a.mean(axis=0), r.mean(axis=0)):
        channels.append(ch.point(lambda v, s=s, ma=ma, mr=mr: max(0, min(255, round(v + ((v - ma) * s + mr - v) * k)))))
    return Image.merge('RGB', channels)


def painting(screen, top_frac):
    """A 16:9 painting (art/hd_src/bg_<screen>.jpg) cut to the 8:3 screen, top_frac picks the part of its height."""
    bg = Image.open(b.HD_SRC / f'bg_{screen}.jpg').convert('RGB')
    h = round(bg.width * 3 / 8)
    top = round((bg.height - h) * top_frac)
    return bg.crop((0, top, bg.width, top + h)).resize((W * T, b.H * T), Image.LANCZOS)


def sibling(screen, top_frac, ref):
    """A painting in the colours of ref."""
    return matched(painting(screen, top_frac), ref)


# ---------------------------------------------------------------- checks

def crossings(name, m, left=True, right=True):
    """Warns when the hero cannot get from one open edge of the screen to the other."""
    from reach import reachable, MIN_X, MAX_X
    solid, damage = m.collision_maps()
    if left and right:
        if not any(x >= MAX_X - 6 for x, _ in reachable(solid, damage, [(0, STAND)])):
            print(f'  {name}: NO WAY from the left edge to the right one')
        if not any(x <= MIN_X + 6 for x, _ in reachable(solid, damage, [(MAX_X - 6, STAND)])):
            print(f'  {name}: NO WAY from the right edge to the left one')


# ---------------------------------------------------------------- the oak meadow

def meadow(packer, Map, oak):
    """ДУБОВЫЙ ЛУГ: the great oak with a squirrel on its log ring; Ded and Baba see Kolobok off."""
    m = Map(packer)
    m.ground('g_meadow', range(W))

    # the great oak: its ring row is solid, the rest is scenery
    tree_col = 2
    base, w, h = packer.blocks['oak']
    for dr in range(h):
        for dc in range(w):
            tid = base + dr * b.COLUMNS + dc
            m.put('Main' if tid in packer.meta else 'Back', dr, tree_col + dc, tid)
    ring_cols = [tree_col + c for c in oak['ring_cols']]
    # quest spot: the deck of the oak's log ring - the chest "on the oak" (Koschei's death)

    # stepping stones up to the ring: at most 32 px apart, zigzagging away from the tree
    ground, deck = GROUND, oak['deck_y']
    steps = max(1, b.ceil((ground - deck) / 32)) - 1
    for i in range(1, steps + 1):
        row = int((ground - (ground - deck) * i / (steps + 1)) // 16)
        col = ring_cols[-1] + 2 + 3 * (steps - i)
        m.platform('ledge', row, col, col + 1)
        m.coin(row - 1, col)

    # Ded and Baba's hut, its door at x ~280 between them
    m.block('Back', 'ded_izba', 12, 14)
    m.block('Back', 'bush_big', 12, 22)
    # quest spot: open grass cols 23-25 - a place for a visitor or a quest item on the ground
    m.platform('ledge', 11, 26, 27)
    m.platform('ledge', 9, 29, 31)
    # quest spot: the sunny ledge row 9 cols 29-31 - an item to reach by jumping
    m.block('Back', 'mushrooms', 12, 33)
    m.block('Back', 'grass_tall', 12, 36)
    m.block('Back', 'bush_small', 12, 38)

    m.coin(oak['deck_row'] - 1, ring_cols[0] + 1)
    m.coin(12, 13)
    m.coin(12, 21)
    m.coin(12, 24)
    m.coin(10, 26)
    m.coin(8, 29)
    m.coin(8, 30)
    m.coin(8, 31)
    m.coin(12, 35)
    m.coin(12, 39)

    m.critter('squirrel', ring_cols[0] * 16 + 8, (ring_cols[-1] + 1) * 16 - 8, oak['deck_y'])
    m.critter('hedgehog', 380, 520, GROUND)

    m.person('ded', 252, 252, GROUND)
    m.person('baba', 312, 312, GROUND)
    return m, m.to_json('meadow_bg.png', (4, STAND), '#7fb8e8',
                        props=[('title', 'ДУБОВЫЙ ЛУГ'), ('ambient', 'leaves'), ('sound', 'forest')])


def meadow_edge(packer, Map):
    """ЛЕСНАЯ ОПУШКА: the campfire under floating logs that lead up to a lantern."""
    m = Map(packer)
    m.ground('g_meadow', range(W))

    m.block('Back', 'bush_small', 12, 1)
    m.block('Back', 'fern', 12, 4)
    m.block('Back', 'stump', 12, 7)
    # quest spot: the stump col 7-8 - a resting wanderer or an item left on it

    # from the boulder up over the campfire, 32 px per step
    m.block('Main', 'boulder', 12, 11)
    m.block('Main', 'log', 10, 14)
    m.block('Main', 'campfire', 12, 17)
    m.block('Main', 'log', 8, 18)
    m.platform('ledge', 6, 20, 22)
    # the chain goes up behind the ledge
    m.hang('Back', 'lantern', 6, 21)
    # quest spot: the lantern ledge row 6 cols 20-22 - a high item (e.g. a magic ball of thread)

    m.block('Back', 'grass_tall', 12, 23)
    # the soldier's kasha: a pot on a tripod over a fire that doesn't burn
    m.block('Back', 'hearth', 12, 25)
    m.block('Back', 'kasha_pot', 12, 25)
    # quest spot: open ground cols 27-30 by the pot - the soldier stands here
    m.platform('ledge', 11, 31, 32)
    m.platform('ledge', 9, 34, 35)
    m.block('Back', 'mushrooms', 12, 33)
    m.block('Back', 'flowers', 12, 37)

    m.coin(12, 5)
    m.coin(8, 15)
    m.coin(6, 18)
    m.coin(5, 20)
    m.coin(5, 21)
    m.coin(5, 22)
    m.coin(12, 28)
    m.coin(10, 31)
    m.coin(8, 34)
    m.coin(8, 35)
    m.coin(12, 39)

    m.critter('snail', 140, 170, GROUND)
    m.critter('beetle', 560, 630, GROUND)
    return m, m.to_json('meadow_edge_bg.png', (4, STAND), '#7fb8e8',
                        props=[('title', 'ЛЕСНАЯ ОПУШКА'), ('ambient', 'leaves'), ('sound', 'forest')])


def meadow_creek(packer, Map):
    """РЕЧНОЙ БЕРЕГ: a pond crossed by floating logs, Emelya asleep on its bank."""
    m = Map(packer)
    pond = range(17, 23)
    m.ground('g_meadow', [c for c in range(W) if c not in pond])
    m.water('water', pond)
    m.block('Main', 'log', 11, 18)
    m.block('Main', 'log', 11, 21)
    # quest spot: the pond cols 17-22 - Emelya's pike lives here ("по щучьему велению")

    m.block('Back', 'flowers', 12, 2)
    m.block('Back', 'bush_big', 12, 5)
    m.block('Back', 'grass_tall', 12, 9)
    m.block('Back', 'fern', 12, 24)
    m.block('Back', 'mushrooms', 12, 27)
    m.platform('ledge', 10, 30, 31)
    m.platform('ledge', 8, 33, 35)
    # quest spot: the high ledge row 8 cols 33-35 - an item seen from the bank
    m.block('Back', 'bush_small', 12, 36)
    m.block('Back', 'sign', 12, 38)

    m.coin(12, 3)
    m.coin(12, 11)
    m.coin(9, 18)
    m.coin(9, 19)
    m.coin(8, 20)
    m.coin(9, 21)
    m.coin(9, 22)
    m.coin(9, 30)
    m.coin(7, 33)
    m.coin(7, 35)
    m.coin(12, 37)

    m.critter('snail', 40, 80, GROUND)
    m.critter('frog', 372, 440, GROUND)
    m.critter('hedgehog', 470, 580, GROUND)

    m.person('emelya', 232, 232, GROUND)
    return m, m.to_json('meadow_creek_bg.png', (4, STAND), '#7fb8e8',
                        props=[('title', 'РЕЧНОЙ БЕРЕГ'), ('ambient', 'leaves'), ('sound', 'forest')])


# ---------------------------------------------------------------- the dark forest

def darkforest(packer, Map):
    """ДРЕМУЧИЙ ЛЕС: the spooky tree with a crow, the graveyard gate (to the Halloween region), a swamp."""
    m = Map(packer)
    swamp = (11, 12, 14, 15)
    m.ground('g_df', [c for c in range(W) if c not in swamp and c != 13])
    m.water('df_swamp', swamp)
    m.put('Main', b.GROUND_ROW, 13, packer.tile('df_stone'))
    m.deep_water('df_swamp', 13)

    m.block('Back', 'df_spooky', 12, -1)
    m.hang('Back', 'df_web', 0, 9)
    m.hang('Back', 'df_vine', 0, 13)
    m.block('Back', 'df_fern', 12, 1)
    m.block('Back', 'df_bluecap', 12, 4)
    halloween.forest_gate(m, packer)
    m.block('Back', 'df_cattails', 12, 9)
    m.block('Back', 'df_cattails', 12, 16)
    m.block('Back', 'df_grass', 12, 18)

    m.platform('df_ledge', 11, 21, 22)
    m.platform('df_ledge', 9, 24, 26)
    # quest spot: the mossy ledge row 9 cols 24-26 - an item over the path
    m.block('Back', 'df_toadstool', 12, 27)
    # quest spot: open ground cols 29-35 - a forest dweller can give a quest here
    m.hang('Back', 'df_lantern', 3, 33)
    m.block('Back', 'df_berries', 12, 36)
    m.block('Back', 'df_sign', 12, 38)

    m.coin(12, 5)
    m.coin(12, 13)
    m.coin(10, 21)
    m.coin(10, 22)
    m.coin(8, 24)
    m.coin(8, 25)
    m.coin(8, 26)
    m.coin(12, 31)
    m.coin(12, 34)
    m.coin(12, 38)

    m.critter('frog', 100, 168, GROUND)
    m.critter('crow', 95, 95, 100)
    m.critter('hedgehog', 460, 580, GROUND)
    return m, m.to_json('darkforest_bg.png', (4, STAND), '#0e1d1c',
                        props=[('title', 'ДРЕМУЧИЙ ЛЕС'), ('ambient', 'fireflies'), ('sound', 'night')])


def darkforest_thicket(packer, Map):
    """СОВИНАЯ ЧАЩА: a climb along mossy ledges into the canopy past the owl, the hollow of the old oak."""
    m = Map(packer)
    m.ground('g_df', range(W))

    m.block('Back', 'df_spruce', 12, 1)
    m.block('Back', 'df_oak', 12, 27)
    m.hang('Back', 'df_moss', 0, 6)
    m.hang('Back', 'df_vine', 0, 20)
    m.hang('Back', 'df_web', 0, 24)
    m.block('Back', 'df_fern', 12, 8)

    m.platform('df_ledge', 11, 10, 11)
    m.platform('df_ledge', 9, 13, 15)
    m.block('Back', 'df_owl', 8, 14)
    m.platform('df_ledge', 7, 17, 18)
    # quest spot: the canopy top row 7 cols 17-18 - the owl's riddle or an item up high
    m.platform('df_ledge', 9, 21, 22)
    m.platform('df_ledge', 11, 25, 26)
    m.block('Back', 'df_bluebells', 12, 19)
    m.block('Back', 'df_shrooms', 12, 23)

    m.block('Main', 'df_hollow', 12, 31)
    # quest spot: the hollow log cols 31-32 - something hidden inside (e.g. the invisibility hat)
    m.block('Back', 'df_berries', 12, 35)
    m.block('Back', 'df_daisies', 12, 38)

    m.coin(12, 4)
    m.coin(10, 10)
    m.coin(10, 11)
    m.coin(8, 13)
    m.coin(8, 15)
    m.coin(6, 17)
    m.coin(6, 18)
    m.coin(8, 22)
    m.coin(10, 26)
    m.coin(10, 32)
    m.coin(12, 37)

    m.critter('snail', 31 * 16 + 8, 33 * 16 - 8, m.top('df_hollow', 12))
    m.critter('beetle', 40, 140, GROUND)
    m.critter('hedgehog', 330, 440, GROUND)
    return m, m.to_json('darkforest_thicket_bg.png', (4, STAND), '#0e1d1c',
                        props=[('title', 'СОВИНАЯ ЧАЩА'), ('ambient', 'fireflies'), ('sound', 'night')])


def darkforest_glade(packer, Map):
    """ВЕДЬМИНА ПОЛЯНА: Baba Yaga flies over her hut and cauldron; the clearing is left for her hut on chicken legs."""
    m = Map(packer)
    swamp = (24, 25)
    m.ground('g_df', [c for c in range(W) if c not in swamp])
    m.water('df_swamp', swamp)

    m.block('Back', 'df_stump', 12, 1)
    m.block('Back', 'df_toadstool', 12, 4)
    m.block('Back', 'df_bluebells', 12, 7)
    m.block('Back', 'df_daisies', 12, 10)
    m.platform('df_ledge', 11, 12, 13)
    m.platform('df_ledge', 9, 15, 17)
    # quest spot: the clearing cols 17-23 - room (6 tiles) for the hut on chicken legs that turns to Kolobok
    m.block('Back', 'df_cattails', 12, 26)
    m.hang('Back', 'df_moss', 0, 28)
    m.block('Back', 'df_hut', 12, 29)
    m.block('Back', 'df_cauldron', 12, 33)
    # quest spot: by the cauldron cols 33-34 - Yaga brews here, a place for her bargain
    m.hang('Back', 'df_lantern', 3, 36)
    m.block('Back', 'df_shrooms', 12, 36)
    m.block('Back', 'df_sign', 12, 38)

    m.coin(12, 3)
    m.coin(10, 12)
    m.coin(10, 13)
    m.coin(8, 15)
    m.coin(8, 16)
    m.coin(8, 17)
    m.coin(12, 20)
    m.coin(11, 24)
    m.coin(11, 25)
    m.coin(12, 35)
    m.coin(12, 39)

    m.critter('beetle', 300, 370, GROUND)

    m.person('yaga', 250, 600, 78)
    return m, m.to_json('darkforest_glade_bg.png', (4, STAND), '#0e1d1c',
                        props=[('title', 'ВЕДЬМИНА ПОЛЯНА'), ('ambient', 'fireflies'), ('sound', 'night')])


# ---------------------------------------------------------------- the snowy pass

def mountains_foot(packer, Map):
    """ПРЕДГОРЬЕ: the rope bridge over a chasm; the hare warns about the bear."""
    m = Map(packer)
    bridge = range(14, 14 + b.BRIDGE_TILES)
    m.ground('g_mt', [c for c in range(W) if c not in bridge])
    for c in bridge:
        m.put('Main', b.GROUND_ROW, c, packer.tile('cs_plank'))
    m.block('Back', 'mt_post_l', 12, bridge[0] - 1)
    m.block('Back', 'mt_post_r', 12, bridge[-1] + 1)
    m.block('Back', 'mt_rope', 12, bridge[0] - 1)

    m.block('Back', 'mt_sign', 12, 1)
    m.block('Back', 'mt_edelweiss', 12, 3)
    m.block('Back', 'mt_heather', 12, 5)
    m.block('Main', 'mt_spikes', 12, 8)
    m.block('Back', 'mt_sapling', 12, 10)
    m.block('Back', 'mt_drybush', 12, 22)
    # quest spot: open ground cols 28-31 - a mountain dweller can give a quest here

    # a rocky outcrop with ledges up the cliff
    for c in (32, 33):
        m.put('Main', 12, c, packer.tile('mt_rock_grass'))
    m.platform('mt_ledge', 10, 35, 36)
    m.platform('mt_ledge', 8, 38, 39)
    # quest spot: the cliff ledge row 8 cols 38-39 - an item (e.g. the edelweiss for a potion)
    m.block('Back', 'mt_boulders', 12, 34)
    m.block('Back', 'mt_edelweiss', 12, 37)

    m.coin(12, 4)
    m.coin(10, 8)
    m.coin(12, 15)
    m.coin(12, 18)
    m.coin(12, 24)
    m.coin(10, 32)
    m.coin(10, 33)
    m.coin(9, 35)
    m.coin(9, 36)
    m.coin(7, 38)
    m.coin(7, 39)

    m.person('zayats', 408, 408, GROUND)
    return m, m.to_json('mountains_foot_bg.png', (4, STAND), '#6fa8e0',
                        props=[('title', 'ПРЕДГОРЬЕ'), ('ambient', 'snow'), ('sound', 'wind')])


def mountains(packer, Map):
    """СНЕЖНЫЙ ПЕРЕВАЛ: the rock pass with a goat and prayer flags, the bear by his tent."""
    m = Map(packer)
    m.ground('g_mt', range(W))

    m.block('Back', 'mt_heather', 12, 2)
    m.block('Back', 'mt_sapling', 12, 4)
    # a rock pass: 32 px steps up to the snowy top and down again, climbable both ways
    for c in (8, 9, 14, 15):
        m.put('Main', 11, c, packer.tile('mt_rock_grass'))
        m.put('Main', 12, c, packer.tile('mt_rock'))
    for c in range(10, 14):
        m.put('Main', 9, c, packer.tile('mt_rock_snow'))
        for r in (10, 11, 12):
            m.put('Main', r, c, packer.tile('mt_rock'))
    m.block('Back', 'mt_goat', 10, 8)
    m.block('Back', 'mt_flags', 8, 10)
    m.block('Back', 'mt_bell', 8, 13)
    # quest spot: the snowy summit row 8 cols 10-13 - an item on the peak

    m.block('Back', 'mt_snow', 12, 18)
    m.block('Back', 'mt_cairn', 12, 20)
    m.block('Main', 'mt_icespikes', 12, 23)
    m.block('Back', 'mt_drybush', 12, 26)
    m.block('Back', 'mt_tent', 12, 30)
    m.block('Back', 'mt_firepit', 12, 35)
    # quest spot: open ground cols 36-39 past the bear - a place for a quest-giver
    m.block('Back', 'mt_edelweiss', 12, 38)

    m.coin(12, 5)
    m.coin(10, 9)
    m.coin(8, 11)
    m.coin(8, 12)
    m.coin(6, 11)
    m.coin(10, 15)
    m.coin(12, 19)
    m.coin(10, 23)
    m.coin(12, 27)
    m.coin(12, 37)
    m.coin(12, 39)
    # strength before the bear's tent
    m.apple(12, 25)

    m.critter('eagle', 14 * 16 + 8, 14 * 16 + 8, 11 * 16)

    base, w, h = packer.blocks['mt_tent']
    m.person('medved', 30 * 16 - 12, round(30 * 16 + w * 8), GROUND, hide=True)
    return m, m.to_json('mountains_bg.png', (4, STAND), '#6fa8e0',
                        props=[('title', 'СНЕЖНЫЙ ПЕРЕВАЛ'), ('ambient', 'snow'), ('sound', 'wind')])


# ---------------------------------------------------------------- the castle

def castle_moat(packer, Map):
    """ЗАМКОВЫЙ РОВ: the road to the castle over its moat; Ivan Tsarevich waits by the flag."""
    m = Map(packer)
    moat = (25, 26)
    m.ground('g_cs', [c for c in range(W) if c not in moat])
    m.water('cs_moat', moat)

    m.block('Back', 'cs_flag', 12, 0)
    m.platform('cs_ledge', 10, 3, 5)
    m.platform('cs_ledge', 8, 7, 8)
    m.block('Back', 'cs_barrel', 12, 7)
    m.block('Back', 'cs_crate', 12, 11)
    m.block('Back', 'cs_sack', 12, 13)
    # quest spot: the open road cols 15-23 - a guard or a merchant can stand here
    m.block('Back', 'cs_skull', 12, 29)
    m.block('Main', 'cs_spikes', 12, 33)
    m.block('Back', 'cs_gargoyle', 12, 37)
    # quest spot: by the gargoyle cols 35-39 - something hidden at the statue

    m.coin(9, 3)
    m.coin(9, 4)
    m.coin(9, 5)
    m.coin(7, 7)
    m.coin(7, 8)
    m.coin(5, 8)
    m.coin(12, 12)
    m.coin(10, 25)
    m.coin(10, 26)
    m.coin(10, 33)
    m.coin(12, 39)

    m.critter('bat', 40, 240, 70)
    m.critter('rat', 440, 520, GROUND)

    m.person('ivan', 56, 56, GROUND)
    # the path down to the frog's backwater
    m.block('Back', 'sign', 12, REKA_SIGN)
    m.door(REKA_SIGN * 16 - 4, GROUND - 40, 32, 40, 'reka', (40, STAND))
    return m, m.to_json('castle_moat_bg.png', (4, STAND), '#3b2a5a',
                        props=[('title', 'ЗАМКОВЫЙ РОВ'), ('ambient', 'petals'), ('sound', 'breeze')])


REKA_SIGN = 18
RIVER = range(13, 27)


def kalinov(packer, Map):
    """КАЛИНОВ МОСТ: the bridge over the Smorodina river; Zmey Gorynych stands on it (quests.py)."""
    m = Map(packer)
    m.ground('g_cs', [c for c in range(W) if c not in RIVER])
    m.water('cs_moat', RIVER)
    for c in range(RIVER[0] - 1, RIVER[-1] + 2):
        m.put('Main', 12, c, packer.tile('cs_plank'))
    # quest spot: the middle of the bridge - Gorynych blocks the way to Koschei

    m.block('Back', 'cs_skull', 12, 2)
    m.block('Back', 'cs_sack', 12, 5)
    m.platform('cs_ledge', 10, 7, 8)
    m.block('Back', 'cs_barrel', 12, 31)
    m.platform('cs_ledge', 10, 33, 35)
    m.block('Back', 'cs_gargoyle', 12, 38)

    m.coin(12, 4)
    m.coin(9, 7)
    m.coin(9, 8)
    m.coin(10, 14)
    m.coin(10, 25)
    m.coin(9, 33)
    m.coin(9, 34)
    m.coin(9, 35)
    m.coin(12, 37)

    m.critter('bat', 300, 520, 60)
    return m, m.to_json('kalinov_bg.png', (4, STAND), '#2a1f44',
                        props=[('title', 'КАЛИНОВ МОСТ'), ('ambient', 'petals'), ('sound', 'wind')])


def reka(packer, Map):
    """ЛЯГУШАЧЬЯ ЗАВОДЬ: the Frog Princess and Sadko on the bank, a pearl on the islet over the water;
    reached by the path from the castle moat."""
    m = Map(packer)
    water = range(20, 32)
    m.ground('g_cs', [c for c in range(W) if c not in water])
    m.water('cs_moat', water)
    m.block('Back', 'sign', 12, 1)
    m.door(12, GROUND - 40, 32, 40, 'castle_moat', (REKA_SIGN * 16 - 4, STAND))
    # quest spot: the water cols 20-31 - the kerchief bridge; the islet cols 32-39 - the pearl

    m.platform('cs_ledge', 10, 4, 6)
    m.platform('cs_ledge', 8, 9, 10)
    m.block('Back', 'cs_crate', 12, 15)

    m.coin(9, 4)
    m.coin(9, 5)
    m.coin(9, 6)
    m.coin(7, 9)
    m.coin(7, 10)
    m.coin(12, 17)

    m.critter('frog', 520, 600, GROUND)
    return m, m.to_json('reka_bg.png', (40, STAND), '#3b2a5a',
                        props=[('title', 'ЛЯГУШАЧЬЯ ЗАВОДЬ'), ('ambient', 'petals'), ('sound', 'breeze'),
                               ('exitLeft', False), ('exitRight', False)])


def castle(packer, Map, gate):
    """ВОРОТА ЗАМКА: the castle front, its gate is a door to the halls; the fox prowls before it."""
    m = Map(packer)
    m.ground('g_cs', range(W))

    facade_col = 16
    m.block('Back', 'cs_facade', 12, facade_col)
    gate_x = round(facade_col * 16 + gate / b.S)
    m.door(gate_x - 20, GROUND - 48, 40, 48, 'hall', (56, STAND))
    m.block('Back', 'torch', 11, (gate_x - 40) // 16)
    m.block('Back', 'torch', 11, (gate_x + 28) // 16)

    m.block('Back', 'cs_barrel', 12, 2)
    m.block('Back', 'cs_sack', 12, 4)
    m.platform('cs_ledge', 10, 6, 8)
    m.platform('cs_ledge', 8, 10, 11)
    # quest spot: the ledge row 8 cols 10-11 by the wall - an item out of the fox's reach
    m.block('Main', 'cs_spikes', 12, 36)
    m.block('Back', 'cs_gargoyle', 12, 38)

    m.coin(9, 6)
    m.coin(9, 7)
    m.coin(9, 8)
    m.coin(7, 10)
    m.coin(7, 11)
    m.coin(5, 11)
    m.coin(12, 14)
    m.coin(12, 34)
    m.coin(10, 36)
    # strength before the fox
    m.apple(12, 8)

    m.critter('rat', 430, 560, GROUND)

    m.person('lisa', 200, 320, GROUND)
    level = m.to_json('castle_bg.png', (4, STAND), '#3b2a5a',
                      props=[('title', 'ВОРОТА ЗАМКА'), ('ambient', 'petals'), ('sound', 'breeze'), ('exitRight', False)])
    return m, level, gate_x


def hall(packer, Map, gate_x):
    """ПАРАДНЫЙ ЗАЛ: the entrance hall behind the gate, a chest up on the ledges, a library corner."""
    m = Map(packer)
    m.ground('g_cs', range(W))

    m.block('Back', 'cs_door', 12, 1)
    m.door(16, GROUND - 48, 32, 48, 'castle', (gate_x - 12, STAND))
    m.block('Back', 'torch', 10, 4)
    m.hang('Back', 'cs_banner_red', 1, 7)
    m.block('Back', 'cs_armor', 12, 5)
    m.platform('cs_ledge', 11, 9, 10)
    m.platform('cs_ledge', 9, 12, 13)
    m.platform('cs_ledge', 7, 15, 17)
    m.block('Back', 'cs_chest', 6, 16)
    # quest spot: the chest on the ledge row 7 cols 15-17 - a locked chest for a key
    m.hang('Back', 'cs_chandelier', 0, 20)
    # one tile only: the hero's jump spans 42 px, over two tiles the take-off window is 3 px (here and in the throne hall)
    m.block('Main', 'cs_spikes', 12, 21)
    m.block('Back', 'cs_bookshelf', 12, 26)
    m.block('Back', 'cs_table', 12, 29)
    m.block('Back', 'cs_candle', 11, 29)
    m.hang('Back', 'cs_banner_blue', 1, 33)
    m.block('Back', 'torch', 10, 35)
    # quest spot: the open floor cols 32-38 - a servant or a prisoner can stand here

    m.coin(12, 7)
    m.coin(10, 9)
    m.coin(8, 12)
    m.coin(6, 15)
    m.coin(6, 17)
    m.coin(10, 21)
    m.coin(10, 22)
    m.coin(12, 25)
    m.coin(12, 32)
    m.coin(12, 38)

    m.critter('rat', 120, 300, GROUND)
    return m, m.to_json('hall_bg.png', (56, STAND), '#151018',
                        props=[('title', 'ПАРАДНЫЙ ЗАЛ'), ('ambient', 'dust'), ('sound', 'dungeon'), ('exitLeft', False)])


def hall_throne(packer, Map):
    """ТРОННЫЙ ЗАЛ: Koschei by his throne, the Firebird in a cage."""
    m = Map(packer)
    m.ground('g_cs', range(W))

    m.block('Back', 'torch', 10, 2)
    m.hang('Back', 'cs_banner_blue', 1, 4)
    m.platform('cs_ledge', 10, 8, 10)
    m.platform('cs_ledge', 8, 12, 14)
    m.platform('cs_ledge', 6, 16, 18)
    m.hang('Back', 'cs_chandelier', 0, 20)
    m.block('Main', 'cs_spikes', 12, 21)
    m.block('Back', 'torch', 10, 25)
    # the cage is painted with a dark back: the Firebird is drawn over it, inside its frame
    m.block('Back', 'cs_cage', 12, 27)
    base, w, h = packer.blocks['cs_cage']
    m.person('firebird', 27 * 16 + w * 8, 27 * 16 + w * 8, GROUND)
    # quest spot: the cage cols 27-28 - it opens with the lever (col 37) once Koschei's spell is broken
    m.hang('Back', 'cs_banner_red', 1, 31)
    m.block('Back', 'cs_throne', 12, 32)
    m.block('Back', 'cs_lever', 12, 37)
    m.hang('Back', 'cs_ivy', 0, 38)
    m.person('koschei', 560, 560, GROUND, spots='560,208;276,96;380,208')

    m.coin(12, 5)
    m.coin(9, 9)
    m.coin(7, 13)
    m.coin(5, 16)
    m.coin(5, 17)
    m.coin(10, 21)
    m.coin(10, 22)
    m.coin(12, 30)
    m.coin(12, 36)
    m.coin(12, 39)
    # strength before Koschei
    m.apple(12, 7)

    m.critter('bat', 400, 600, 64)
    return m, m.to_json('hall_throne_bg.png', (4, STAND), '#151018',
                        props=[('title', 'ТРОННЫЙ ЗАЛ'), ('ambient', 'dust'), ('sound', 'dungeon'), ('exitRight', False)])


# ---------------------------------------------------------------- title splash (not part of the walk)

def title_screen(packer, Map):
    """A gathering of friends from every region: only used by the title demo, not reachable in play."""
    m = Map(packer)
    m.ground('g_meadow', range(W))

    # scenery from meadow + dark forest styles, no hazards
    m.block('Back', 'bush_big', 12, 0)
    m.block('Back', 'flowers', 12, 4)
    m.block('Back', 'stump', 12, 7)
    m.block('Back', 'df_fern', 12, 10)
    m.block('Back', 'df_bluebells', 12, 13)
    m.block('Back', 'grass_tall', 12, 16)
    m.block('Back', 'fern', 12, 19)
    m.block('Back', 'mt_cairn', 12, 22)
    m.block('Back', 'mushrooms', 12, 25)
    m.block('Back', 'bush_small', 12, 28)
    m.block('Back', 'df_berries', 12, 31)
    m.block('Back', 'flowers', 12, 34)
    m.block('Back', 'grass_tall', 12, 37)

    # friends from meadow, forest, pass, river, halloween — all peaceful on the splash
    m.person('ded', 56, 56, GROUND, text='Катись, Колобок! Впереди|Тридевятое царство!')
    m.person('baba', 112, 112, GROUND, text='Пирожков напеку -|только катись с умом!')
    m.person('sluzhivy', 176, 176, GROUND, text='Каша из топора ждёт.|Здравия желаю!')
    m.person('emelya', 240, 240, GROUND, mode='stand',
             text='По щучьему велению...|Эх, встать бы с печи.')
    m.person('zayats', 300, 300, GROUND, text='Я тебя не съем!|В горах увидимся!')
    m.person('gus', 352, 352, GROUND, text='Га-га-га! Репки бы...')
    m.person('leshy', 408, 408, GROUND, text='Без клубочка в лесу|по кругу ходить будешь!')
    m.person('firebird', 464, 464, GROUND, text='Свободы жду, Колобок!|Кощей в тронном зале.')
    m.person('ivan', 500, 500, GROUND, text='Лису обходи, Кощея|лови момент!')
    m.person('sadko', 548, 548, GROUND, text='Гусли-самогуды|Горыныча усыпят!')
    # guests of honour — no bite on the splash; leave room past 600 for the roam turnaround
    m.person('yaga', 596, 596, GROUND, mode='stand', hostile=False, facing=-1,
             text='Фу-фу-фу! Зелье сваришь -|и ладно, катись.')
    m.person('lisa', 16, 16, GROUND, mode='stand', hostile=False, facing=-1,
             text='Колобок, сядь на носок...|Шучу! Иль нет?')

    m.critter('hedgehog', 200, 280, GROUND)
    m.critter('squirrel', 480, 560, GROUND)

    return m, m.to_json('title_bg.png', (300, STAND), '#7fb8e8',
                        props=[('title', ''), ('ambient', 'leaves'), ('sound', 'forest'),
                               ('exitLeft', False), ('exitRight', False)])


# ---------------------------------------------------------------- all of it

def build(packer, Map, oak, gate):
    """The overworld screens in ScreenManager order: name -> (map, level, backdrop)."""
    # backdrops are static: whatever shines or moves (torches, lit windows, fireflies, waterfalls) is a prop
    main = {'meadow': b.build_backdrop('meadow'), 'darkforest': painting('darkforest', 0.4),
            'mountains': painting('mountains', 0.3), 'castle': painting('castle', 0.15), 'hall': painting('hall', 0.35)}
    m_castle, l_castle, gate_x = castle(packer, Map, gate)
    screens = {
        'meadow': (*meadow(packer, Map, oak), main['meadow']),
        'meadow_edge': (*meadow_edge(packer, Map), sibling('meadow_edge', 0.15, main['meadow'])),
        'meadow_creek': (*meadow_creek(packer, Map), sibling('meadow_creek', 0.6, main['meadow'])),
        'darkforest': (*darkforest(packer, Map), main['darkforest']),
        'darkforest_thicket': (*darkforest_thicket(packer, Map), sibling('darkforest_thicket', 0.3, main['darkforest'])),
        'darkforest_glade': (*darkforest_glade(packer, Map), sibling('darkforest_glade', 0.45, main['darkforest'])),
        'mountains_foot': (*mountains_foot(packer, Map), sibling('mountains_foot', 0.5, main['mountains'])),
        'mountains': (*mountains(packer, Map), main['mountains']),
        'castle_moat': (*castle_moat(packer, Map), sibling('castle_moat', 0.6, main['castle'])),
        'kalinov': (*kalinov(packer, Map), sibling('kalinov', 0.55, main['castle'])),
        'castle': (m_castle, l_castle, main['castle']),
        'hall': (*hall(packer, Map, gate_x), main['hall']),
        'hall_throne': (*hall_throne(packer, Map), sibling('hall_throne', 0.1, main['hall'])),
        'reka': (*reka(packer, Map), sibling('reka', 0.75, main['castle'])),
        # splash only: friends from every tale, not on the walk
        'title': (*title_screen(packer, Map), painting('title', 0.35)),
    }
    closed = {'castle': (True, False), 'hall': (False, True), 'hall_throne': (True, False), 'reka': (False, False),
              'title': (False, False)}
    for name, (m, level, bg) in screens.items():
        left, right = closed.get(name, (True, True))
        crossings(name, m, left, right)
    return screens, gate_x
