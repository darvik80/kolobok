"""Things Kolobok carries in his bag: assets/hd/items.png (icons) and assets/hd/items.json (names).

Every item is one quarter of a painted picture (art/hd_src/items_*.jpg, four to a picture, magenta background).
A cell of the sheet is CELL world pixels square, the item stands on its bottom middle: in the world it is
drawn smaller (Quest.cpp), in the bag at full size, a big prop (the giant turnip) larger still.
"""
import json

from PIL import Image

import build_world as b

S = b.S
CELL = 32               # world pixels
COLUMNS = 8

# id -> (picture, row, col, name, energy restored when eaten)
ITEMS = {
    'krupa': ('items_a', 0, 0, 'Крупа', 0),
    'sol': ('items_a', 0, 1, 'Соль', 0),
    'maslo': ('items_a', 1, 0, 'Крынка масла', 0),
    'topor': ('items_a', 1, 1, 'Топор', 0),
    'vedro': ('items_b', 0, 0, 'Ведро', 0),
    'vedro_vody': ('items_b', 0, 1, 'Ведро воды', 0),
    'zerno': ('items_b', 1, 0, 'Зёрнышко', 0),
    'repka': ('items_b', 1, 1, 'Репка', 0),
    'muka': ('items_c', 0, 0, 'Мука', 0),
    'smetana': ('items_c', 0, 1, 'Сметана', 0),
    'obmanka': ('items_c', 1, 0, 'Колобок-обманка', 0),
    'kudel': ('items_c', 1, 1, 'Кудель', 0),
    'mukhomor': ('items_d', 0, 0, 'Мухомор', 0),
    'boloto_voda': ('items_d', 0, 1, 'Болотная вода', 0),
    'pero': ('items_d', 1, 0, 'Гусиное перо', 0),
    'vereteno': ('items_d', 1, 1, 'Веретено', 0),
    'klubok': ('items_e', 0, 0, 'Клубочек', 0),
    'shapka': ('items_e', 0, 1, 'Шапка', 0),
    'fonar': ('items_e', 1, 0, 'Тыква-фонарь', 0),
    'vosk': ('items_e', 1, 1, 'Свечной воск', 0),
    'uzdechka': ('items_f', 0, 0, 'Уздечка', 0),
    'korob': ('items_f', 0, 1, 'Короб с пирожками', 0),
    'pirozhok': ('items_f', 1, 0, 'Пирожок', 50),
    'yabloko': ('items_f', 1, 1, 'Молодильное яблоко', 100),
    'mertvaya': ('items_g', 0, 0, 'Мёртвая вода', 0),
    'zhivaya': ('items_g', 0, 1, 'Живая вода', 0),
    'otmychka': ('items_g', 1, 0, 'Отмычка', 0),
    'strela': ('items_g', 1, 1, 'Стрела', 0),
    'igla': ('items_h', 0, 0, 'Игла', 0),
    'yaytso': ('items_h', 0, 1, 'Яйцо', 0),
    'platochek': ('items_h', 1, 0, 'Платочек', 0),
    'zhemchug': ('items_h', 1, 1, 'Жемчужина', 0),
    'gusli': ('items_i', 0, 0, 'Гусли-самогуды', 0),
    'sunduk': ('items_i', 0, 1, 'Сундук', 0),
    'zatychki': ('items_i', 1, 0, 'Восковые затычки', 0),
    'koshel': ('items_i', 1, 1, 'Кошель', 0),
    # props of the quests, never carried
    'kolodec': ('items_j', 0, 0, 'Колодец', 0),
    'nakovalnya': ('items_j', 0, 1, 'Наковальня', 0),
    'stupa': ('items_j', 1, 0, 'Ступа', 0),
    'prah': ('items_j', 1, 1, 'Прах Кощея', 0),
    'most': ('items_k', 0, 0, 'Мост-рушник', 0),
}


def build_items():
    """The icon sheet and the item list in sheet order."""
    pictures = {}
    side = CELL * S
    rows = (len(ITEMS) + COLUMNS - 1) // COLUMNS
    sheet = Image.new('RGBA', (COLUMNS * side, rows * side))
    listing = []
    for i, (key, (pic, r, c, name, food)) in enumerate(ITEMS.items()):
        if pic not in pictures:
            pictures[pic] = b.grid_cells(b.key_out(Image.open(b.HD_SRC / f'{pic}.jpg')), 2, 2)
        src = pictures[pic][r, c]
        room = side - 2 * S
        k = min(room / src.width, room / src.height)
        icon = b.shrink(src, (max(1, round(src.width * k)), max(1, round(src.height * k))))
        x, y = (i % COLUMNS) * side, (i // COLUMNS) * side
        sheet.paste(icon, (x + (side - icon.width) // 2, y + side - S - icon.height), icon)
        listing.append({'id': key, 'name': name, 'cell': i, 'food': food})
    return sheet, listing


def save(out):
    sheet, listing = build_items()
    sheet.save(out / 'items.png')
    json.dump({'cell': CELL, 'columns': COLUMNS, 'items': listing},
              open(out / 'items.json', 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
    return sheet


if __name__ == '__main__':
    img = save(b.OUT)
    preview = Image.new('RGBA', img.size, (60, 70, 90, 255))
    preview.alpha_composite(img)
    preview.save(b.PREVIEW / 'items.png')
    print(f'items {img.size}, {len(ITEMS)} items')
