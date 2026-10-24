# Колобок

A fairy-tale platformer: Kolobok rolls through the Russian tales to free the Firebird from Koschei.

## Скриншоты

| | |
|---|---|
| ![Дубовый луг: Дед даёт соль](docs/screenshots/ru_meadow_dialog.jpg) | ![Ведьмина поляна](docs/screenshots/ru_darkforest_glade.jpg) |
| ![Тронный зал Кощея](docs/screenshots/ru_throne_koschei.jpg) | ![Лягушачья заводь, телефон](docs/screenshots/phone_ru_reka.jpg) |

More in `docs/screenshots/`.

## Build

The libraries (SDL2, SDL_image, SDL_mixer, nlohmann_json) come from [Conan](https://conan.io), CMake and Ninja too.
A clean build is one script; the game lands in `build/<os>/<type>/` next to a copy of `assets/`.

### Windows

Needs Visual Studio 2022 or its free Build Tools with the C++ workload; the rest (git, python, conan)
the script installs with [scoop](https://scoop.sh).

```powershell
.\build.ps1                # Release: build\windows\Release\kolobok.exe
.\build.ps1 -Debug         # Debug:   build\windows\Debug\kolobok.exe
.\build.ps1 -Clean -Run    # from scratch, then start the game
```

### Linux (Debian/Ubuntu, WSL)

The script installs the compiler and the X11/sound headers with apt (asks for sudo) and Conan with pipx.
The first build compiles a few libraries from source and takes several minutes.

```bash
./build.sh                 # Release: build/linux/Release/kolobok
./build.sh --debug         # Debug:   build/linux/Debug/kolobok
./build.sh --clean --run   # from scratch, then start the game
```

### Android

See `docs/android.md` and `setup_android.ps1`; the project is in `android/`.

Release (package `dev.cogitor.kolobok`), from `android/`:

```
gradlew assembleRelease   # app/build/outputs/apk/release/app-release.apk
gradlew bundleRelease     # app/build/outputs/bundle/release/app-release.aab (Google Play)
```

Signing reads `android/keystore.properties` (not in git):

```
storeFile=C:/Users/<you>/.keystores/cogitor-release.jks
storePassword=...
keyAlias=kolobok
keyPassword=...
```

or the variables `KOLOBOK_STORE_FILE`, `KOLOBOK_STORE_PASSWORD`, `KOLOBOK_KEY_ALIAS`, `KOLOBOK_KEY_PASSWORD`.
Without them the release build is unsigned.

### Publish a release

Builds Windows, Linux (in WSL) and Android, packs `build\dist` and uploads it to the Cogitor packages on Gitea
(the generic package `kolobok`, linked to `cogitor-products`):

```powershell
setx GITEA_TOKEN "<token with write:package>"   # once
.\release.ps1 -Version 0.2                      # a new version every time: published ones can't be replaced
.\release.ps1 -Version 0.2 -NoUpload            # build and pack only
```

## Play

Arrows walk, Space jumps, Enter talks and uses, 1-6/Q/E pick a thing in the bag, F3 switches RU/EN,
F11 toggles fullscreen. `kolobok --list-quests` and `kolobok --quest <id>` jump to a quest (see `docs/scenario.md`).

On a normal start a dedicated title screen plays: friends from every tale gather, Kolobok
strolls and chats; ENTER starts the game on the oak meadow. `--no-title` skips it.

```text
kolobok --cutscene title                  # title splash only
kolobok --cutscene finale                 # Firebird flies, fireworks, then the feast card
kolobok --cutscene finale --shot 100 out.png --ticks 130   # screenshot mid-flight
```

The finale also plays when you open the Firebird's cage in the throne hall (`--quest kletka` with the lockpick).

A gamepad works too (Xbox layout): stick or D-pad walk, A jumps, X talks and uses, LB/RB cycle the bag,
Back switches RU/EN, Start asks to quit (A yes, B no); in the debug quest menu the D-pad moves, A jumps, B leaves.

`kolobok --pads` lists the sticks SDL sees and says which of them the game can drive — a pad in the
wrong mode (DirectInput instead of XInput) shows `controller=NO` there and stays silent in the game.
The mapping and the hot plug are tested without hardware: `.\build.ps1` then `bash tools/pad_test.sh`.

Stuck? The walkthrough, told as a fairy tale: [docs/walkthrough.md](docs/walkthrough.md) (Russian).

## Languages

The game speaks Russian; English is `assets/lang/en.json`. After changing any text run
`python3 tools/lang.py --missing` and translate what it lists.
