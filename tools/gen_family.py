"""Generates assets/images/family.png: Dizzy's family (the Yolkfolk) drawn on top of Dizzy's idle frames.

Layout: one row, each member takes two 25x22 frames (idle, wave), members in FAMILY order.
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / 'assets/images/dizzy.png'
DST = ROOT / 'assets/images/family.png'

W, H = 25, 22
KEY = (81, 162, 243)
RED = (176, 0, 0)
WHITE = (235, 235, 255)
DARK = (19, 19, 38)
EGG_DARKS = {(19, 19, 38), (58, 58, 78), (97, 97, 117)}

FAMILY = ['grand', 'daisy', 'denzil', 'dylan', 'dozy', 'dora']


class Frame:
    def __init__(self, img, dy):
        self.img = img
        self.px = img.load()
        self.dy = dy  # egg top offset (frame 1 is one pixel lower)

    def get(self, x, y):
        return self.px[x, y + self.dy]

    def put(self, x, y, c, only_bg=False, keep_red=True):
        y += self.dy
        if not (0 <= x < W and 0 <= y < H):
            return
        cur = self.px[x, y]
        if only_bg and cur != KEY:
            return
        if keep_red and cur == RED:
            return
        self.px[x, y] = c

    def hline(self, y, x0, x1, c, **kw):
        for x in range(x0, x1 + 1):
            self.put(x, y, c, **kw)

    def vline(self, x, y0, y1, c, **kw):
        for y in range(y0, y1 + 1):
            self.put(x, y, c, **kw)

    def recolor(self, src, dst):
        for y in range(H):
            for x in range(W):
                if self.px[x, y] == src:
                    self.px[x, y] = dst

    def shape(self, rows, fill, outline=DARK, **kw):
        """rows: {y: (x0, x1)}; outlines left/right ends and the bottom row."""
        ys = sorted(rows)
        for y in ys:
            x0, x1 = rows[y]
            self.hline(y, x0, x1, fill, **kw)
            self.put(x0, y, outline, **kw)
            self.put(x1, y, outline, **kw)
        x0, x1 = rows[ys[-1]]
        self.hline(ys[-1], x0, x1, outline, **kw)
        x0, x1 = rows[ys[0]]
        self.hline(ys[0], x0, x1, outline, **kw)


def grand(f: Frame):
    f.recolor(RED, (40, 120, 50))
    for y in range(9, 22):
        f.put(22, y, (120, 70, 25), only_bg=True, keep_red=False)
    f.put(21, 8, (120, 70, 25), only_bg=True, keep_red=False)
    f.put(22, 8, (120, 70, 25), only_bg=True, keep_red=False)
    beard = {10: (8, 15), 11: (7, 16), 12: (7, 16), 13: (7, 16), 14: (8, 15), 15: (9, 14), 16: (10, 13), 17: (11, 12)}
    f.shape(beard, (245, 245, 245), outline=(150, 150, 170), keep_red=False)
    for y, (x0, x1) in beard.items():
        if y > 11:
            f.put(x0 + 1, y, (200, 200, 215), keep_red=False)
    # bushy brows
    f.hline(3, 8, 10, (200, 200, 215))
    f.hline(3, 12, 14, (200, 200, 215))


def daisy(f: Frame):
    f.recolor(RED, (220, 60, 150))
    hair, shade = (250, 210, 60), (205, 150, 30)
    f.hline(0, 9, 15, hair)
    f.hline(1, 8, 16, hair)
    f.hline(2, 7, 9, hair)
    f.hline(2, 15, 17, hair)
    for y in range(2, 15):
        for x in (4, 5):
            f.put(x, y, shade if x == 4 else hair, keep_red=True)
        for x in (18, 19):
            f.put(x, y, shade if x == 19 else hair, keep_red=True)
    f.put(3, 14, shade)
    f.put(20, 14, shade)
    bow = (240, 80, 170)
    for x, y in [(15, 0), (17, 0), (15, 1), (16, 1), (17, 1), (15, 2), (17, 2)]:
        f.put(x + 1, y, bow, keep_red=False)
    f.put(17, 1, DARK, keep_red=False)
    # eyelashes
    f.put(8, 3, DARK)
    f.put(14, 3, DARK)


def denzil(f: Frame):
    f.recolor(RED, (40, 90, 220))
    hair = (70, 40, 20)
    f.hline(0, 9, 15, hair)
    f.hline(1, 8, 17, hair)
    f.hline(0, 16, 18, hair, only_bg=True)
    f.put(18, 1, hair, only_bg=True)
    glass, shine = (20, 20, 30), (130, 130, 190)
    for y in range(4, 7):
        f.hline(y, 7, 10, glass)
        f.hline(y, 12, 15, glass)
    f.hline(7, 8, 9, glass)
    f.hline(7, 13, 14, glass)
    f.put(11, 4, glass)
    f.put(8, 4, shine)
    f.put(13, 4, shine)
    # headphones band
    f.put(6, 3, (200, 200, 60))
    f.put(17, 3, (200, 200, 60))


def dylan(f: Frame):
    f.recolor(RED, (40, 150, 60))
    hair = (110, 70, 30)
    for y in range(2, 11):
        f.put(5, y, hair)
        f.put(6, y, hair)
        f.put(17, y, hair)
        f.put(18, y, hair)
    f.hline(0, 10, 14, hair)
    f.hline(1, 8, 16, hair)
    band = (230, 120, 30)
    f.hline(2, 7, 17, band)
    f.hline(3, 7, 17, (200, 80, 20))
    f.put(17, 1, (250, 120, 200))
    f.put(18, 2, (250, 120, 200))
    f.put(16, 2, (250, 120, 200))
    f.put(17, 3, (250, 120, 200))
    f.put(17, 2, (255, 230, 60))


def dozy(f: Frame):
    f.recolor(RED, (140, 70, 190))
    for y in range(3, 9):
        for x in range(7, 17):
            if f.get(x, y) in EGG_DARKS:
                f.put(x, y, WHITE)
    for x, y in [(8, 6), (10, 6), (9, 7), (12, 6), (14, 6), (13, 7)]:
        f.put(x, y, DARK)
    cap, stripe = (60, 90, 210), (240, 240, 240)
    f.hline(0, 9, 15, cap)
    f.hline(1, 8, 16, cap)
    f.hline(2, 7, 17, stripe)
    f.hline(0, 5, 8, cap, only_bg=True)
    f.hline(1, 4, 7, cap, only_bg=True)
    f.put(4, 2, cap, only_bg=True)
    f.put(3, 3, cap, only_bg=True)
    f.put(2, 3, stripe, only_bg=True)
    f.put(2, 4, stripe, only_bg=True)
    f.put(3, 4, stripe, only_bg=True)


def dora(f: Frame):
    f.recolor(RED, (235, 130, 30))
    hair, shade = (170, 60, 40), (120, 40, 25)
    f.hline(0, 9, 15, hair)
    f.hline(1, 8, 16, hair)
    f.hline(2, 7, 9, hair)
    f.hline(2, 15, 17, hair)
    for x, y in [(3, 1), (4, 1), (3, 2), (4, 2), (5, 2), (19, 1), (20, 1), (18, 2), (19, 2), (20, 2)]:
        f.put(x, y, shade, only_bg=True)
    f.put(6, 2, (250, 220, 60))
    f.put(18, 3, (250, 220, 60))
    # rosy cheeks
    f.put(8, 9, (240, 150, 160))
    f.put(15, 9, (240, 150, 160))


DRAW = {'grand': grand, 'daisy': daisy, 'denzil': denzil, 'dylan': dylan, 'dozy': dozy, 'dora': dora}


def main():
    src = Image.open(SRC).convert('RGB')
    out = Image.new('RGB', (W * 2 * len(FAMILY), H), KEY)
    for m, name in enumerate(FAMILY):
        for fr in (0, 1):
            img = src.crop((fr * W, 0, fr * W + W, H))
            DRAW[name](Frame(img, fr))
            out.paste(img, ((m * 2 + fr) * W, 0))
    out.save(DST)
    print('written', DST)


if __name__ == '__main__':
    main()
