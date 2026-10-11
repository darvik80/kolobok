"""Reference pictures for redrawing props at high resolution: four old cells of a sheet side by side
(art/hd_src/ref_<part>.png), and labelled contact sheets of the cells (tmp_view/cells_<sheet>.png).

    python tools/hd_refs.py
"""
from PIL import Image, ImageDraw

import build_world as b

SHEETS = {'forest': 'forest_tiles_raw.jpg', 'dark': 'darkforest_tiles_raw.jpg',
          'mountain': 'mountain_tiles_raw.jpg', 'castle': 'castle_tiles_raw.jpg'}
REF = 256


def picture(cell):
    """The cell on magenta, fitted into REF x REF."""
    k = (REF * 0.8) / max(cell.size)
    s = cell.resize((max(1, round(cell.width * k)), max(1, round(cell.height * k))), Image.LANCZOS)
    out = Image.new('RGB', (REF, REF), (255, 0, 255))
    out.paste(s, ((REF - s.width) // 2, (REF - s.height) // 2), s)
    return out


def main():
    b.HD_SRC.mkdir(parents=True, exist_ok=True)
    for name, raw_name in SHEETS.items():
        cells = b.grid_pick(b.key_out(b.raw(raw_name)), 8, 8)
        used = [k for part, keys in b.HD_PARTS.get(name, []) for k in keys if k]
        sheet = Image.new('RGB', (8 * 130, ((len(used) + 7) // 8) * 150), (40, 40, 40))
        d = ImageDraw.Draw(sheet)
        for i, key in enumerate(used):
            p = picture(cells[key]).resize((128, 128))
            sheet.paste(p, ((i % 8) * 130, (i // 8) * 150))
            d.text(((i % 8) * 130 + 4, (i // 8) * 150 + 132), str(key), fill=(255, 255, 255))
        sheet.save(b.PREVIEW / f'cells_{name}.png')
        for part, keys in b.HD_PARTS.get(name, []):
            ref = Image.new('RGB', (2 * REF, 2 * REF), (255, 0, 255))
            for i, key in enumerate(keys):
                if key:
                    ref.paste(picture(cells[key]), ((i % 2) * REF, (i // 2) * REF))
            ref.save(b.HD_SRC / ('ref_' + part.rsplit('.', 1)[0] + '.png'))


if __name__ == '__main__':
    main()
