from PIL import Image, ImageDraw

T = 'tmp_view/'
VIEW_Y = 40


def world_crop(path, hx, hy, x0, x1, y0, y1, scale):
    im = Image.open(path).convert('RGB')
    box = (int(x0 * scale), int((y0 + VIEW_Y) * scale), int(x1 * scale), int((y1 + VIEW_Y) * scale))
    return im.crop(box)


# Sheet 1
items = []
for n in (1, 2, 3):
    items.append((f'd_water{n}.png', 400, 200))
for n in (1, 2, 3, 4):
    items.append((f'd_fire{n}.png', 537, 186))
for n in (1, 2, 3):
    items.append((f'd_spikes{n}.png', 562, 186))

crops = []
for name, hx, hy in items:
    c = world_crop(T + name, hx, hy, hx - 30, hx + 60, hy - 30, hy + 40, 2)
    c = c.resize((c.width * 3, c.height * 3), Image.NEAREST)
    crops.append((name, c))

gap, label_h, per_row = 8, 14, 4
cw = max(c.width for _, c in crops)
ch = max(c.height for _, c in crops)
rows = (len(crops) + per_row - 1) // per_row
sheet = Image.new('RGB', (gap + per_row * (cw + gap), gap + rows * (ch + label_h + gap)), (24, 24, 28))
d = ImageDraw.Draw(sheet)
for i, (name, c) in enumerate(crops):
    x = gap + (i % per_row) * (cw + gap)
    y = gap + (i // per_row) * (ch + label_h + gap)
    d.text((x, y), name, fill=(255, 255, 255))
    sheet.paste(c, (x, y + label_h))
sheet.save(T + 'deaths_sheet.png')
print('deaths_sheet.png', sheet.size, 'crop', crops[0][1].size)

# Sheet 2
c = world_crop(T + 'd_fire_1080.png', 0, 0, 500, 620, 150, 230, 3)
c = c.resize((c.width * 2, c.height * 2), Image.NEAREST)
c.save(T + 'd_1080_crop.png')
print('d_1080_crop.png', c.size)

# Sheet 3
hero = Image.open('assets/hd/hero.png').convert('RGBA')
print('hero.png', hero.size)
fw, fh = 96, 72
strip = Image.new('RGBA', (hero.width, 2 * fh), (127, 184, 232, 255))
for i, r in enumerate((4, 8)):
    strip.alpha_composite(hero.crop((0, r * fh, hero.width, (r + 1) * fh)), (0, i * fh))
strip = strip.resize((strip.width * 2, strip.height * 2), Image.NEAREST).convert('RGB')
strip.save(T + 'hero_burn.png')
print('hero_burn.png', strip.size)
