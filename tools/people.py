"""Kolobok's friends and enemies from Russian fairy tales: assets/hd/people.png and how each of them
lives in the game (Npc.h).

Every character is one painted picture (art/hd_src/skazka_*.jpg, up to four to a picture);
their animation is made from it: breathing, blinking, a happy bounce, walking, hovering.
A cell of the sheet covers CELL_W x CELL_H world pixels, the character stands on its bottom middle.
"""
from math import pi, sin

import numpy as np
from PIL import Image

import build_world as b

S = b.S
CELL_W, CELL_H = 64, 48             # world pixels
COLUMNS = 16

# source picture and its quadrant, height in world pixels, how the character lives, its words
PEOPLE = {
    'ded': dict(src=('skazka_friends', 0, 0), height=34, mode='stand', name='Дед', blink=True,
                text='Колобок, беда! Кощей Бессмертный|украл Жар-птицу и запер её|в клетке в тронном зале.|Катись на восток, через лес и горы.'),
    'baba': dict(src=('skazka_friends', 0, 1), height=31, mode='stand', name='Баба', blink=True,
                 text='Ох, Колобок! По амбару мела,|по сусекам скребла - не для того,|чтобы тебя съели. Лисе не верь!',
                 heal='На-ка пирожок, колобочек,|подкрепись!'),
    'emelya': dict(src=('skazka_friends', 1, 1), height=22, mode='sleep', name='Емеля',
                   text='Хрр... по щучьему велению...|Хрр...'),
    'zayats': dict(src=('skazka_friends', 1, 0), height=24, mode='stand', name='Заяц', blink=True, bounce=True,
                   text='Колобок, я тебя не съем!|Медведь бродит у шатра.|Как уйдёт спать - катись мимо!'),
    'ivan': dict(src=('skazka_more', 0, 1), height=32, mode='stand', name='Иван-царевич', blink=True,
                 text='Здравствуй, Колобок! Кощей в зале.|Он то исчезает, то появляется.|Лови момент! А лису обходи.'),
    'firebird': dict(src=('skazka_more', 0, 0), height=17, mode='stand', name='Жар-птица', bounce=True,
                     glow=('fire', '#ffa040', 14),
                     text='Колобок! Ты пришёл!|Кощей запер клетку колдовством...|Берегись его!'),
    'koschei': dict(src=('skazka_villains', 0, 0), height=40, mode='teleport', name='Кощей', hostile=True, facing=-1,
                    glow=('crystal', '#5aff78', 9), text='Ха-ха-ха! Жар-птица моя!'),
    'medved': dict(src=('skazka_villains', 0, 1), height=24, mode='patrol', name='Медведь', hostile=True, facing=-1,
                   speed=12, text='Р-р-р! Я тебя съем!'),
    'yaga': dict(src=('skazka_villains', 1, 0), height=30, mode='fly', name='Баба-Яга', hostile=True, facing=-1,
                 speed=34, text='Фу-фу-фу! Колобком пахнет!'),
    'lisa': dict(src=('skazka_villains', 1, 1), height=18, mode='patrol', name='Лиса', hostile=True, facing=-1,
                 speed=16, text='Колобок, сядь ко мне на носок|да спой ещё разок!'),
    # the Halloween region (halloween.py)
    'leshy': dict(src=('skazka_hw_friends', 0, 0), height=30, mode='stand', name='Леший', blink=True,
                  text='Навья ночь, Колобок! Нечисть гуляет.|Тыква-злыдня кусается -|прыгай через неё или по брёвнам.|Дальше погост, за ним болото.'),
    'domovoy': dict(src=('skazka_hw_friends', 0, 1), height=22, mode='stand', name='Домовой', blink=True,
                    text='Ох, страшно тут, Колобок!|Призрак летает над крестами.|Пережди его внизу, у могил,|а как пролетит - прыгай.'),
    'bayun': dict(src=('skazka_hw_friends', 1, 0), height=22, mode='stand', name='Кот Баюн', blink=True,
                  text='Мур-р... Скачи по кочкам.|Огонёк порхает высоко,|но как спустится к трясине -|пережди, пока погаснет.|А Кикимору перепрыгни!'),
    'prizrak': dict(src=('skazka_halloween', 0, 0), height=26, mode='fly', name='Призрак', hostile=True, facing=-1,
                    speed=60, glow=('fire', '#a0d8ff', 18), text='У-у-у! Кто по погосту катается?'),
    'tykva': dict(src=('skazka_halloween', 0, 1), height=16, mode='patrol', name='Тыква-злыдня', hostile=True,
                  facing=-1, speed=24, glow=('fire', '#ff9028', 12), text='Хрум-хрум! Колобок на закуску!'),
    'kikimora': dict(src=('skazka_halloween', 1, 0), height=24, mode='patrol', name='Кикимора', hostile=True,
                     facing=-1, speed=11, text='Хи-хи! Иди ко мне в трясину!'),
    'ogonek': dict(src=('skazka_halloween', 1, 1), height=16, mode='teleport', name='Огонёк', hostile=True,
                   facing=-1, glow=('fire', '#60ffb0', 16), text='Ступай за мной... в топь!'),
    # the quests (quests.py): their words change with the story
    'sluzhivy': dict(src=('skazka_quest_a', 0, 0), height=32, mode='stand', name='Служивый', blink=True,
                     text='Здравия желаю, Колобок!|Сварю кашу из топора -|только крупы, соли да масла нет.'),
    'kuzma': dict(src=('skazka_quest_a', 0, 1), height=33, mode='stand', name='Кузьма', blink=True,
                  text='Мы кузнецы Кузьма да Демьян.|Скуём что хочешь -|был бы металл да злато!'),
    'demyan': dict(src=('skazka_quest_a', 1, 0), height=32, mode='stand', name='Демьян', blink=True,
                   text='Неси топор да десять монет злата -|скуём отмычку к любому замку.'),
    'gus': dict(src=('skazka_quest_a', 1, 1), height=20, mode='stand', name='Гусь-лебедь', bounce=True,
                text='Га-га-га! Голодно нам, Колобок.|Репки бы сладкой...'),
    'izba_zad': dict(src=('skazka_quest_b', 0, 0), height=40, mode='stand', name='Избушка'),
    'izba': dict(src=('skazka_quest_b', 0, 1), height=40, mode='stand', name='Избушка'),
    'sivka': dict(src=('skazka_quest_b', 1, 0), height=30, mode='stand', name='Сивка-бурка', bounce=True,
                  text='И-го-го! Садись, Колобок,|до самого родника домчу!'),
    'myshka': dict(src=('skazka_quest_b', 1, 1), height=11, mode='stand', name='Мышка', bounce=True,
                   text='Пи-пи! Дай зёрнышко -|я всех позову репку тянуть!'),
    # the river: the backwater and the Kalinov bridge
    'lyagushka': dict(src=('skazka_reka', 0, 0), height=16, mode='stand', name='Царевна-лягушка', bounce=True,
                      text='Ква! Иван-царевич стрелу пустил -|да не нашёл меня в заводи.|Ох, увидеть бы его стрелу...'),
    'sadko': dict(src=('skazka_reka', 0, 1), height=32, mode='stand', name='Садко', blink=True,
                  text='Играл я Морскому царю на гуслях,|да обронил его жемчужину.|Вон блестит - на островке за водой.'),
    'gorynych': dict(src=('skazka_reka', 1, 0), height=46, mode='stand', name='Змей Горыныч', hostile=True,
                     facing=-1, text='Р-р-р! Калинов мост мой!|Никого к Кощею не пущу!'),
    'gorynych_son': dict(src=('skazka_reka', 1, 0), height=46, mode='sleep', name='Змей Горыныч',
                         text='Хрр-р... хрр-р... хрр-р...|(Храпят все три головы)'),
    # Ivan turned to stone by Koschei: the same picture in grey
    'ivan_kamen': dict(src=('skazka_more', 0, 1), height=32, mode='stand', name='Иван-царевич', stone=True,
                       text='...|Иван-царевич окаменел.|Трещины по камню бегут.'),
}


def cell(sprite):
    """The character standing on the bottom middle of a sheet cell."""
    out = Image.new('RGBA', (CELL_W * S, CELL_H * S))
    out.paste(sprite, ((out.width - sprite.width) // 2, out.height - sprite.height), sprite)
    return out


def components(mask):
    """4-connected parts of a boolean mask: lists of (y, x)."""
    seen = np.zeros_like(mask)
    parts = []
    for y0, x0 in zip(*np.nonzero(mask)):
        if seen[y0, x0]:
            continue
        stack, part = [(y0, x0)], []
        seen[y0, x0] = True
        while stack:
            y, x = stack.pop()
            part.append((y, x))
            for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                if 0 <= ny < mask.shape[0] and 0 <= nx < mask.shape[1] and mask[ny, nx] and not seen[ny, nx]:
                    seen[ny, nx] = True
                    stack.append((ny, nx))
        parts.append(part)
    return parts


def eyes(block):
    """Boxes (x0, y0, x1, y1) of the two dark pupils on an egg face, None when they are not found."""
    a = np.asarray(block).astype(int)
    x0, y0, x1, y1 = block.getbbox()
    w, h = x1 - x0, y1 - y0
    mask = np.zeros(a.shape[:2], bool)
    ys, xs = slice(y0 + int(h * 0.12), y0 + int(h * 0.6)), slice(x0 + int(w * 0.18), x0 + int(w * 0.82))
    mask[ys, xs] = (a[ys, xs, 3] > 0) & (a[ys, xs, :3].sum(axis=2) < 200)
    parts = [p for p in components(mask) if len(p) >= 4]
    best = None
    for i in range(len(parts)):
        for j in range(i + 1, len(parts)):
            p, q = parts[i], parts[j]
            cy = [sum(y for y, _ in s) / len(s) for s in (p, q)]
            cx = [sum(x for _, x in s) / len(s) for s in (p, q)]
            if abs(cx[0] - cx[1]) < w * 0.15 or abs(cy[0] - cy[1]) > h * 0.06:
                continue
            score = abs(len(p) - len(q)) / max(len(p), len(q)) + abs(cy[0] - cy[1]) / h
            if best is None or score < best[0]:
                best = (score, p, q)
    if not best:
        return None
    return [(min(x for _, x in s), min(y for y, _ in s), max(x for _, x in s) + 1, max(y for y, _ in s) + 1)
            for s in best[1:]]


def blink(block, boxes):
    """The eyes shut: each eye takes the colour of the face under it, a dark curve marks the lid."""
    out = block.copy()
    p = out.load()
    for x0, y0, x1, y1 in boxes:
        x0, y0, x1, y1 = x0 - 1, y0 - 1, x1 + 1, y1 + 1
        skin = [p[x, y1 + 1] for x in range(x0, x1) if p[x, y1 + 1][3]]
        skin.sort(key=sum)
        lid = skin[len(skin) // 2] if skin else (200, 140, 80, 255)
        for y in range(y0, y1):
            for x in range(x0, x1):
                if p[x, y][3]:
                    p[x, y] = lid
        mid = (y0 + y1) // 2
        for x in range(x0, x1):
            t = (x - x0) / max(1, x1 - x0 - 1) * 2 - 1
            p[x, mid + round((1 - t * t) * 1.5)] = (50, 30, 20, 255)
    return out


def bright(block, test):
    """Centre of the pixels that pass test, None without any."""
    a = np.asarray(block).astype(int)
    m = (a[..., 3] > 0) & test(a[..., 0], a[..., 1], a[..., 2])
    ys, xs = np.nonzero(m)
    return (xs.mean(), ys.mean()) if len(xs) else None


def stone(sprite):
    """The picture as a grey statue: its shading kept, its colours gone, a little cold."""
    a = np.asarray(sprite).astype(np.float32)
    grey = a[..., :3] @ np.array([0.3, 0.59, 0.11], np.float32)
    grey = 70 + grey * 0.62
    out = np.dstack([grey * 0.97, grey * 0.99, grey * 1.04, a[..., 3]]).clip(0, 255).astype(np.uint8)
    return Image.fromarray(out, 'RGBA')


def frames(name, sprite):
    """(idle frames, action frames) of a character."""
    sq, mv = b.squash, b.move_part
    mode = PEOPLE[name]['mode']
    if PEOPLE[name].get('stone'):
        return [sprite], []
    if mode in ('stand', 'sleep'):
        deep = 2 if mode == 'sleep' else 1
        idle = [sq(sprite, -0.012 * deep * sin(2 * pi * i / 8), 0.02 * deep * sin(2 * pi * i / 8)) for i in range(8)]
        if PEOPLE[name].get('blink'):
            boxes = eyes(sprite)
            if boxes:
                idle[6] = blink(idle[6], eyes(idle[6]) or boxes)
            else:
                print(f'  {name}: no eyes found to blink')
        if mode == 'sleep':
            return idle, []
        if PEOPLE[name].get('bounce'):
            # small and young ones hop for joy
            bounce = [sq(sprite, 0.08, -0.08), sq(sprite, -0.05, 0.06, dy=-b.px(3)),
                      sq(sprite, -0.02, 0.02, dy=-b.px(6)), sq(sprite, 0, 0, dy=-b.px(3))]
            return idle, bounce
        # grown-ups talk: a slow nod, leaning a little forward from the feet and back
        talk = []
        for i in range(8):
            t = sin(2 * pi * i / 8)
            leaned = sprite.rotate(-1.6 * max(0.0, t), resample=Image.BICUBIC, center=(sprite.width / 2, sprite.height))
            talk.append(sq(leaned, 0.01 * max(0.0, t), -0.025 * max(0.0, t)))
        return idle, talk
    if mode == 'teleport':
        # hovers over the floor; the spell: stretches up and rises
        idle = [sq(sprite, 0, 0, dy=-round(b.px(1.5) * (1 + sin(2 * pi * i / 8)))) for i in range(8)]
        cast = [sq(sprite, sx, -sx, dy=-b.px(d)) for sx, d in ((0.04, 0), (-0.03, 3), (-0.04, 5), (-0.01, 2))]
        return idle, cast
    if mode == 'patrol':
        # breathes standing; walks with a trot: bobs and rocks from the front paws to the back ones
        idle = [sq(sprite, -0.01 * sin(2 * pi * i / 4), 0.015 * sin(2 * pi * i / 4)) for i in range(4)]
        walk = []
        for i in range(6):
            t = sin(2 * pi * i / 6)
            r = sprite.rotate(2.0 * t, resample=Image.BICUBIC, expand=False)
            walk.append(sq(r, 0.02 * t, -0.02 * t, dy=-round(b.px(1) * abs(t))))
        return idle, walk
    # Baba Yaga in her mortar: rocks and bobs
    idle = []
    for i in range(6):
        t = sin(2 * pi * i / 6)
        r = sprite.rotate(2.5 * t, resample=Image.BICUBIC, expand=False)
        idle.append(sq(r, 0, 0, dy=-round(b.px(1) * (1 + t))))
    return idle, []


def build_people():
    """The sheet and the specs (row, idle, action, frameMs, bodyW/H, glow) of every character."""
    sources = {}
    for name, spec in PEOPLE.items():
        part = spec['src'][0]
        if part not in sources:
            sources[part] = b.grid_cells(b.key_out(Image.open(b.HD_SRC / f'{part}.jpg')), 2, 2)
    rows = []
    for row, (name, spec) in enumerate(PEOPLE.items()):
        src = sources[spec['src'][0]][spec['src'][1:]]
        sprite = b.fit_height(src, b.px(spec['height']))
        if spec.get('stone'):
            sprite = stone(sprite)
        if 'glow' in spec:
            kind, spec['glowColor'], spec['glowR'] = spec['glow']
            if kind == 'crystal':
                glow = bright(sprite, lambda r, g, bl: (g > 170) & (g > r + 50) & (g > bl + 50))
            else:
                glow = (sprite.width / 2, sprite.height * 0.55)
            if glow:
                # from the feet (bottom middle), facing as drawn
                spec['glowX'] = round((glow[0] - sprite.width / 2) / S, 1)
                spec['glowY'] = round((sprite.height - glow[1]) / S, 1)
        flyer = spec['mode'] == 'fly'
        spec['bodyW'] = round(sprite.width / S * (0.55 if flyer else 0.7))
        spec['bodyH'] = round(sprite.height / S * (0.75 if flyer else 0.85))
        room = Image.new('RGBA', (sprite.width + 2 * b.px(4), sprite.height + b.px(8)))
        room.paste(sprite, (b.px(4), b.px(8)), sprite)
        idle, action = frames(name, room)
        spec.update(row=row, idle=len(idle), action=len(action),
                    frameMs={'stand': 220, 'sleep': 360, 'teleport': 130, 'patrol': 140, 'fly': 120}[spec['mode']])
        rows.append([cell(f) for f in idle + action])
    sheet = Image.new('RGBA', (CELL_W * S * COLUMNS, CELL_H * S * len(rows)))
    for r, cells in enumerate(rows):
        for c, img in enumerate(cells):
            sheet.paste(img, (c * CELL_W * S, r * CELL_H * S))
    return sheet


def traits(name, extra):
    """Tiled properties of a character object."""
    spec = dict(PEOPLE[name], **extra)
    out = []
    for key in ('row', 'idle', 'action', 'frameMs', 'mode', 'hostile', 'speed', 'bodyW', 'bodyH', 'glowX', 'glowY',
                'glowColor', 'glowR', 'facing', 'text', 'spots', 'hide', 'showIf', 'peaceIf', 'text2If', 'text2', 'heal'):
        if key not in spec:
            continue
        v = spec[key]
        kind = 'bool' if isinstance(v, bool) else 'int' if isinstance(v, int) else 'float' if isinstance(v, float) \
            else 'string'
        out.append({'name': key, 'type': kind, 'value': v})
    return out
