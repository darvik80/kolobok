from PIL import Image, ImageDraw, ImageStat

T = 'tmp_view/'
VIEW_Y = 40


def crop(name, scale, x0, x1, y0, y1):
    im = Image.open(T + name).convert('RGB')
    c = im.crop((x0 * scale, (y0 + VIEW_Y) * scale, x1 * scale, (y1 + VIEW_Y) * scale))
    k = max(1, round(600 / c.width))
    return c.resize((c.width * k, c.height * k), Image.NEAREST)


specs = [
    ('s_meadow_a.png', 3, 380, 600, 140, 230),
    ('s_meadow_b.png', 3, 380, 600, 140, 230),
    ('s_castle.png', 2, 120, 200, 170, 240),
    ('s_castle.png', 2, 540, 640, 160, 230),
    ('s_mount.png', 3, 100, 160, 170, 230),
    ('s_mount.png', 3, 500, 560, 170, 230),
]
crops = []
for s in specs:
    c = crop(*s)
    label = f'{s[0]} x{s[2]}..{s[3]} y{s[4]}..{s[5]}'
    crops.append((label, c))
    print(label, c.size)

gap, label_h, per_row = 8, 14, 2
cw = max(c.width for _, c in crops)
ch = max(c.height for _, c in crops)
rows = (len(crops) + per_row - 1) // per_row
sheet = Image.new('RGB', (gap + per_row * (cw + gap), gap + rows * (ch + label_h + gap)), (24, 24, 28))
d = ImageDraw.Draw(sheet)
for i, (label, c) in enumerate(crops):
    x = gap + (i % per_row) * (cw + gap)
    y = gap + (i // per_row) * (ch + label_h + gap)
    d.text((x, y), label, fill=(255, 255, 255))
    sheet.paste(c, (x, y + label_h))
sheet.save(T + 's_crops.png')
print('s_crops.png', sheet.size)

for name in ('s_meadow_a.png', 's_meadow_b.png', 's_castle.png', 's_mount.png'):
    im = Image.open(T + name).convert('RGB')
    st = ImageStat.Stat(im)
    print(name, im.size, 'mean RGB', [round(v, 1) for v in st.mean], 'extrema', im.getextrema())
