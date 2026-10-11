import sys
sys.path.insert(0, 'tools')
import build_world as b
from PIL import Image

d = b.grid_pick(b.key_out(b.raw('darkforest_tiles_raw.jpg')), 8, 8)
m = b.grid_pick(b.key_out(b.raw('mountain_tiles_raw.jpg')), 8, 8)
f = b.grid_pick(b.key_out(b.raw('forest_tiles_raw.jpg')), 8, 8)
k = b.S / 2


def blk(img, s):
    return b.on_tiles(b.scaled(img, s * k))


owl = b.owl_frames(blk(d[3, 0], 0.45))
goat = b.goat_frames(blk(m[3, 4], 0.5))
mush = b.wobble(blk(f[5, 4], 0.4))
rows = [[owl[0], owl[6], owl[10], owl[15]], [goat[0], goat[9], goat[11], goat[13]], mush[:4],
        b.leaf_frames()[:8]]
W = max(sum(i.width + 8 for i in r) for r in rows)
H = sum(max(i.height for i in r) + 8 for r in rows)
out = Image.new('RGBA', (W, H), (60, 80, 70, 255))
y = 0
for r in rows:
    x = 0
    for i in r:
        out.alpha_composite(i, (x, y))
        x += i.width + 8
    y += max(i.height for i in r) + 8
out = out.crop((0, 0, out.width, 230)).resize((out.width * 4, 230 * 4), Image.NEAREST)
out.save('tmp_view/anim_check.png')
