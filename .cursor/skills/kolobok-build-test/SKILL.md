---
name: kolobok-build-test
description: Builds, runs headless, screenshots, translates and publishes the Kolobok game (Windows, Linux/WSL, Android) - build.ps1, build.sh, gradle, the autopilot flags, tools/lang.py, release.ps1 to the Cogitor Gitea packages. Use after changing code or assets, to verify a change, take a screenshot, build a release or publish a version (собрать, проверить, скриншот, релиз, опубликовать).
---

# Build, test, release

## Build

| Target | Command | Output |
|---|---|---|
| assets | `python tools/build_world.py` | `assets/hd/*` (+ previews in `tmp_view/`) |
| Windows | `.\build.ps1` (`-Debug`, `-Clean`, `-Run`) | `build/windows/Release/kolobok.exe` |
| Linux | `./build.sh` (WSL: `wsl --cd <repo> -e bash -lc ./build.sh`) | `build/linux/Release/kolobok` |
| WSL dev | `cmake --build cmake-build-wsl` | `cmake-build-wsl/kolobok` |
| Android | in `android/`: `gradlew assembleDebug` / `assembleRelease bundleRelease` | `app/build/outputs/...` |

- Libraries come from Conan (`conanfile.py`), C++20, SDL2.
- The build copies `assets/` next to the executable only when it relinks; after an assets-only change
  copy `assets/` into the build folder yourself or touch a source.
- Shell scripts run in WSL need LF: `sed -i 's/\r$//' file.sh`.

## Run headless (autopilot)

```bash
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy kolobok \
    --window 1920 1080 --screen meadow --pos 172 186 \
    --keys '10:R,40:E,41:-' --shot 60 tmp_view/shot.png --ticks 61
```

`--keys 'tick:KEYS,...'` (L R J E 1-6 M X, `-` releases), `--quest <id>` / `--list-quests`,
`--debug` (F2 quest menu in release), `--lang ru|en`, `--view-h 288 --touch` (phone layout), `--give`,
`--flag`, `--coins`, `--energy`, `--trace`. Output ends with `done tick=... dead=` and
`quest bag=... flags=... deaths= won=`.

Screenshots: keep them few (the user asked not to overdo it) and use a new file name each time.
Demo shots live in `docs/screenshots/` and `fastlane/metadata/android/*/images/`.

## Languages

Russian text is the key, English in `assets/lang/en.json`. After any new text:
`python tools/lang.py --missing` must report 0 missing and 0 broken. C++ literals go through
`tr("...")` / `lang::format(tr("... {} ..."), {...})`.

## Release

```powershell
.\release.ps1 -Version 0.3            # builds all, packs build/dist, uploads to Gitea, links cogitor-products
.\release.ps1 -Version 0.3 -NoUpload  # build and pack only
```

- Needs `GITEA_TOKEN` (user env, scope write:package) and `android/keystore.properties`
  (never commit it or `*.jks`).
- A published version can't be replaced - always a new number; the script bumps versionName/versionCode.
- Package page: `https://gitea.darvik.synology.me:8443/Cogitor/-/packages/generic/kolobok/<version>`.
- Commit the bumped `android/app/build.gradle` and tag `v<version>`.
