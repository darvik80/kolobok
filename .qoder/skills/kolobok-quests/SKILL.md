---
name: kolobok-quests
description: Adds or changes quests, dialogues, NPC lines, items to give or find, locked doors and signs in the Kolobok game, all data-driven through tools/quests.py. Use when the user asks for a new quest, task, puzzle, dialogue, NPC text, hint, sign or wants to change the story (квест, задание, диалог, реплика, подсказка, табличка, сценарий).
---

# Quests of Kolobok

The story is data: `tools/quests.py` adds quest objects to the `Items` layer of the screens
built by `regions.py` / `halloween.py`; `src/Quest.cpp` runs them. Design doc: `docs/scenario.md`
(status table + start table), player walkthrough: `docs/walkthrough.md`.

## Objects (methods of `Level` in quests.py)

| Call | Meaning |
|---|---|
| `q.item('krupa', x, feet, show=cond)` | item lying on the ground, ENTER picks it up |
| `q.use(id, x0, y0, x1, y1, **props)` | an ENTER spot: give / use / craft / say a spell / read |
| `q.prop(item, x, y, w, h, solid=, show=)` | a big picture of an item, may be a wall |
| `q.wall(x, y, w, h, show=)` | invisible wall (turnip leaves, a sleeping dragon) |
| `q.npc(key, x0, x1, feet, showIf=, text2If=, text2=)` | a person from `people.PEOPLE` |
| `q.patch('Имя', showIf=, peaceIf=, text2If=, text2=)` | change a person already on the screen |
| `q.add('qdoor', ..., target=, requires=, who=, locked=)` | door that opens by a flag |
| `q.loop(edge, unless, target, spawn, who, text)` | screen edge leading back (the Leshy) |
| `around(x, w)` | use-rect around a standing character at x |

`use` props: `needs` (items taken from the bag, comma list), `keeps` (must be carried, not taken),
`coins`, `requires` (flags), `gives` (items), `flag` (default = id), `say` (Kolobok's words),
`who` (speaker), `text` (before), `done` (when it happens), `after` (later), `repeat=True`,
`notice` (condition: a bobbing "!" over the spot, for signs), `win=True` (the feast).

Conditions: `"a,!b,@item"` = flag a and not flag b and item in the bag; `"a|b"` = either.
Texts: lines separated by `|`, keep them short; quotes in Russian «» are not in the font - use plain words.

## Add a quest

1. Write the objects in the screen function of `quests.py` (add the screen to `apply()`'s `lay` if new).
   Reuse items from `tools/items.py` `ITEMS`; a new item needs art (`kolobok-art` skill).
2. Register it in `QUESTS` (order = story order, used by the F2 menu and `--quest`):
   `(id, 'Название', screen, start_x, give_items, coins, requires_flags, sets_flags, done_condition)`.
   A jump to a quest sets the flags of all earlier ones and gives `give_items`.
   Start x must not be inside a door rect (ENTER would leave the screen).
3. Translate: `python tools/lang.py --missing` -> add every new Russian text (also `who` names) to
   `assets/lang/en.json`; must end with `0 without a translation, 0 broken`.
4. Rebuild assets: `python tools/build_world.py` (writes `assets/hd/quests.json` and the screens).
5. Update `docs/scenario.md` (status row, start row) and `docs/walkthrough.md` if the route changes.

## Test with the autopilot

```bash
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./kolobok --quest <id> \
    --keys '10:R,40:-,45:E,46:-' --ticks 200
```

- `tick:KEYS` holds the keys until the next entry, `-` releases everything: `L`, `R`, `J` (jump),
  `E` (ENTER), `1`-`6` (slot), `M` (F2 menu, then U/D/E), `X` (quit prompt).
- Extras: `--give a,b`, `--flag a,b`, `--coins N`, `--energy N`, `--lang en`, `--trace`.
- The last line `quest bag=... flags=... deaths= won=` shows whether the quest's flag got set.
- Hold ENTER (~0.5 s) on an empty spot to put the selected item down; a tap does not throw.
