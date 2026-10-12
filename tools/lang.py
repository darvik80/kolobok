"""Collects every Russian text of the game into assets/lang/en.json and checks the translations.

The game shows the Russian text as is; for English it looks the very same text up in en.json,
so the keys are the Russian strings: texts of the maps, items and quests (assets/hd/*.json)
and the tr("...") literals of the C++ sources.

    python3 tools/lang.py            # add new texts (with empty translations), drop gone ones
    python3 tools/lang.py --missing  # also print the texts still without a translation
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'assets' / 'lang' / 'en.json'
CYRILLIC = re.compile('[А-Яа-яЁё]')
# tr("..."), the literal may hold escaped quotes
LITERAL = re.compile(r'\btr\(\s*"((?:[^"\\]|\\.)*)"')
# letters and signs the bitmap font has (Font.cpp), the rest is skipped on screen
FONT = re.compile(r"[^A-Za-z0-9 :;!\"?()=.,'\-+|{}]")


def texts_of(node, out):
    if isinstance(node, str):
        if CYRILLIC.search(node):
            out.add(node)
    elif isinstance(node, list):
        for x in node:
            texts_of(x, out)
    elif isinstance(node, dict):
        for x in node.values():
            texts_of(x, out)


def collect():
    found = set()
    for path in sorted((ROOT / 'assets' / 'hd').glob('*.json')):
        texts_of(json.loads(path.read_text(encoding='utf-8')), found)
    for path in sorted((ROOT / 'src').glob('*.cpp')):
        for m in LITERAL.finditer(path.read_text(encoding='utf-8')):
            found.add(m.group(1).replace('\\"', '"').replace('\\\\', '\\'))
    return found


def main():
    old = json.loads(OUT.read_text(encoding='utf-8')) if OUT.exists() else {}
    found = collect()
    table = {k: old.get(k, '') for k in sorted(found)}
    gone = sorted(set(old) - found)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(table, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')

    missing = [k for k, v in table.items() if not v]
    bad = []
    for k, v in table.items():
        if not v:
            continue
        if v.count('{}') != k.count('{}'):
            bad.append((k, v, 'a different number of {}'))
        elif FONT.search(v):
            bad.append((k, v, 'signs the font has no glyphs for: ' + ''.join(sorted(set(FONT.findall(v))))))
    print(f'{len(table)} texts, {len(missing)} without a translation, {len(gone)} dropped, {len(bad)} broken')
    for k, v, why in bad:
        print(f'BROKEN ({why}): {k!r} -> {v!r}')
    if '--missing' in sys.argv:
        for k in missing:
            print(json.dumps(k, ensure_ascii=False))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
