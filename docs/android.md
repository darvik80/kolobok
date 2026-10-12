# Колобок на Android: план сборки и запуска

Документ — только план. Номера строк сняты с текущего состояния `src/` (12.10.2026); в `src/` параллельно идут правки
(диалоги NPC, ENTER), поэтому строки могут сдвинуться — ориентируйтесь на имена функций.

## 0. Что есть сейчас (по коду)

### Сборка
- `CMakeLists.txt:7-10` — все зависимости через `find_package` (SDL2, SDL2_image, SDL2_mixer, nlohmann_json), т.е.
  только системные пакеты; ничего не вендорено.
- `CMakeLists.txt:12-16` — одна цель `add_executable(dizzy ...)` из `file(GLOB src/*.cpp)`.
- `CMakeLists.txt:18` — `target_link_libraries(${PROJECT_NAME} ...)`, имя цели жёстко = имя проекта.
- `CMakeLists.txt:25-30` — POST_BUILD копирует `assets/` рядом с бинарником, игра читает ассеты по относительному
  пути от текущей директории.
- Во всех исходниках заголовки подключаются как `<SDL2/SDL.h>`, `<SDL2/SDL_image.h>`, `<SDL2/SDL_mixer.h>`
  (12 файлов). Это важно: при сборке SDL_image/SDL_mixer из исходников их заголовки лежат **не** в `SDL2/`.
- `std::filesystem` нигде не используется.
- Мусор в репозитории: в `git status` есть неотслеживаемые файлы с обратным слэшем в имени (`src\GameMap.cpp`,
  `src\Quest.cpp`, `assets\hd\quests.json` …) — это файлы в корне, созданные из WSL. На Windows-чекауте
  (Android Studio) они ломают git/IDE. Убрать до начала работ (решение за владельцем, см. раздел 11).

### Файловый ввод-вывод
| Место | Что | Работает ли на Android |
|---|---|---|
| `GameMap.cpp:37` `GameMap::load` | `std::ifstream` карты экрана | **нет** |
| `GameMap.cpp:103` `GameMap::load` | `std::ifstream` тайлсета `assets/hd/tiles.json` (и парсинг без try/catch, стр. 109) | **нет** |
| `Quest.cpp:111` `QuestState::loadCatalog` | `assets/hd/items.json` | **нет** |
| `Quest.cpp:141` `QuestState::countCoins` | все 16 карт при старте | **нет** |
| `Quest.cpp:160` `QuestState::loadQuests` | `assets/hd/quests.json` | **нет** |
| `Quest.cpp:480` `QuestLayer::load` | карта экрана ещё раз (слой Items) | **нет** |
| `Texture.cpp:11` `Texture::load` | `IMG_Load` | да (внутри `SDL_RWFromFile`) |
| `Game.cpp:266` | `Mix_LoadMUS("assets/music/main.ogg")` | да |
| `Audio.cpp:46` `Audio::load` | `Mix_LoadWAV("assets/sfx/...")` — **ogg, mp3, wav** | да, если в SDL_mixer есть MP3 |
| `Game.cpp:179` `Game::screenshot` | `IMG_SavePNG` по относительному пути (только автопилот) | нет (некуда писать) |

`SDL_RWFromFile` на Android для относительного пути читает из `AAssetManager` (из APK), поэтому всё, что идёт через
SDL, заработает без изменений, если внутри APK сохранить путь `assets/...`. Переписывать надо только 6 мест
с `ifstream`.

Звуки: `Audio.cpp:19-25` — `forest_ambience.mp3`, `crickets.mp3` (MP3!), `wind1.wav`, остальное OGG.
Значит, в SDL_mixer нужны OGG **и** MP3.

### Ввод (`Game.cpp:292-352`)
- ←/Z — влево, →/X — вправо, Space/↑ — прыжок, Enter — действие, Alt+Enter и F11 — полноэкранный режим,
  1–6 — слот котомки, Q / E / Tab — предыдущий/следующий слот, Esc — **выход из игры** (`return 0`).
- F2 — меню квестов: `QuestState::menuKey` (`Quest.cpp:227-256`), в меню ↑/↓/Enter/Esc. Доступно, только если
  `quest.debug`: в Debug-сборке всегда, в Release — с `--debug` (`Game.cpp:213-217`).
- Действие (ENTER) ловится по фронту на каждом тике обновления: `ScreenManager.cpp:100-101`
  (`enter && !_enterHeld`). Если нажатие и отпускание придут между двумя тиками, нажатие потеряется — для
  коротких тапов это реальная проблема.
- Выбор слота: `ScreenManager.cpp:103-111` (`control.slot`, `control.slotStep`, сбрасываются каждый тик).
- CLI: `AutoPilot::parse` (`Game.cpp:24-91`): `--screen --pos --keys --shot --ticks --trace` включают
  автопилот; `--give --flags --coins --energy --quest --list-quests --debug --fullscreen --window` — настройка
  сюжета/окна. Мышь/тач не обрабатываются вообще.
- Подсказка внизу HUD: `Hud.cpp:89-90` — «СТРЕЛКИ - ИДТИ  ПРОБЕЛ - ПРЫЖОК  ENTER - ДЕЙСТВИЕ  1-6, Q, E - КОТОМКА
  F11 - ЭКРАН».

### Окно и рендер (`Game.cpp:113-171`)
- Окно `SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE`, 1280×720 по умолчанию (`Game.h:21`),
  `--fullscreen` → `SDL_WINDOW_FULLSCREEN_DESKTOP`.
- Рендерер `ACCELERATED | TARGETTEXTURE | PRESENTVSYNC` (без VSync в автопилоте), фолбэк на software.
- `SDL_RenderSetLogicalSize(640, 360)` (`Game.cpp:140`) — SDL сам делает letterbox.
- Кадр рисуется в render target `_scene` 1920×1080 (`SCENE_SCALE = 3`, `GameContext.h:117`), затем растягивается
  на окно (`Game.cpp:400-425`). Мир — 640×240 с `WORLD_Y = 40`, сверху статус-бар 40 px, снизу панель
  котомки 80 px (`GameContext.h:111-117`).
- `SDL_RENDER_DEVICE_RESET` → пересоздаётся только `_scene` (`Game.cpp:289-291`), остальные текстуры — нет.
- Цикл: фиксированный шаг `MS_PER_UPDATE = 1000/60 = 16` мс (`Game.cpp:271`, т.е. 62,5 тика/с),
  `lag += now - lastTime` **без ограничения** (`Game.cpp:276-278`), после Present — `SDL_Delay` до 16 мс
  (`Game.cpp:451-454`).

### Текстуры (`assets/hd`, всего ассетов 50,9 МБ: hd 37,3, sfx 9,8, music 3,5, images 0,3)
| Файл | Размер | RGBA в памяти | Файл PNG |
|---|---|---|---|
| `hd/tiles.png` | **1536×5952** — больше 4096 | 36,6 МБ | 4,79 МБ |
| `hd/people.png` | 3072×3744 | 46,0 МБ | 1,19 МБ |
| `hd/*_bg.png` (16 шт.) | 1920×720 | 5,5 МБ каждая | 1,4–2,3 МБ |
| `images/tiles.png` (шрифт) | 792×1692 | 5,4 МБ | 0,31 МБ |
| `hd/critters.png` | 1536×648 | 4,0 МБ | 0,11 МБ |
| `hd/hero.png` | 768×648 | 2,0 МБ | 0,47 МБ |
| `hd/items.png` | 768×480 | 1,5 МБ | 0,48 МБ |
| `hd/fx.png` | 384×288 | 0,4 МБ | 0,08 МБ |

- `tiles.png`: тайлы 48×48, 32 колонки × 124 ряда (`assets/hd/tiles.json:6-12`, генерирует
  `tools/build_world.py:30` `COLUMNS = 32`). 5952 px не влезает в лимит 4096 (на GLES 3.0 спецификация
  гарантирует только 2048; на Adreno 6xx лимит обычно 16384, на Mali — 8192, на старых/дешёвых GPU — 4096).
- Кэша текстур нет: `tiles.png` грузится в `TileSet::TileSet` (`TileSet.cpp:30-35`), `people.png` и
  `critters.png` — в члены `GameMap` (`GameMap.cpp:286-293`, `366-373`), т.е. **заново на каждом экране**.
  А `ScreenManager::load` (`ScreenManager.cpp:63-79`) создаёт новую карту, пока старая ещё жива, —
  в пике в памяти две копии tiles+people (≈165 МБ только на них).
- Каждый экран парсит свой JSON дважды: `GameMap::load` и `QuestLayer::load` (`ScreenManager.cpp:64,70`);
  при старте `countCoins` парсит все 16 карт.

### Сохранения
Нет никаких. Всё состояние живёт в `GameContext` (`coins`, `energy`, `collected`) и `QuestState`
(`flags`, `bag`, `selected`, `dropped`, `deaths`, `won`) — `GameContext.h:63-90`, `Quest.h:70-89`. Выход — только
Esc/закрытие окна, без записи на диск.

---

## 1. Тулчейн

### Версии (зафиксировать в репозитории)
| Компонент | Версия | Где |
|---|---|---|
| Android Studio | текущая стабильная (Koala+ / AGP 8.7+) | Windows-хост |
| Android Gradle Plugin | 8.7.x или новее | `android/build.gradle` |
| Gradle wrapper | 8.10+ | `android/gradle/wrapper` |
| NDK | **r27c (27.2.12479018)** — LTS, clang 18, C++20 ок | `ndkVersion` в `app/build.gradle` |
| CMake (из SDK) | 3.22.1 или 3.30.x (корневой требует ≥ 3.20) | `externalNativeBuild.cmake.version` |
| JDK | 17 (встроенный в Studio) | |
| compileSdk / targetSdk | **36** (Play требует актуальный targetSdk; проверить правило на дату релиза) | |
| minSdk | **24** (Android 7.0; AAudio используется с 26 автоматически, ниже — OpenSL ES) | |
| ABI | `arm64-v8a` (устройства), `x86_64` (эмулятор) | `abiFilters` |
| SDL2 | последняя 2.x: `release-2.32.x` | `third_party/SDL` |
| SDL2_image | `release-2.8.x` | `third_party/SDL_image` |
| SDL2_mixer | `release-2.8.x` | `third_party/SDL_mixer` |
| nlohmann_json | `v3.11.3` (header-only) | `third_party/json` или FetchContent |

Где собирать: репозиторий на `D:\`, проще всего Android Studio под Windows (эмулятор там же, с аппаратной
виртуализацией). Сборка из WSL через `./gradlew` тоже возможна (SDK/NDK для Linux, `adb` подключается к
Windows-серверу через `ADB_SERVER_SOCKET`), но эмулятор внутри WSL — нет. Десктопная сборка в
`cmake-build-wsl` не меняется.

### Зависимости: git submodules в `third_party/`
```
third_party/SDL          -> https://github.com/libsdl-org/SDL        (tag release-2.32.x)
third_party/SDL_image    -> https://github.com/libsdl-org/SDL_image  (tag release-2.8.x)
third_party/SDL_mixer    -> https://github.com/libsdl-org/SDL_mixer  (tag release-2.8.x)
third_party/json         -> https://github.com/nlohmann/json         (tag v3.11.3)  # или FetchContent
```
Почему submodules, а не FetchContent: Java-классы `SDLActivity` **обязаны** совпадать с версией нативной SDL;
с сабмодулем Gradle берёт их прямо из `third_party/SDL/android-project/app/src/main/java`, без копирования.
Сабмодули SDL_image/SDL_mixer **не** нужно инициализировать рекурсивно (их `external/` не используем).

Кодеки без внешних библиотек:
- SDL_image: бэкенд `stb_image` (PNG + JPG), сохранение PNG — через встроенный miniz.
- SDL_mixer: OGG — `stb_vorbis` (по умолчанию в 2.8), MP3 — `dr_mp3` (по умолчанию в 2.8), WAV встроен.
  libvorbis/libogg/mpg123 не нужны.

### Структура `android/` в этом репозитории
```
android/
  settings.gradle              # include ':app'
  build.gradle                 # плагины AGP
  gradle.properties            # android.useAndroidX=true
  gradlew, gradlew.bat, gradle/wrapper/...
  app/
    build.gradle
    proguard-rules.pro         # keep org.libsdl.app.** (из шаблона SDL)
    src/main/
      AndroidManifest.xml      # из SDL android-project, правленый
      java/ru/darvik/kolobok/KolobokActivity.java
      res/mipmap-*/ic_launcher*.png, res/values/strings.xml   # "Колобок"
```
Java SDL не копируется — подключается через `sourceSets`. Нативный код собирается **корневым**
`CMakeLists.txt` (один CMake для десктопа и Android).

`android/app/build.gradle` (основное):
```groovy
plugins { id 'com.android.application' }

android {
    namespace 'ru.darvik.kolobok'
    compileSdk 36
    ndkVersion '27.2.12479018'

    defaultConfig {
        applicationId 'ru.darvik.kolobok'
        minSdk 24
        targetSdk 36
        versionCode 1
        versionName '0.1'
        ndk { abiFilters 'arm64-v8a', 'x86_64' }
        externalNativeBuild {
            cmake { arguments '-DANDROID_STL=c++_static', '-DANDROID_PLATFORM=android-24' }
        }
    }
    externalNativeBuild {
        cmake { path '../../CMakeLists.txt'; version '3.22.1' }
    }
    sourceSets.main {
        java.srcDirs += '../../third_party/SDL/android-project/app/src/main/java'
        assets.srcDirs = [layout.buildDirectory.dir('generated/gameAssets')]
    }
    buildTypes {
        release { minifyEnabled true; proguardFiles getDefaultProguardFile('proguard-android-optimize.txt'), 'proguard-rules.pro' }
    }
}

def syncGameAssets = tasks.register('syncGameAssets', Sync) {
    from '../../assets'
    into layout.buildDirectory.dir('generated/gameAssets/assets')   // внутри APK: assets/assets/hd/...
}
preBuild.dependsOn syncGameAssets
```
`c++_static` достаточно: C++ есть только в `libmain.so`, SDL-библиотеки — на C.

`KolobokActivity.java`:
```java
package ru.darvik.kolobok;

import org.libsdl.app.SDLActivity;

public class KolobokActivity extends SDLActivity {
    @Override protected String[] getLibraries() {
        return new String[]{"SDL2", "SDL2_image", "SDL2_mixer", "main"};
    }
    // adb shell am start -n ru.darvik.kolobok/.KolobokActivity --es args "--debug --quest kasha"
    @Override protected String[] getArguments() {
        String args = getIntent().getStringExtra("args");
        return BuildConfig.DEBUG && args != null ? args.trim().split("\\s+") : new String[0];
    }
}
```
(`BuildConfig` требует `buildFeatures { buildConfig true }`.)

Манифест — из `third_party/SDL/android-project/app/src/main/AndroidManifest.xml`, правки:
`android:name=".KolobokActivity"`, `android:screenOrientation="sensorLandscape"`, `android:isGame="true"`,
`android:appCategory="game"`, `<uses-feature android:glEsVersion="0x00020000" android:required="true"/>`,
`android:windowLayoutInDisplayCutoutMode="shortEdges"` в теме/активности. `configChanges` и `launchMode`
оставить как в шаблоне (иначе поворот/клавиатура пересоздают активность).

### `libmain.so`
`main.cpp` уже подходит: `Game.h` подключает `<SDL2/SDL.h>`, на Android `SDL_main.h` переименует `main` в
`SDL_main` с C-линковкой, `SDLActivity` загрузит `libmain.so` и вызовет `SDL_main`. Менять `main.cpp` не нужно;
нужна только цель `add_library(main SHARED ...)` (раздел 2).

---

## 2. Изменения CMake

Идея: ветка `if(ANDROID)` собирает зависимости из `third_party/` и цель `main` (shared), иначе — всё как
сейчас (`find_package` + `add_executable(dizzy)` + копирование ассетов). Десктоп в WSL не замечает изменений.

```cmake
cmake_minimum_required(VERSION 3.20)
project(dizzy)
set(CMAKE_CXX_STANDARD 20)

file(GLOB SRCS_G CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

if(ANDROID)
    set(TP ${CMAKE_SOURCE_DIR}/third_party)

    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL EXCLUDE_FROM_ALL)

    set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
    foreach(fmt AVIF JXL TIF WEBP QOI XCF XPM XV LBM PCX PNM SVG TGA BMP GIF)
        set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL_image EXCLUDE_FROM_ALL)

    set(SDL2MIXER_VENDORED OFF CACHE BOOL "" FORCE)
    set(SDL2MIXER_VORBIS STB CACHE STRING "" FORCE)
    set(SDL2MIXER_MP3 ON CACHE BOOL "" FORCE)
    set(SDL2MIXER_MP3_DRMP3 ON CACHE BOOL "" FORCE)
    set(SDL2MIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
    foreach(fmt FLAC OPUS MOD MIDI WAVPACK GME)
        set(SDL2MIXER_${fmt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/SDL_mixer EXCLUDE_FROM_ALL)

    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    add_subdirectory(${TP}/json EXCLUDE_FROM_ALL)

    # sources include <SDL2/SDL_image.h> and <SDL2/SDL_mixer.h>; the subprojects keep them in include/
    set(SHIM ${CMAKE_BINARY_DIR}/sdl2-shim/SDL2)
    configure_file(${TP}/SDL_image/include/SDL_image.h ${SHIM}/SDL_image.h COPYONLY)
    configure_file(${TP}/SDL_mixer/include/SDL_mixer.h ${SHIM}/SDL_mixer.h COPYONLY)

    add_library(main SHARED ${SRCS_G})
    target_include_directories(main PRIVATE ${CMAKE_BINARY_DIR}/sdl2-shim)
    target_link_libraries(main PRIVATE android log)
    set(GAME_TARGET main)
else()
    find_package(SDL2 REQUIRED)
    find_package(SDL2_image REQUIRED)
    find_package(SDL2_mixer REQUIRED)
    find_package(nlohmann_json REQUIRED)
    add_executable(dizzy ${SRCS_G})
    set(GAME_TARGET dizzy)
    add_custom_command(TARGET dizzy POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:dizzy>/assets)
endif()

target_link_libraries(${GAME_TARGET} PRIVATE
    SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer nlohmann_json::nlohmann_json)
```
Проверить при M1:
- `SDL2::SDL2`, `SDL2_image::SDL2_image`, `SDL2_mixer::SDL2_mixer` — алиасы существуют в subproject-сборке этих
  версий; `<SDL2/SDL.h>` резолвится через `${SDL2_BINARY_DIR}/include/SDL2` (SDL 2.26+ кладёт заголовки туда).
  Если нет — добавить `SDL.h` и прочие в тот же shim (или `target_include_directories` на `third_party/SDL/include`
  с shim-папкой `SDL2` → симлинк).
- Имена опций SDL_image/SDL_mixer сверить с `CMakeLists.txt` выбранного тега (в 2.8 они такие).
- Исключения и RTTI в NDK включены по умолчанию — `nlohmann::json` и `try/catch` в коде работают.
- Можно вынести опцию `-DDIZZY_VENDORED=ON`, чтобы и десктоп мог собираться из `third_party/` (например, под
  Windows без vcpkg), но для плана это не обязательно.

---

## 3. Ассеты в APK и файловый ввод-вывод

### Путь внутри APK
Gradle-задача `syncGameAssets` (раздел 1) кладёт `assets/` репозитория в `assets/assets/` внутри APK.
`AAssetManager` видит их как `assets/hd/tiles.png` — **ровно те же строки**, что в коде (`Game.cpp:187-248`,
`GameMap.cpp:83,103,110,288,368`, `ScreenManager.cpp:22-47`, `Quest.cpp:111,130,160`, `Audio.cpp:46`). Ни одну
строку пути менять не надо. `aapt` не сжимает png/jpg/ogg/mp3 (они читаются напрямую), JSON сжимается —
`SDL_RWops` читает его нормально.

`tools/`, `art/`, `docs/` в APK не попадают: копируется только `assets/`. Можно исключить
`assets/sfx/CREDITS.txt`, но лучше оставить (лицензии, см. раздел 9).

### Один читатель файлов на SDL_RWops
Новые файлы `src/FileIO.h` / `src/FileIO.cpp` (попадут в glob автоматически):
```cpp
// FileIO.h
#pragma once
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

// Whole file through SDL_RWops: a plain file on desktop, a packed asset inside the APK on Android
std::optional<std::string> readFile(std::string_view path);

// nullopt when the file is missing or broken (the reason goes to the log)
std::optional<nlohmann::json> readJson(std::string_view path);

// Saves and settings: SDL_GetPrefPath() + name, written through a temporary file and a rename
std::string prefPath(std::string_view name);
bool writeFileAtomic(const std::string &path, std::string_view data);
```
```cpp
// FileIO.cpp
std::optional<std::string> readFile(std::string_view path) {
    SDL_RWops *rw = SDL_RWFromFile(std::string(path).c_str(), "rb");
    if (!rw) return std::nullopt;
    Sint64 size = SDL_RWsize(rw);
    std::string data(size > 0 ? size_t(size) : 0, '\0');
    size_t got = size > 0 ? SDL_RWread(rw, data.data(), 1, data.size()) : 0;
    SDL_RWclose(rw);
    if (got != data.size()) return std::nullopt;
    return data;
}

std::optional<nlohmann::json> readJson(std::string_view path) {
    auto text = readFile(path);
    if (!text) return std::nullopt;
    auto json = nlohmann::json::parse(*text, nullptr, false);
    if (json.is_discarded()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Broken JSON %.*s", int(path.size()), path.data());
        return std::nullopt;
    }
    return json;
}
```
`writeFileAtomic`: `SDL_RWFromFile(tmp, "wb")` → write → close → `std::rename(tmp, path)` (на Android путь из
`SDL_GetPrefPath` — обычный файл во внутреннем хранилище, `rename` атомарен).

### Точечные замены (все 6 мест)
| Место | Было | Станет |
|---|---|---|
| `GameMap.cpp:37-49` `GameMap::load` | `std::ifstream file(path.data()); file >> mapJson;` + try/catch | `auto mapJson = readJson(path); if (!mapJson) return no_such_file_or_directory;` |
| `GameMap.cpp:103-109` `GameMap::load` | `std::ifstream tilesetFile("assets/" + tilesetSource); tilesetFile >> tilesetJson;` (без try/catch) | `auto tilesetJson = readJson("assets/" + tilesetSource);` с проверкой |
| `Quest.cpp:111-122` `QuestState::loadCatalog` | `std::ifstream file("assets/hd/items.json")` | `readJson("assets/hd/items.json")` |
| `Quest.cpp:141-147` `QuestState::countCoins` | `std::ifstream file(path)` | `readJson(path)`, `continue` при nullopt |
| `Quest.cpp:160-167` `QuestState::loadQuests` | `std::ifstream file("assets/hd/quests.json")` | `readJson(...)` |
| `Quest.cpp:480-489` `QuestLayer::load` | `std::ifstream file(path.data())` | `readJson(path)` |

После замены убрать `#include <fstream>` из `GameMap.cpp` и `Quest.cpp`. Проверка: `rg "ifstream|ofstream|fopen" src`
должен быть пуст. Поведение на десктопе не меняется: `SDL_RWFromFile` с относительным путём открывает файл от
текущей директории, как и `ifstream`.

Попутно (по желанию, полезно и десктопу): кэшировать распарсенный JSON карты на время `ScreenManager::load`,
чтобы `GameMap::load` и `QuestLayer::load` не читали один файл дважды (`ScreenManager.cpp:64,70`).

### Соглашения о путях
- Всё, что только читается, — относительный путь `assets/...` (APK на Android, CWD на десктопе).
- Всё, что пишется, — только `prefPath("...")` = `SDL_GetPrefPath("darvik", "kolobok")` + имя:
  Android — `/data/data/ru.darvik.kolobok/files/`, Linux — `~/.local/share/darvik/kolobok/`.
- `Game::screenshot` (`Game.cpp:174-182`) на Android писать в `prefPath(...)`, если путь относительный (нужно
  только для автопилота на устройстве; иначе можно не трогать).
- Опционально для десктопа: при старте, если `assets/` нет в CWD, взять `SDL_GetBasePath()` — игра запустится
  из любой директории. На Android `SDL_GetBasePath` не использовать.

---

## 4. Тач-управление

### Принцип
Тач только заполняет тот же `ctx.control` (`GameContext.h:37-45`) и вызывает тот же `menuKey`, что и клавиатура.
Игровая логика (`Player.cpp:247,261`, `ScreenManager::update`) не меняется. Новый модуль `src/Touch.h/.cpp`
(класс `TouchControls`): обрабатывает `SDL_FINGERDOWN / SDL_FINGERMOTION / SDL_FINGERUP`, рисуется из
`Hud::draw`, включается флагом `ctx.touch` — ставится при первом `SDL_FINGERDOWN` (тогда и десктоп с сенсорным
экраном работает), на Android — сразу при старте.

Хинты до `SDL_Init` (`Game.cpp:107`):
```cpp
SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");      // no fake mouse clicks from fingers
SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); // Back arrives as SDL_SCANCODE_AC_BACK
SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
```

### Раскладка (логические координаты 640×360)
Нижняя панель (y 280–360) почти свободна: слоты котомки занимают x 192–448 (`Hud.cpp:76-82`: 6 слотов по 36 px
с зазором 8, `x0 = (640-256)/2`). Кнопки кладём в углы панели — они не закрывают мир.

| Кнопка | Видимый прямоугольник | Действие |
|---|---|---|
| ◀ | x 8–88, y 284–356 | `control.moveLeft` пока палец внутри |
| ▶ | x 98–178, y 284–356 | `control.moveRight` |
| ✋ ДЕЙСТВИЕ | x 462–542, y 284–356 | `control.enter` (с защёлкой, см. ниже) |
| ⤒ ПРЫЖОК | x 552–632, y 284–356 | `control.jump` |
| Слоты 1–6 | сами слоты `x0 + i*44, y 300, 36×36` | тап → `control.slot = i` |
| F2 (только если `ctx.quest.debug`) | x 80–112, y 4–36 (статус-бар, правее счётчика монет, `Hud.cpp:26-30`) | `menuKey(F2)` |
| Back (системная) | — | см. ниже |

70–80 логических px = 210–240 физических на 1080p ≈ 13 мм — в пределах рекомендаций (≥ 9 мм).

Невидимые зоны попадания шире кнопок, т.к. на телефонах 19,5–20:9 большие пальцы лежат в боковых полосах
letterbox (на 2400×1080 полосы по 240 px ≈ 14 мм):
- левая зона: логический `x < 192` (включая отрицательные x — левую полосу) и `y > 160`; делится на ◀/▶ по
  `x = 93`;
- правая зона: `x > 448` (включая полосу справа) и `y > 160`; делится на ✋/⤒ по `x = 547`;
- верхняя часть экрана и мир тачей не ловят (кроме меню отладки).

Перевод координат пальца: `event.tfinger.x/y` нормированы к окну. Логическая точка:
```cpp
int w, h; SDL_GetRendererOutputSize(renderer, &w, &h);
float scale = std::min(w / 640.0f, h / 360.0f);
float lx = (fx * w - (w - 640 * scale) / 2) / scale;
float ly = (fy * h - (h - 360 * scale) / 2) / scale;
```
(не полагаться на `SDL_RenderWindowToLogical`: во время кадра у рендерера меняются target/scale,
`Game.cpp:400-425`.)

### Мультитач и защёлки
- `std::map<SDL_FingerID, Button>`: каждый палец держит одну кнопку; `FINGERMOTION` переводит палец между ◀ и ▶
  (скольжение без отрыва), `FINGERUP` отпускает только свою кнопку. Состояние кнопки = «хотя бы один палец на ней»,
  и клавиатура с тачем не должны сбрасывать друг друга (хранить тач-состояние отдельно и OR-ить в
  `ctx.control` перед тиком).
- **Защёлка для ✋ и ⤒**: короткий тап может начаться и закончиться между двумя тиками, и фронт в
  `ScreenManager.cpp:100-101` его не увидит. `TouchControls` держит `enter`/`jump` нажатыми минимум один тик
  обновления (флаг `pendingTap`, сбрасывается после `ScreenManager::update`). Тот же приём не помешает и клавиатуре.
- Слоты и F2 — одноразовые события на `FINGERDOWN`, как сейчас `SDL_SCANCODE_1..6` (`Game.cpp:320-329`).
- `SDL_APP_WILLENTERBACKGROUND` и `SDL_FINGERUP` для всех пальцев → сброс `ctx.control = Control{}`
  (иначе Колобок «бежит» после возврата).
- Вибрация на нажатие — по желанию (`SDL_HapticRumble` на Android требует разрешения VIBRATE; можно отложить).

### Меню квестов (F2) с тача
В открытом меню (`ctx.quest.menu`) кнопки меняют смысл: ◀ → `menuKey(UP)`, ▶ → `menuKey(DOWN)`,
✋ → `menuKey(RETURN)`, F2/Back → закрыть. Строки меню 11 логических px (`Quest.cpp:262-263`) — слишком мелко для
тапа по строке; навигация кнопками надёжнее. Кнопка F2 рисуется только при `ctx.quest.debug`, т.е. в Debug-APK
всегда, в Release — только при `--es args "--debug"` (который `getArguments` пропускает лишь в debug-сборке).

### Кнопка Back (`SDL_SCANCODE_AC_BACK`)
Сейчас Esc завершает игру (`Game.cpp:346-348`). На Android Back: закрыть меню квестов → закрыть открытый
диалог (`quest.dialogOpen()`) → иначе пауза с «Продолжить / Выйти» (минимум — второе нажатие в течение 2 с
сворачивает: `SDL_MinimizeWindow`). Не делать `return 0` из `run()` на Android.

### Подсказка в HUD
`Hud.cpp:89-90`: при `ctx.touch` вместо клавиатурной строки —
`"◀ ▶ - ИДТИ  ПРЫЖОК  ДЕЙСТВИЕ  ТАП ПО КОТОМКЕ - ВЫБРАТЬ"` (без «F11 - ЭКРАН»). Проверить, что глифы ◀▶ есть в
битмап-шрифте `assets/images/tiles.png` (`Font.cpp`); если нет — рисовать стрелки на кнопках
`SDL_RenderGeometry` (SDL ≥ 2.0.18) и писать текст словами. Кнопки — полупрозрачные панели в стиле `panel()`
из `Hud.cpp:10-17` (тёмный фон, золотая рамка), нажатая — ярче.

Bluetooth-клавиатура и геймпад-как-клавиатура работают без изменений (те же сканкоды). Полноценный
`SDL_GameController` — вне объёма.

---

## 5. Экран

- **Ландшафт**: `sensorLandscape` в манифесте + `SDL_HINT_ORIENTATIONS` до `SDL_CreateWindow`. Это обязательно:
  окно создаётся с `SDL_WINDOW_RESIZABLE` (`Game.cpp:113`), а для resizable-окна без хинта SDL разрешает любую
  ориентацию.
- **Полный экран / immersive**: на Android добавить `SDL_WINDOW_FULLSCREEN` к флагам (`Game.cpp:113-116`,
  `#ifdef __ANDROID__`), размер окна игнорируется. `SDLActivity` для полноэкранного окна включает
  immersive sticky. `toggleFullscreen` (`Game.cpp:458-461`), F11 и Alt+Enter на Android не нужны.
- **Соотношения шире 16:9** (типично 19,5:9–20:9): мир — ровно 640 px в ширину, каждый экран — отдельная карта
  с переходом по краю (`ScreenManager.cpp:166-177`), задники 1920×720 точно под 16:9. «Расширенный вид»
  показал бы пустоту за краем карты и соседний экран раньше перехода — потребует переделки карт и задников.
  **Рекомендация: letterbox** (уже делает `SDL_RenderSetLogicalSize`), боковые полосы использовать как зоны
  тач-управления (раздел 4). Позже можно залить полосы орнаментом/размытым краем задника, рисуя их до установки
  логического размера.
- 4:3 и планшеты 16:10: полосы сверху/снизу, кнопки в нижней панели работают так же.
- **Вырез/скругления**: в ландшафте вырез — на коротком крае, т.е. в боковой полосе; 16:9-картинка его не
  задевает при `windowLayoutInDisplayCutoutMode="shortEdges"`. В SDL2 нет API безопасной зоны; для редких
  16:9-устройств с вырезом держать видимые кнопки внутри игровой области (они и так там) и не ставить ничего
  важного в 8 логических px от края. Если понадобится точнее — передать `DisplayCutout` insets из
  `KolobokActivity` через JNI.
- `_scene` 1920×1080 масштабируется линейно; на 720p-устройствах это даунскейл в 1,5 раза — нормально.

---

## 6. Жизненный цикл и сохранения

### События
В цикле событий (`Game.cpp:284-291`) добавить:
| Событие | Действие |
|---|---|
| `SDL_APP_WILLENTERBACKGROUND` | `Mix_PauseMusic()`, `Mix_Pause(-1)`, сброс `ctx.control`, флаг `paused`, **сохранить** |
| `SDL_APP_DIDENTERBACKGROUND` | ничего не рисовать (SDL сам блокирует поток при `SDL_HINT_ANDROID_BLOCK_ON_PAUSE=1`, это дефолт) |
| `SDL_APP_DIDENTERFOREGROUND` | `Mix_ResumeMusic()`, `Mix_Resume(-1)`, `lastTime = SDL_GetTicks(); lag = 0;` |
| `SDL_APP_TERMINATING` / `SDL_QUIT` | сохранить, освободить музыку, выйти |
| `SDL_APP_LOWMEMORY` | лог + сохранить |
| `SDL_RENDER_DEVICE_RESET` | сейчас только `createScene()` (`Game.cpp:289-291`); на Android при потере GL-контекста теряются **все** текстуры → перезагрузить их (с кэшем текстур из раздела 7 — одной функцией `reloadAll`) и перегрузить текущий экран |

**Обязательная правка таймера** (`Game.cpp:276-278`): `lag` не ограничен. После 5 минут в фоне цикл
`while (lag >= MS_PER_UPDATE)` прогонит ≈18 000 тиков подряд — зависание и «телепорт» мира. Ограничить
`lag = std::min(lag, 250u)` и сбрасывать `lastTime` при возврате. Касается и десктопа (перетаскивание окна,
отладчик).

Чтобы сохранение в фоне гарантированно произошло: события `WILLENTERBACKGROUND` идут через очередь, а SDL может
заблокировать поток раньше, чем игра их разберёт. Поэтому основная стратегия — **автосохранение в контрольных
точках**, а сохранение по `WILLENTERBACKGROUND` — дополнительная страховка:
- после каждого `ScreenManager::load` (переход экрана, дверь, телепорт квеста);
- при изменении флагов/котомки/монет (дешевле всего — счётчик-«грязный флаг» в `QuestState`, сохранять не чаще
  раза в 2 с);
- по `WILLENTERBACKGROUND` / `SDL_QUIT`.
Файл маленький (сотни байт — единицы КБ), запись < 1 мс.

### Что сохранять (`prefPath("save.json")`)
```json
{
  "version": 1,
  "screen": "darkforest_glade",
  "x": 120, "y": 180,
  "coins": 12, "energy": 80,
  "flags": ["kasha", "visit_meadow"],
  "bag": ["topor", "sol"], "selected": 0,
  "dropped": { "assets/hd/meadow.json": [ { "item": "sol", "x": 300, "y": 200 } ] },
  "collected": ["assets/hd/meadow.json#17", "item:topor"],
  "deaths": 2, "won": false
}
```
Источники: `GameContext.h:63-90` (`coins`, `energy`, `collected`), `Quest.h:70-84` (`flags`, `bag`, `selected`,
`dropped`, `deaths`, `won`). Экран — **по имени**, не по индексу (список в `ScreenManager.cpp:20-43` будет
меняться). Позиция — точка, где герой вошёл на экран (после `placeAt` в `ScreenManager::load`/`travel`), а не
текущая: так не сохранится прыжок над пропастью или касание врага. Не сохранять: `messages`, `menu`, `travel`,
состояние NPC/зверей (пересоздаются с картой; их «мирность» выводится из флагов).

Код: `src/Save.h/.cpp` с `bool saveGame(const GameContext&, const std::string& screen, SDL_Point pos)` и
`bool loadGame(GameContext&, std::string& screen, SDL_Point& pos)` на `nlohmann::json` + `writeFileAtomic`.
Для `ScreenManager` нужен геттер имени текущего экрана (из пути, как в `ScreenManager.cpp:86`).

### Восстановление после убийства процесса
В `Game::run` после `loadQuests()` (`Game.cpp:211-212`) и до выбора экрана (`Game.cpp:219-245`): если **не**
автопилот, **не** задан `--quest/--screen/--pos` и есть `save.json` → применить его (экран, позиция, состояние).
Автопилот никогда не читает и не пишет сохранения — иначе сломаются скриптовые прогоны.
`countCoins` (`Game.cpp:242`) пересчитывает только `coinsTotal`, конфликтов нет. Начать заново — пункт меню
паузы «Новая игра» (удаляет `save.json`). Битый/неизвестный `version` → лог и новая игра, не падение.

На десктопе сохранения тоже заработают (в `~/.local/share/darvik/kolobok/`) — см. открытые вопросы.

Android Auto Backup по умолчанию забэкапит `files/` — сохранение переедет на новый телефон; это плюс.

---

## 7. Производительность и память

### Целевой класс устройств
Android 8+ (API 26+ на практике, minSdk 24), 3 ГБ ОЗУ, GLES 3.0, GPU уровня Adreno 610 / Mali-G52
(Redmi Note 8–10, Galaxy A2x/A3x). Цель — стабильные 60 кадров, переход экрана без заметного рывка (< 100 мс).

### Текстуры
1. **`tiles.png` 1536×5952 → перепаковать в 3072×2976** (64 колонки × 62 ряда): `tools/build_world.py:30`
   `COLUMNS = 64`, перегенерировать `tiles.png`, `tiles.json` и карты. `TileSet` берёт `columns` из JSON
   (`TileSet.cpp:28`) и нумерует тайлы по строкам, так что код не меняется, но если генератор раскладывает
   многотайловые картинки прямоугольниками — gid в картах изменятся, поэтому перегенерировать **все** карты тем же
   запуском и проверить пару экранов глазами. Десктоп от этого не страдает. Альтернатива — два тайлсета, но
   это правка `GameMap`/`TileSet`.
2. При старте логировать `SDL_GetRendererInfo` → `max_texture_width/height` и `SDL_GetCurrentRendererName`; если
   лимит < 4096 — понятная ошибка в logcat, а не тихие пустые тайлы.
3. **Кэш текстур** (`std::map<std::string, std::weak_ptr<Texture>>` или `shared_ptr` в `GameContext`):
   `TileSet.cpp:30-35`, `GameMap.cpp:286-293` и `366-373` берут текстуру из кэша. Убирает повторное декодирование
   4,8 МБ PNG тайлов и 1,2 МБ PNG людей на каждом переходе (на среднем телефоне это 200–500 мс рывка) и пик
   памяти с двумя картами одновременно (`ScreenManager.cpp:63-79`).
4. Бюджет видеопамяти после кэша: tiles 36,6 + people 46,0 + шрифт 5,4 + critters 4,0 + hero 2,0 + items 1,5 +
   fx 0,4 + задник 5,5 + `_scene` 8,3 ≈ **110 МБ** (без кэша в момент перехода ≈ 200 МБ). Для 3 ГБ устройств
   приемлемо. Если на 2 ГБ устройствах будут вылеты:
   - `people.png` 3072×3744 — самая дорогая текстура (46 МБ); проверить пустые ячейки и плотнее упаковать в
     `tools/people.py`/`build_world.py`;
   - запасной вариант — набор ассетов с масштабом 2 (вместо 3) и `SCENE_SCALE = 2` для слабых устройств
     (−55% памяти), генерируется теми же `tools/`; это отдельная задача, не в M5 по умолчанию.
5. Задники 1920×720 по 5,5 МБ грузятся по одному на экран — оставить как есть; при желании предзагружать
   соседний экран в фоне (только декод в `SDL_Surface` в отдельном потоке, текстуру создавать в главном).

### Кадр и VSync
- На Android VSync всегда есть, `SDL_RENDERER_PRESENTVSYNC` уже стоит (`Game.cpp:127-129`). Дополнительный
  `SDL_Delay` после Present (`Game.cpp:451-454`) на телефоне только сбивает темп — под `__ANDROID__` (или когда
  VSync реально включился) убрать.
- `MS_PER_UPDATE = 1000 / 60 = 16` (`Game.cpp:271`) — это 62,5 тика/с, при 60 Гц дисплее раз в ~0,7 с случается
  двойной тик (микрорывок; на десктопе то же). Лучше считать в микросекундах (`SDL_GetPerformanceCounter`) с шагом
  16 667 мкс. Логика остаётся детерминированной для автопилота (там `lag = MS_PER_UPDATE`).
- Экраны 90/120 Гц: при VSync игра рисует 90/120 кадров, тиков 60 — анимации и так берут `SDL_GetTicks`
  (`Game.cpp:396-398`), но позиция героя меняется только по тикам → дрожание. Варианты: попросить 60 Гц
  (`ANativeWindow_setFrameRate` на API 30+ или `preferredDisplayModeId` в `KolobokActivity`) — **рекомендую** —
  либо интерполяцию позиций (дороже).
- Филлрейт: задник на весь кадр + тайлы + свет + копирование 1920×1080 на экран — для целевого класса GPU
  нормально; проверить в M5 через `adb shell dumpsys gfxinfo ru.darvik.kolobok` и Android GPU Inspector.

### Загрузка
- Старт: `countCoins` парсит все 16 карт (`Quest.cpp:138-157`) — замерить на устройстве; при необходимости
  считать монеты в `tools/` и класть итог в `quests.json`.
- Двойной парсинг JSON экрана (`ScreenManager.cpp:64,70`) — см. раздел 3.

### Аудио
`Mix_OpenAudio(44100, ..., 2048)` (`Game.cpp:152`) — ок. MP3 и WAV в `sfx` декодируются целиком в память
`Mix_LoadWAV` (это ~25 загруженных чанков; 9,8 МБ сжатых, распакованных PCM — десятки МБ). Замерить; при нехватке
перекодировать `forest_ambience.mp3`/`crickets.mp3`/`wind1.wav` в моно OGG 22 кГц в `tools/` или проигрывать
длинные лупы не чанками.

---

## 8. Отладка на устройстве

```bash
# сборка и установка (из android/)
./gradlew installDebug
# запуск с аргументами (getArguments пропускает их только в debug-сборке)
adb shell am start -n ru.darvik.kolobok/.KolobokActivity --es args "--debug --quest kasha --coins 10"
# лог SDL: SDL_Log* попадают в logcat с тегами SDL, SDL/APP, SDL/SYSTEM, SDL/ERROR
adb logcat -s SDL SDL/APP SDL/SYSTEM SDL/ERROR SDL/RENDER AndroidRuntime DEBUG
# краш нативного кода
adb logcat | ndk-stack -sym app/build/intermediates/cxx/Debug/<hash>/obj/arm64-v8a
# сохранение
adb shell run-as ru.darvik.kolobok cat files/save.json
adb shell run-as ru.darvik.kolobok rm files/save.json
# память/кадры
adb shell dumpsys meminfo ru.darvik.kolobok
adb shell dumpsys gfxinfo ru.darvik.kolobok
```
- `std::printf` на Android никуда не выводится: `Game.cpp:101` (`--list-quests`), `389` (`--trace`), `432-442`
  (итог автопилота). Если автопилот нужен на устройстве — продублировать через `SDL_Log` под `__ANDROID__`.
- Уровень логов: `SDL_LogSetAllPriority(INFO)` (`Game.cpp:106`) — в release-AAB понизить до WARN.
- Нативная отладка: Android Studio → Run/Debug с LLDB работает по `externalNativeBuild` (тип сборки Debug).
- **F2 без клавиатуры**: в Debug-APK `quest.debug == true` (ветка `#else` в `Game.cpp:215-216`), кнопка F2
  рисуется на экране (раздел 4). Прыжок к квесту без CLI — через это меню; CLI-аргументы через `am start --es args`
  остаются как запасной путь.
- Эмулятор: образ x86_64, API 34+, с аппаратным GLES (Host GPU). Мультитач на эмуляторе — Ctrl+клик (ограниченно),
  поэтому M3 обязательно проверять на реальном телефоне.

---

## 9. Релиз

- **Подпись**: upload-ключ (`keytool -genkeypair -alias upload -keyalg RSA -keysize 4096 -validity 10000`),
  хранить вне репозитория; `signingConfigs` из `~/.gradle/gradle.properties` или переменных окружения. Включить
  Play App Signing.
- **AAB**: `./gradlew bundleRelease` → `app/build/outputs/bundle/release/app-release.aab`. Ассеты ~51 МБ —
  укладывается в лимит базового модуля, Play Asset Delivery не нужен. Проверить размер на ABI через
  `bundletool build-apks`.
- **Release-сборка**: `CMAKE_BUILD_TYPE=Release` (AGP передаёт сам) → `NDEBUG` → F2 скрыт; `minifyEnabled` с
  keep-правилами SDL (`proguard-rules.pro` из шаблона SDL); логи WARN.
- **versionCode/versionName** — вести вручную или из `git describe`.
- **Иконки**: adaptive icon (`mipmap-anydpi-v26/ic_launcher.xml`, foreground 432×432 + фон), legacy mipmap
  48–192 px, иконка Play 512×512. Исходник — нарисовать Колобка в `tools/` тем же конвейером, что и спрайты
  (`hero.png`).
- **Стор**: название «Колобок» (проверить занятость, вероятно занято → «Колобок: Сказка» и т.п.), короткое и полное
  описание (RU, по желанию EN), 2–8 скриншотов 16:9 (можно снять через `--shot` автопилота на десктопе),
  feature graphic 1024×500, категория «Приключения/Платформер», анкета возрастного рейтинга (IARC), Data safety
  («данные не собираются»), политика конфиденциальности (нужна даже без сбора данных — простая страница).
- **Лицензии**:
  - **Музыка `assets/music/main.ogg` — сгенерирована Google Generative AI (есть C2PA-манифест и водяной знак
    SynthID), автор и лицензия не указаны** (`assets/sfx/CREDITS.txt:14-17`). Права на коммерческую публикацию не
    подтверждены. До релиза: либо получить подтверждение условий сервиса, которым она сгенерирована (разрешено ли
    коммерческое использование и распространение в приложении), либо заменить на трек с понятной лицензией
    (CC0/CC-BY с атрибуцией) или заказанный. Без этого в Play не выпускать.
  - Звуки в `assets/sfx/` — CC0 (`CREDITS.txt:1-12`), атрибуция не обязательна, но указать в «Об игре» — хорошо.
  - Графика сгенерирована скриптами `tools/` из исходников в `art/` (`art/hd_src/*.jpg`, `art/raw/*`) —
    **происхождение `art/` надо подтвердить** (если это AI-генерации или чужие картинки — те же вопросы, что с
    музыкой).
  - SDL2, SDL2_image, SDL2_mixer — zlib; stb_image/stb_vorbis/dr_mp3/miniz — public domain/MIT-0; nlohmann_json —
    MIT (нужно включить текст лицензии). Сделать экран/файл «Лицензии» (`assets/LICENSES.txt`).
  - Имя «Dizzy» (`SDL_CreateWindow("Dizzy", ...)`, `Game.cpp:117`, README) — торговая марка Codemasters; в
    публичном релизе не использовать ни в названии, ни в описании. Заголовок окна на Android не виден, но
    `applicationId`/название — только «Колобок».

---

## 10. Этапы

Оценки — рабочие дни одного разработчика, знакомого с кодом.

### M1. APK запускается на эмуляторе — 1,5–2 дня
- Сабмодули в `third_party/`, ветка `ANDROID` в `CMakeLists.txt` (раздел 2), `android/` (раздел 1), убрать
  файлы с `\` в имени.
- Хинты ориентации/тача, `SDL_WINDOW_FULLSCREEN` под `__ANDROID__`, лог `SDL_GetRendererInfo`.
- **Готово, когда**: `./gradlew assembleDebug` собирает APK для `arm64-v8a` и `x86_64`; на эмуляторе x86_64
  приложение стартует в ландшафте без системных панелей, в logcat есть «SDL Init success», «SDL Renderer created»,
  имя рендерера (`opengles2`) и max texture size; десктопная сборка в `cmake-build-wsl` собирается и запускается
  как раньше. (Игра может завершиться на «Failed to open map file» — это M2.)

### M2. Ассеты и файловый ввод-вывод — 1–1,5 дня
- `syncGameAssets`, `FileIO.h/.cpp`, замена 6 `ifstream` (раздел 3), перепаковка `tiles.png` в 3072×2976.
- **Готово, когда**: на эмуляторе игра доходит до первого экрана с задником, тайлами, героем, NPC, музыкой и
  звуками (включая MP3-лупы `forest`/`night`); `rg "ifstream|fopen" src` пуст; через подключённую клавиатуру
  эмулятора можно пройти meadow → darkforest; на десктопе автопилот (`--screen ... --keys ... --shot`) даёт те же
  скриншоты, что до изменений.

### M3. Тач-управление — 2–3 дня
- `TouchControls` (раздел 4): кнопки, зоны в полосах, мультитач, защёлка тапа, слоты, F2, Back, подсказка HUD.
- **Готово, когда**: на реальном телефоне 20:9 игру можно пройти от начала до финала только пальцами: бег +
  прыжок одновременно, тап «Действие» никогда не теряется (проверить 20 быстрых тапов подряд у NPC), выбор слота
  тапом, Back закрывает диалог/меню и не убивает игру; в Debug-APK F2 открывает меню квестов и прыжок к квесту
  работает кнопками; на десктопе клавиатура работает как раньше, кнопки не рисуются.

### M4. Жизненный цикл и сохранения — 1,5–2 дня
- События фона, пауза звука, ограничение `lag`, `Save.h/.cpp`, автосохранение, восстановление, «Новая игра»,
  обработка `SDL_RENDER_DEVICE_RESET`.
- **Готово, когда**: Home → 5 минут → возврат: музыка молчала в фоне, игра продолжается с того же места без
  рывка и без «бегущего» героя; `adb shell am kill ru.darvik.kolobok` (в фоне) → запуск: тот же экран, котомка,
  флаги, монеты, сила, подобранные монеты не возвращаются; поворот 180° не пересоздаёт игру; битый `save.json`
  → новая игра с предупреждением в логе; автопилот сохранения не трогает.

### M5. Производительность на устройстве — 1–2 дня
- Кэш текстур, убрать `SDL_Delay` под VSync, шаг в микросекундах, запрос 60 Гц, замеры загрузки/памяти.
- **Готово, когда**: на устройстве целевого класса стабильные 60 fps на всех 16 экранах (`gfxinfo`: < 5%
  janky frames), переход между экранами < 100 мс, холодный старт < 3 с, PSS (`meminfo`) < 350 МБ, 30 минут игры
  без роста памяти и без перегрева/троттлинга заметного глазу.

### M6. Release-сборка — 1–2 дня (+ время на модерацию и вопрос музыки)
- Подпись, AAB, иконки, `LICENSES.txt`, логи WARN, внутреннее тестирование в Play Console, листинг.
- **Готово, когда**: подписанный AAB загружен в Internal testing, установлен из Play на 2+ устройства (разные GPU:
  Adreno и Mali), F2 недоступен, лицензия музыки решена (подтверждена или трек заменён), листинг и Data safety
  заполнены.

**Итого: ≈ 8–12,5 рабочих дней**, без учёта ожидания модерации и замены музыки.

---

## 11. Риски и открытые вопросы

### Риски
1. **Лицензия музыки** (`main.ogg`, AI-генерация, автор/лицензия неизвестны) — блокер публикации.
   Происхождение `art/` тоже не задокументировано.
2. **`tiles.png` 5952 px по высоте** — на GPU с лимитом 4096 тайлы не загрузятся; перепаковка затрагивает генератор
   карт (`tools/build_world.py`), нужна визуальная проверка всех экранов.
3. **Память**: без кэша текстур — до ≈200 МБ видеопамяти в момент перехода и рывки на 0,2–0,5 с; на 2 ГБ
   устройствах возможны вылеты по памяти.
4. **Неограниченный `lag`** (`Game.cpp:276-278`) — зависание после возврата из фона; простая, но обязательная
   правка.
5. **Потерянные тапы** из-за фронта ENTER по тикам (`ScreenManager.cpp:100-101`) — без защёлки игроки будут
   «не попадать» по диалогам.
6. **Заголовки `<SDL2/SDL_image.h>`** не совпадают с раскладкой subproject-сборки — нужен shim (раздел 2), иначе
   правка 12 файлов.
7. **Параллельные правки `src/`** (диалоги NPC, ENTER) пересекаются с M3 (ENTER, HUD) и M4 (`QuestState`):
   M3/M4 начинать после слияния этой работы.
8. **Потеря GL-контекста** (`SDL_RENDER_DEVICE_RESET`) сейчас обрабатывается только для `_scene` — на части
   устройств после сворачивания будут чёрные/мусорные текстуры, пока не сделан `reloadAll`.
9. Экраны 90/120 Гц — дрожание героя, если не удастся попросить 60 Гц.
10. Файлы с `\` в имени в корне репозитория ломают чекаут под Windows.

### Вопросы к владельцу
1. Пакет и название: `ru.darvik.kolobok` и «Колобок» — подходят? Нужна ли английская локализация?
2. Музыка: есть ли подтверждение прав на `main.ogg`, или сразу искать/заказывать замену?
3. Откуда исходники в `art/` (`art/hd_src`, `art/raw`) и можно ли их коммерчески публиковать?
4. Сохранения: одно автосохранение без слотов — ок? Нужен ли титульный экран «Продолжить / Новая игра» или
   достаточно автопродолжения + «Новая игра» в паузе? Включать ли сохранения на десктопе?
5. Управление: кнопки ◀ ▶ (как в плане) или виртуальный стик? Прыжок — кнопкой или свайпом вверх? Нужна вибрация?
6. Минимальное устройство: держим 3 ГБ / Adreno 610 или нужно поддерживать 2 ГБ (тогда набор ассетов ×2)?
7. Бесплатно / платно / с рекламой? (Реклама добавит SDK, Data safety и согласия — другой объём работ.)
8. Удалить ли неотслеживаемые файлы с `\` в имени (`src\GameMap.cpp`, `src\Npc.*`, `src\Quest.*`,
   `assets\hd\quests.json`) — это копии или там есть что-то нужное?
9. Есть ли аккаунт разработчика Google Play (и юрлицо/физлицо — от этого зависят требования к тестированию
   перед публикацией для новых личных аккаунтов: закрытый тест с 12+ тестировщиками 14 дней)?
