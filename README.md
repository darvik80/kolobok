# Kolobok

**English** · [Русский](README.ru.md) · [![build](https://github.com/darvik80/kolobok/actions/workflows/ci.yml/badge.svg)](https://github.com/darvik80/kolobok/actions/workflows/ci.yml)

[![Kolobok — a fairy-tale platformer](docs/screenshots/en_title.jpg)](https://play.google.com/store/apps/details?id=dev.cogitor.kolobok)

[Google Play](https://play.google.com/store/apps/details?id=dev.cogitor.kolobok) · [cogitor.dev/kolobok](https://cogitor.dev/kolobok) · [The whole tale, retold](https://cogitor.dev/blog/kolobok-walkthrough)

Kolobok is a painted platformer that retells the Russian folk tales as one continuous adventure. The gingerbread runaway rolls out of Grandma's oven into a world where every tale is a puzzle: the soldier really does cook porridge from an axe, the hut on chicken legs turns only for the right word, and Koschei's death lies in a needle, the needle in an egg, the egg in a duck. The journey starts on the oak meadow, crosses the dark forest, the snowy pass and the haunted pumpkin fields, and ends in the throne hall, where freeing the Firebird lets the night recede from the Thrice-Tenth Kingdom and brings Grandpa and Granny's feast to all good folk. The game runs on Windows, Linux and Android, speaks Russian natively, and has a complete English translation.

## A tale you can walk through

The adventure takes eighteen screens laid out left to right, from the oak meadow to Koschei's hall. Twenty-eight quests retell the familiar plots — the turnip, the pike, the geese, Baba Yaga's hut, the princess frog, the firebird — and each one is solved with items found or earned in the others, never with a key hidden behind a random wall. There are 193 gold coins to collect, and gathering every one of them unlocks a second ending at the feast. Nothing is timed and nothing is lost: the game saves progress locally after every screen, so a stolen minute on the phone is still a minute of the tale.

## Screenshots

| | |
|---|---|
| ![Grandpa gives the salt](docs/screenshots/en_meadow_dialog.jpg) | ![Baba Yaga's hut on chicken legs](docs/screenshots/en_izba.jpg) |
| ![The frog princess and the river](docs/screenshots/en_reka.jpg) | ![Koschei's throne hall](docs/screenshots/en_throne.jpg) |
| ![The feast after the Firebird is free](docs/screenshots/en_finale.jpg) | ![The built-in story reader](docs/screenshots/en_story.jpg) |

On a phone the same world is drawn for a small landscape screen, with on-screen buttons and the bag within thumb reach:

| | | |
|---|---|---|
| ![Phone: the oak meadow](docs/screenshots/phone_en_meadow_dialog.jpg) | ![Phone: the haunted swamp](docs/screenshots/phone_en_boloto.jpg) | ![Phone: the throne hall](docs/screenshots/phone_en_throne_koschei.jpg) |

## How to play

On a keyboard, the arrows walk, Space jumps and Enter talks and uses. Holding Enter puts the selected thing down, while a short tap never drops it, so a conversation with Grandpa cannot cost you the salt by accident; a small indicator under the bag shows the hold filling up. Keys 1–6 or Q/E choose a slot in the six-cell bag, M toggles the music, F3 switches Russian and English, and F11 toggles fullscreen. An Xbox-style gamepad works the same way: stick or D-pad walks, A jumps, X talks and uses, LB/RB cycle the bag, Back switches the language and Start asks whether to quit. On Android the HUD itself is the controller: walk arrows on the left, jump and talk on the right, the six-slot bag in the top bar, and the system Back button opens the pause menu instead of leaving the game.

The pause menu holds Continue, the story reader, feedback, an explicit save, a new game and quit. The story reader is the game's hint book: it retells every chapter as a fairy tale, and reading ahead is the honest way to learn why the soldier wants salt or what Koschei fears. When the Firebird is free, the victory card waits for a tap, Enter, Space, Escape, a gamepad button or the Android Back key, and then lets you walk back into the world; Grandpa's feast also offers the gold hunt if you have not yet found all 193 coins.

## The story, in full

If a puzzle does not give way, the complete walkthrough is told as a fairy tale in [docs/walkthrough.md](docs/walkthrough.md) and on the website as [Kolobok, the whole tale](https://cogitor.dev/blog/kolobok-walkthrough). The quest table with every requirement, reward and flag lives in [docs/scenario.md](docs/scenario.md).

## Build from source

The game is C++20 on SDL3, and Conan provides SDL3, SDL3_image, SDL3_mixer and nlohmann_json together with CMake and Ninja. Every platform has a single script that installs what is missing, builds, and leaves the executable next to a copy of `assets/` in `build/<os>/<type>/`.

Windows needs Visual Studio 2022 or its free Build Tools with the C++ workload; git, python and conan come from [scoop](https://scoop.sh) on demand.

```powershell
.\build.ps1                # Release: build\windows\Release\kolobok.exe
.\build.ps1 -Debug         # Debug:   build\windows\Debug\kolobok.exe
.\build.ps1 -Clean -Run    # from scratch, then start the game
```

On Debian or Ubuntu, including WSL, the script installs the compiler and the X11 and sound headers with apt and Conan with pipx; the first build compiles a few libraries from source and takes several minutes.

```bash
./build.sh                 # Release: build/linux/Release/kolobok
./build.sh --debug         # Debug:   build/linux/Debug/kolobok
./build.sh --clean --run   # from scratch, then start the game
```

The Android project in `android/` wraps the same native code for the package `dev.cogitor.kolobok`; [docs/android.md](docs/android.md) and `setup_android.ps1` cover the SDK side. From `android/`:

```text
gradlew assembleRelease   # app/build/outputs/apk/release/app-release.apk
gradlew bundleRelease     # app/build/outputs/bundle/release/app-release.aab (Google Play)
```

Signing reads `android/keystore.properties`, which stays out of git, or the `KOLOBOK_STORE_FILE`, `KOLOBOK_STORE_PASSWORD`, `KOLOBOK_KEY_ALIAS` and `KOLOBOK_KEY_PASSWORD` variables; without them the release build is unsigned.

### Continuous integration and releases

Every push to `master` and every pull request builds all three platforms on GitHub Actions. Linux and Windows go through the same scripts described above, and the Android project produces a release APK and an AAB signed with the upload key from repository secrets, with its SDL sources cloned at the pinned tags because they stay out of the repository. Pull requests from forks get no secrets and therefore an unsigned build. Each run also checks that the English translation is complete and that the headless autopilot can open a dialogue on the oak meadow, and that a signing key, when present, really signed the APK; the executables, the APK and the AAB are kept as artifacts on the run page.

A tag such as `v1.0.0` turns the same build into a release. The workflow packs `kolobok-<version>-windows-x64.zip` and `kolobok-<version>-linux-x64.tar.gz`, attaches the signed `kolobok-<version>-android.apk` and `.aab` next to them, and publishes the result with generated notes to [GitHub Releases](https://github.com/darvik80/kolobok/releases); the AAB is what goes to Google Play. On a workstation, `release.ps1 -NoUpload` builds all three platforms and leaves the same archives in `build\dist`.

## Project structure

The C++ sources in `src/` are small and named after what they do: `Game.cpp` owns the loop, the autopilot and the CLI, `ScreenManager.cpp` orders the eighteen screens, and `Player`, `Npc`, `Critter`, `Quest` and `GameMap` build the world. `Cutscene.cpp` plays the title demo and the finale, `Overlay.cpp` draws the boot, pause, quit, story and feedback panels, and `Save.cpp` keeps the single local save with its screen, position, coins, energy, bag and flags. Rendering goes through `Texture`, `TileSet`, `AnimationSprite` and a bitmap `Font`; `Audio` and `Ambience` handle music and sound, `Gamepad` maps pads, and `Lang` plus `assets/lang/en.json` carry the translation.

The maps and sprite sheets in `assets/hd/` are generated, never edited by hand: the Python tools in `tools/` describe the world (`build_world.py`, `regions.py`), the people and creatures (`people.py`), the items (`items.py`), the Halloween region (`halloween.py`) and the quests themselves (`quests.py`), while `lang.py` checks the translation and `package.py` packs the release archives. The painted originals live in `art/hd_src/`, the story reader reads `assets/story/ru.md` and `assets/story/en.md`, and `fastlane/` keeps the Google Play listing and changelogs.

## Testing

There is no manual clicking in CI: the game runs headless through an autopilot. `SDL_VIDEODRIVER=offscreen` with `SDL_AUDIODRIVER=dummy` lets it render into a file, `--quest` jumps straight to any quest from `--list-quests`, `--keys 'tick:KEYS'` presses L, R, J, E, digits and menu keys on a fixed tick, and `--shot`, `--ticks` and `--trace` capture frames and the quest state. A dialogue and a frame come out of one command:

```bash
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy \
  ./build/linux/Release/kolobok --window 1920 1080 \
  --quest kasha --pos 238 186 --keys '30:E' \
  --shot 70 tmp_view/dialog.png --ticks 71
```

Text is checked with `python tools/lang.py --missing`, which must report nothing missing and nothing broken after any new line. The Android build is tested on an emulator through adb, including the Back button, touch controls, saves and the victory card, and `kolobok --pads` lists the sticks SDL sees so a gamepad that stays silent can be diagnosed without hardware.

## Languages

Russian is the source language; every line lives in the C++ sources behind `tr()` and is translated in `assets/lang/en.json`. The story reader has its own bilingual text in `assets/story/`. F3 or the RU/EN button in the HUD switches the language at runtime, and the choice is remembered.

## Links

The game is on [Google Play](https://play.google.com/store/apps/details?id=dev.cogitor.kolobok); the site tells more at [cogitor.dev/kolobok](https://cogitor.dev/kolobok), and the full walkthrough is published as [a fairy tale](https://cogitor.dev/blog/kolobok-walkthrough). Questions and feedback are welcome through [cogitor.dev/contact](https://cogitor.dev/contact). Desktop builds are made by [GitHub Actions](https://github.com/darvik80/kolobok/actions) and tagged archives live in [GitHub Releases](https://github.com/darvik80/kolobok/releases), while the sound and library credits are listed in [assets/LICENSES.txt](assets/LICENSES.txt).

## License

Distributed under the [Business Source License 1.1](LICENSE): free to use, modify and share for noncommercial purposes; four years after each release the version converts to Apache 2.0. Commercial use requires a commercial license from Cogitor: [cogitor.dev/contact](https://cogitor.dev/contact).
