---
name: kolobok-art
description: Draws and wires new art into the Kolobok game - characters (NPC, enemies), animals, bag items, props and tiles, backdrops - from a generated picture through art/hd_src and tools/build_world.py to the sprite sheets in assets/hd. Use when the user asks for a new sprite, character, animal, item, prop, tile, background or animation (спрайт, персонаж, зверь, предмет, пропс, задник, анимация, перерисовать).
---

# Art of Kolobok

The hero is Kolobok, the world is Russian fairy tales. No Dizzy characters or names anywhere.

## Pipeline

```
picture (2x2 grid of objects on #FF00FF) -> art/hd_src/<name>.jpg
  -> tools/*.py cut it (key_out, grid_cells) and place it on a sheet
  -> python tools/build_world.py -> assets/hd/*.png + *.json
```

Sources are never edited in assets/hd directly. `raw(name)` reads `art/hd_src` first, then `art/raw`.

## Generating a picture

- Use the image generation tool available (Cursor: `GenerateImage`, saves into the Cursor project
  folder `...\.cursor\projects\d-Projects-cpp-dizzy\assets\` - copy the file into `art/hd_src/`).
  Without such a tool, ask the user for the picture.
- Reference for style: `art/hd_src/ref_hero.png`; for redrawing props `ref_<part>.png` (`python tools/hd_refs.py`).
- Prompt essentials: a 2x2 grid, one object centred in each quarter with wide empty margins; plain
  solid magenta `#FF00FF` background; no shadows, text or grid lines; no pink/magenta inside objects;
  "crisp painted 2D game art, thin dark outline, same painting style as the reference";
  "NOT pixel art: no pixels, no dithering, no stair-step edges".
- Facing: villains look LEFT, friends at the viewer, animals as the `flip` flag in `critter_cell` expects.
- Don't paint branches/ground into animated animals (they get mirrored) - make props separately.

## Backdrops

16:9 painting `art/hd_src/bg_<screen>.jpg`, cut to 8:3 by `regions.painting`. A backdrop is static:
no torches, fire, candles, lanterns, lit windows, glowing moon, waterfalls, flags, smoke - say so in the
prompt. Light and motion are props (`packer.light`, `add_anim`) placed over it.

## Where each kind goes

| Kind | Register in | Sheet |
|---|---|---|
| bag item / quest prop icon | `tools/items.py` `ITEMS`: `id: (picture, row, col, 'Имя', energy)` from `art/hd_src/items_<x>.jpg` | `items.png` |
| character (friend, enemy) | `tools/people.py` `PEOPLE`: `src=(picture, row, col)`, `height`, `mode` (stand/patrol/fly/sleep/teleport), `name`, `text`, `hostile`, `facing`, `blink`, `heal` | `people.png`, 64x48 world px cells |
| animal | `build_world.CRITTERS` (mode/moving/frameMs/speed/react/burst) + its cell in `build_critters` | `critters.png`, 32x24 cells |
| tile / scenery block | `build_tileset`: `packer.add(name, img)`, animated `add_anim`, lit `packer.light`; HD redraws via `HD_PARTS` (file -> 4 cells) | `tiles.png` |
| hero, fx | `build_hero`, `build_fx` | `hero.png`, `fx.png` |

Then place it on a screen: `m.person(...)`, `m.critter(...)`, `m.block(...)` (`kolobok-screens` skill),
or as a quest item/prop (`kolobok-quests` skill).

## Scale and cutting

- `S = 3` texels per world pixel (`px(world)`), tile `T = 48` texels = 16 world px.
- `key_out(img)` removes the magenta background and its pink fringe.
- `grid_cells(img, 2, 2)` keeps everything in a quarter (sparks, halos); `grid_pick` only the biggest piece.
- Size with `fit_height(sprite, px(h))` / `fit_width`; `shrink` sharpens and binarises alpha.

## Animation from one picture

`squash` (breathing, bounce), `move_part` (head, muzzle), `sprite.rotate`, ready cycles
`jump_frames`, `sway`, `wobble`; blinking `people.eyes` + `people.blink`, animals `close_eyes`.
Give room above before moving parts up (`room` in `people.build_people`).

## Names and translation

Every Russian name or line (item names, `name`, `text`) needs an English entry:
`python tools/lang.py --missing`, add to `assets/lang/en.json`. The bitmap font has A-Z, digits and
`: ; ! " ? ( ) = . , ' - +` only - no other symbols in English texts.

## Check

`python tools/build_world.py`, then look at `tmp_view/people.png`, `tmp_view/world_<screen>.png`;
one in-game screenshot at most (see `kolobok-build-test`). Sounds/music: CC0 only, credit in
`assets/sfx/CREDITS.txt`.
