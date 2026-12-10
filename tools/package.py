"""Release archives of the built game into build/dist:

    python tools/package.py 0.2

kolobok-<version>-windows-x64.zip, -linux-x64.tar.gz (the executable keeps its x bit), -android.apk and .aab.
Expects build/windows/Release and build/linux/Release to be built; the Android release outputs are added when present.
"""
import shutil
import sys
import tarfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'build' / 'dist'


def main(version):
    if OUT.exists():
        shutil.rmtree(OUT)
    OUT.mkdir(parents=True)
    assets = sorted(p for p in (ROOT / 'assets').rglob('*') if p.is_file())
    docs = [ROOT / 'README.md', ROOT / 'README.ru.md', ROOT / 'docs' / 'walkthrough.md']
    base = f'kolobok-{version}'

    with zipfile.ZipFile(OUT / f'{base}-windows-x64.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.write(ROOT / 'build/windows/Release/kolobok.exe', f'{base}/kolobok.exe')
        for p in assets:
            z.write(p, f'{base}/assets/{p.relative_to(ROOT / "assets").as_posix()}')
        for p in docs:
            z.write(p, f'{base}/{p.name}')

    with tarfile.open(OUT / f'{base}-linux-x64.tar.gz', 'w:gz', compresslevel=9) as t:
        def add(src, name, mode):
            info = t.gettarinfo(str(src), name)
            info.mode, info.uid, info.gid, info.uname, info.gname = mode, 0, 0, '', ''
            with open(src, 'rb') as f:
                t.addfile(info, f)
        add(ROOT / 'build/linux/Release/kolobok', f'{base}/kolobok', 0o755)
        for p in assets:
            add(p, f'{base}/assets/{p.relative_to(ROOT / "assets").as_posix()}', 0o644)
        for p in docs:
            add(p, f'{base}/{p.name}', 0o644)

    outs = ROOT / 'android/app/build/outputs'
    for name, src in (('android.apk', 'apk/release/app-release.apk'),
                      ('android.aab', 'bundle/release/app-release.aab')):
        if (outs / src).exists():
            shutil.copy2(outs / src, OUT / f'{base}-{name}')

    for p in sorted(OUT.iterdir()):
        print(f'{p.name}  {p.stat().st_size / 2 ** 20:.1f} MB')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
