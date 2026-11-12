//
// Created by Ivan Kishchenko on 26.09.2021.
//

#include "Game.h"
#include "GameContext.h"
#include "Gamepad.h"
#include "Player.h"
#include "GameMap.h"
#include "ScreenManager.h"
#include "Font.h"
#include "Hud.h"
#include "Texture.h"
#include "Audio.h"
#include "Save.h"
#include "Overlay.h"
#include "Cutscene.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <cmath>

#include "Lang.h"

#include <SDL3_image/SDL_image.h>
#include <SDL3_mixer/SDL_mixer.h>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#include <unistd.h>

namespace {
    // Returning from SDL_main alone often leaves a blank Activity; finish the task for real.
    void androidQuitProcess() {
        if (JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv())) {
            if (jobject activity = static_cast<jobject>(SDL_GetAndroidActivity())) {
                jclass cls = env->GetObjectClass(activity);
                jmethodID mid = env->GetMethodID(cls, "finishAndRemoveTask", "()V");
                if (!mid) {
                    env->ExceptionClear();
                    mid = env->GetMethodID(cls, "finish", "()V");
                }
                if (mid) {
                    env->CallVoidMethod(activity, mid);
                }
                env->DeleteLocalRef(cls);
            }
        }
        // Activity.finish is async; kill the process so native teardown cannot hang on the surface
        _exit(0);
    }
}
#endif

bool AutoPilot::parse(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (arg == "--screen") {
            screen = next();
        } else if (arg == "--pos") {
            pos.x = std::stoi(next());
            pos.y = std::stoi(next());
            hasPos = true;
        } else if (arg == "--keys") {
            // "tick:KEYS,tick:KEYS", KEYS of L, R, J, E, 1-6; "-" releases everything
            std::string spec = next();
            size_t start = 0;
            while (start < spec.size()) {
                size_t end = spec.find(',', start);
                auto item = spec.substr(start, end == std::string::npos ? std::string::npos : end - start);
                auto colon = item.find(':');
                keys[std::stoi(item.substr(0, colon))] = item.substr(colon + 1);
                start = end == std::string::npos ? spec.size() : end + 1;
            }
        } else if (arg == "--shot") {
            int tick = std::stoi(next());
            shots[tick] = next();
        } else if (arg == "--ticks") {
            ticks = std::stoi(next());
        } else if (arg == "--trace") {
            trace = true;
        } else if (arg == "--give") {
            // the story setup works in a played game as well, it does not start the autopilot
            give = next();
            continue;
        } else if (arg == "--flags" || arg == "--flag") {
            flags = next();
            continue;
        } else if (arg == "--coins") {
            coins = std::stoi(next());
            continue;
        } else if (arg == "--energy") {
            energy = std::stoi(next());
            continue;
        } else if (arg == "--quest") {
            quest = next();
            continue;
        } else if (arg == "--list-quests") {
            listQuests = true;
            continue;
        } else if (arg == "--pads") {
            pads = true;
            continue;
        } else if (arg == "--no-title") {
            noTitle = true;
            continue;
        } else if (arg == "--cutscene") {
            cutscene = next();
            continue;
        } else if (arg == "--debug") {
            debug = true;
            continue;
        } else if (arg == "--lang") {
            lang = next();
            continue;
        } else if (arg == "--view-h") {
            viewH = std::stoi(next());
            continue;
        } else if (arg == "--touch") {
            touch = true;
            continue;
        } else if (arg == "--fullscreen") {
            fullscreen = true;
            continue;
        } else if (arg == "--window") {
            window.x = std::stoi(next());
            window.y = std::stoi(next());
            continue;
        } else {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Unknown argument %s", arg.c_str());
            return false;
        }
        enabled = true;
    }
    if (enabled && !ticks) {
        ticks = shots.empty() ? 600 : shots.rbegin()->first + 1;
    }
    return true;
}

bool Game::create(int argc, char *argv[]) {
    if (argv && !_auto.parse(argc, argv)) {
        return false;
    }
    if (_auto.listQuests) {
        QuestState story;
        story.loadQuests();
        for (auto &q: story.quests) {
            std::printf("%-8s %-20s %s\n", q.id.c_str(), q.screen.c_str(), q.name.c_str());
        }
        std::exit(story.quests.empty() ? 1 : 0);
    }

    SDL_SetLogPriorities(_auto.enabled ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_INFO);

#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif

    SDL_SetAppMetadata("Колобок", "0.4.5", "dev.cogitor.kolobok");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't initialize SDL: %s", SDL_GetError());
        return false;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Init success");

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "No gamepad support: %s", SDL_GetError());
    } else {
        // the plug and pull of a pad are events like any other
        SDL_SetJoystickEventsEnabled(true);
        SDL_SetGamepadEventsEnabled(true);
    }

    if (_auto.pads) {
        listPads();
        std::exit(0);
    }

    uint32_t flags = SDL_WINDOW_RESIZABLE;
#ifdef __ANDROID__
    flags |= SDL_WINDOW_FULLSCREEN;
#else
    if (_auto.fullscreen && !_auto.enabled) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
#endif
    _window = SDL_CreateWindow("Колобок", _auto.window.x, _auto.window.y, flags);
    if (_window == nullptr) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't create SDL Window: %s", SDL_GetError());
        destroy();
        return false;
    }

    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Window created");

    _renderer = SDL_CreateRenderer(_window, nullptr);
    if (!_renderer) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Failed to create renderer: %s", SDL_GetError());
        destroy();
        return false;
    }

    fitView();

    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Renderer created");

    // SDL3_image initializes automatically, no explicit init needed

    // Initialize SDL_mixer
    if (!MIX_Init()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "SDL_mixer could not initialize! SDL_mixer Error: %s", SDL_GetError());
    } else {
        _mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!_mixer) {
            SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "MIX_CreateMixerDevice failed: %s", SDL_GetError());
            MIX_Quit();
        }
    }

    return true;
}

void Game::fitView() {
    if (_auto.viewH > 0) {
        VIEW_H = std::clamp(_auto.viewH, WORLD_Y + WORLD_H + 8, 360);
    }
#ifdef __ANDROID__
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(_renderer, &w, &h);
    if (w > 0 && h > 0 && _auto.viewH <= 0) {
        // the world spans the whole width; a screen even wider than 20:9 gets bars at the sides
        VIEW_H = std::clamp(int(std::lround(double(VIEW_W) * h / w)), WORLD_Y + WORLD_H + 8, 360);
    }
#endif
    SDL_SetRenderLogicalPresentation(_renderer, VIEW_W, VIEW_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    createScene();
}

void Game::createScene() {
    if (_scene) {
        SDL_DestroyTexture(_scene);
    }
    _scene = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                               VIEW_W * SCENE_SCALE, VIEW_H * SCENE_SCALE);
    if (!_scene) {
        SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "No render target, drawing straight to the window: %s", SDL_GetError());
        return;
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(_scene, SDL_SCALEMODE_LINEAR);
#endif
}

void Game::screenshot(const std::string &path) {
    int w, h;
    SDL_GetCurrentRenderOutputSize(_renderer, &w, &h);
    SDL_Rect rect = {0, 0, w, h};
    SDL_Surface *surface = SDL_RenderReadPixels(_renderer, &rect);
    if (surface) {
        IMG_SavePNG(surface, path.c_str());
        SDL_DestroySurface(surface);
    }
}

int Game::run() {
    lang::init(_auto.lang);
    GameContext ctx{_renderer};
#ifdef __ANDROID__
    ctx.touch = true;
#else
    ctx.touch = _auto.touch;
#endif
    ctx.hidePads = Save::hidePads();
    ctx.font = std::make_shared<Font>();
    ctx.font->load(ctx, "assets/images/tiles.png");
    ctx.fx = std::make_shared<Texture>();
    if (ctx.fx->load(ctx, "assets/hd/fx.png")) {
        ctx.fx.reset();
    } else {
        ctx.fx->setSmooth();
        ctx.fxFrame = ctx.fx->getWidth() / 8;
    }
    ctx.glow = std::make_shared<Texture>();
    if (ctx.glow->createGlow(ctx, 64)) {
        ctx.glow.reset();
    }
    ctx.flame = std::make_shared<Texture>();
    if (ctx.flame->createFlame(ctx, 48, 96)) {
        ctx.flame.reset();
    }
    ctx.pad = std::make_shared<Texture>();
    if (ctx.pad->load(ctx, "assets/hd/touch.png")) {
        ctx.pad.reset();
    } else {
        ctx.pad->setSmooth();
    }
    if (_mixer) {
        ctx.audio = std::make_shared<Audio>(_mixer);
    }

    ctx.quest.loadCatalog(ctx);
    ctx.quest.loadQuests();
#ifdef NDEBUG
    ctx.quest.debug = _auto.debug;
#else
    ctx.quest.debug = true;
#endif
    ctx.coins = _auto.coins;
    std::string screen = _auto.screen;
    std::optional<SDL_Point> start;
    if (!_auto.quest.empty()) {
        int index = ctx.quest.questIndex(_auto.quest);
        if (index < 0) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No quest %s, see --list-quests", _auto.quest.c_str());
            return 1;
        }
        ctx.quest.jump(ctx, index);
        ctx.quest.jumped = false;
        ctx.quest.travel.clear();
        screen = ctx.quest.quests[index].screen;
        start = ctx.quest.quests[index].pos;
    }
    for (auto &item: splitList(_auto.give)) {
        ctx.quest.take(item);
    }
    for (auto &flag: splitList(_auto.flags)) {
        ctx.quest.flags.insert(flag);
    }

    ScreenManager screenManager;
    screenManager.loadScreens();
    ctx.quest.countCoins(screenManager.screens());
    ctx.quest.resyncCoinsFound(ctx, screenManager.screens());

    // autopilot / --quest skip the Continue/New dialog and do not touch the save
    const bool ignoreSave = _auto.enabled || !_auto.quest.empty();
    std::optional<SaveData> pendingSave;
    if (!ignoreSave && Save::exists()) {
        pendingSave = Save::read();
        if (!pendingSave) {
            Save::clear(); // corrupt / unreadable file
        }
    }

    if (!screenManager.load(ctx, screenManager.indexOf(screen))) {
        return 1;
    }

    auto player = std::make_shared<Player>();
    if (player->load(ctx, "assets/hd/hero.png")) {
        return 1;
    }
    auto spawn = screenManager.map()->spawn().value_or(SDL_Point{10, 96});
    if (start) {
        spawn = *start;
    }
    if (_auto.hasPos) {
        spawn = _auto.pos;
    }
    player->placeAt(spawn.x, spawn.y);
    if (_auto.energy >= 0) {
        ctx.energy = _auto.energy;
    }
    ctx.objects.emplace_back(player);
    Hud hud;
    std::stable_sort(ctx.objects.begin(), ctx.objects.end(), OrderedLess<GameObject>());

    if (!_auto.enabled && _mixer) {
        ctx.audio->startMusic();
    }

    const uint32_t MS_PER_UPDATE = 1000 / 60;
    uint64_t lastTime = SDL_GetTicks(), lag = 0;
    int tick = 0;

    bool keyLeft = false, keyRight = false, keyJump = false, keyEnter = false;
    Gamepad gamepad;
    // a pad that was plugged in before the game started is waiting in the device list, not in the queue
    gamepad.acquire();
    Overlay overlay;
    Cutscene cutscene;
    const SDL_Point playSpawn = spawn;
    auto keepPlayerOn = [&](const std::string &name, int x, int y) {
        if (!screenManager.load(ctx, screenManager.indexOf(name))) {
            return;
        }
        if (std::find(ctx.objects.begin(), ctx.objects.end(), player) == ctx.objects.end()) {
            ctx.objects.emplace_back(player);
        }
        std::stable_sort(ctx.objects.begin(), ctx.objects.end(), OrderedLess<GameObject>());
        player->placeAt(x, y);
    };
    bool wantTitle = !ignoreSave && !_auto.noTitle && _auto.cutscene.empty();
    if (_auto.cutscene == "title") {
        wantTitle = true;
    }
    if (_auto.cutscene == "finale") {
        ctx.quest.flags.insert("kletka");
        ctx.quest.flags.insert("koschei");
        keepPlayerOn("hall_throne", 400, 180);
        ctx.quest.won = true;
        ctx.quest.wonAt = 0; // startFinale stamps the real clock on the first update
        wantTitle = false;
    }
    if (wantTitle) {
        // dedicated splash with friends from every tale — not the playable meadow
        keepPlayerOn("title", 40, 180);
        cutscene.startTitle(ctx, *player);
    } else if (pendingSave) {
        overlay.openBoot();
    }
    bool finaleStarted = false;
    bool seekingGold = false; // after the feast: still hunting the last coins
    int lastSavedScreen = screenManager.getCurrentScreen();
    auto writeSave = [&]() -> bool {
        // never snapshot the title splash or an unapplied boot choice over a real save
        if (ignoreSave || cutscene.kind() == CutsceneKind::Title) {
            return false;
        }
        if (overlay.kind() == OverlayKind::Boot && pendingSave) {
            return false;
        }
        if (!Save::write(Save::capture(ctx, screenManager.screenName(), player->getX(), player->getY()))) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Save failed");
            return false;
        }
        lastSavedScreen = screenManager.getCurrentScreen();
        return true;
    };
    auto openPauseMenu = [&]() {
        writeSave();
        overlay.openPause();
    };
    auto applyLoadedSave = [&](const SaveData &data) {
        Save::apply(ctx, data);
        ctx.quest.resyncCoinsFound(ctx, screenManager.screens());
        keepPlayerOn(data.screen, data.x, data.y);
        lastSavedScreen = screenManager.getCurrentScreen();
        seekingGold = false;
        // finished save: do not replay Firebird flight / feast
        if (data.won) {
            finaleStarted = true;
            // epilogue: keep looking for gold if any is still missing
            seekingGold = !ctx.quest.allCoinsFound(ctx);
        } else {
            ctx.quest.checkWin(ctx);
        }
    };
    auto goToTitle = [&]() {
        finaleStarted = false;
        seekingGold = false;
        ctx.coins = 0;
        ctx.coinsFound = 0;
        ctx.energy = GameContext::MAX_ENERGY;
        ctx.collected.clear();
        ctx.quest.flags.clear();
        ctx.quest.bag.clear();
        ctx.quest.selected = 0;
        ctx.quest.dropped.clear();
        ctx.quest.deaths = 0;
        ctx.quest.won = false;
        ctx.quest.wonAt = 0;
        ctx.quest.messages.clear();
        ctx.quest.travel.clear();
        ctx.control = Control{};
        pendingSave = Save::read();
        keepPlayerOn("title", 40, 180);
        cutscene.startTitle(ctx, *player);
    };
    auto startFreshGame = [&]() {
        Save::clear();
        pendingSave.reset();
        finaleStarted = false;
        seekingGold = false;
        cutscene.stop();
        ctx.coins = 0;
        ctx.coinsFound = 0;
        ctx.energy = GameContext::MAX_ENERGY;
        ctx.collected.clear();
        ctx.quest.flags.clear();
        ctx.quest.bag.clear();
        ctx.quest.selected = 0;
        ctx.quest.dropped.clear();
        ctx.quest.deaths = 0;
        ctx.quest.won = false;
        ctx.quest.wonAt = 0;
        ctx.quest.messages.clear();
        ctx.quest.travel.clear();
        ctx.control = Control{};
        keepPlayerOn("meadow", playSpawn.x, playSpawn.y);
        lastSavedScreen = screenManager.getCurrentScreen();
    };
    auto endTitle = [&]() {
        if (!cutscene.trySkipTitle(ctx, *player, playSpawn.x, playSpawn.y)) {
            return;
        }
        // leave the splash: the real game starts on the oak meadow (or a save)
        keepPlayerOn("meadow", playSpawn.x, playSpawn.y);
        if (pendingSave) {
            overlay.openBoot();
        }
    };
    std::map<int64_t, std::pair<float, float>> activeFingers;
    std::set<int64_t> finaleFingers;
    bool finaleMouseDown = false;
    bool finaleInputBlocked = false;
    while (true) {
        uint64_t now = SDL_GetTicks();
        lag += (now - lastTime);
        lastTime = now;
        if (_auto.enabled) {
            lag = MS_PER_UPDATE;
        }
        // prevent huge lag spike after returning from background
        lag = std::min(lag, uint64_t(250));

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                writeSave();
#ifdef __ANDROID__
                androidQuitProcess();
#endif
                return 0;
            }
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET) {
                createScene();
            }
            if (event.type == SDL_EVENT_WINDOW_RESIZED) {
                fitView();
            }
            if (!overlay.blocksWorld() && !ctx.quest.menu &&
                cutscene.kind() == CutsceneKind::Finale && cutscene.feastReady(ctx)) {
                bool dismiss = false;
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && !(event.key.mod & SDL_KMOD_ALT)) {
                    auto key = event.key.scancode;
                    dismiss = key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER ||
                              key == SDL_SCANCODE_SPACE || key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK;
                }
                if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.which == gamepad.id()) {
                    auto button = SDL_GamepadButton(event.gbutton.button);
                    auto action = padAction(button, PadContext::overlay);
                    dismiss = action == PadAction::menuConfirm || action == PadAction::menuCancel ||
                              padAction(button, PadContext::play) == PadAction::use;
                }
                bool pointer = event.type == SDL_EVENT_FINGER_DOWN || event.type == SDL_EVENT_FINGER_MOTION ||
                               event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                               event.type == SDL_EVENT_MOUSE_BUTTON_UP || event.type == SDL_EVENT_MOUSE_MOTION;
                if (event.type == SDL_EVENT_FINGER_DOWN) {
                    ctx.touch = true;
                    finaleFingers.insert(int64_t(event.tfinger.fingerID));
                } else if (event.type == SDL_EVENT_FINGER_UP) {
                    dismiss = finaleFingers.erase(int64_t(event.tfinger.fingerID)) > 0;
                }
                if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
                    event.button.which != SDL_TOUCH_MOUSEID && event.button.button == SDL_BUTTON_LEFT) {
                    dismiss = event.type == SDL_EVENT_MOUSE_BUTTON_UP && finaleMouseDown;
                    finaleMouseDown = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                }
                if (dismiss && cutscene.trySkipFinale(ctx)) {
                    keyLeft = keyRight = keyJump = keyEnter = false;
                    activeFingers.clear();
                    finaleFingers.clear();
                    finaleMouseDown = false;
                    finaleInputBlocked = true;
                    writeSave();
                    // all gold: celebrate and leave; otherwise choose end vs keep hunting
                    if (ctx.quest.allCoinsFound(ctx)) {
                        overlay.openGoldDone();
                    } else {
                        seekingGold = true;
                        overlay.openFeastChoice();
                    }
                    continue;
                }
                if (pointer) {
                    continue;
                }
            }
#ifdef __ANDROID__
            if (event.type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
                ctx.control = Control{};
                writeSave();
            }
            if (event.type == SDL_EVENT_DID_ENTER_FOREGROUND) {
                lastTime = SDL_GetTicks();
                lag = 0;
            }
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == SDL_SCANCODE_AC_BACK) {
                if (overlay.blocksWorld()) {
                    bool quitGame = false, doSave = false, loadSave = false, newGame = false, endTale = false;
                    overlay.key(ctx, SDL_SCANCODE_ESCAPE, &quitGame, &doSave, &loadSave, &newGame, &endTale);
                    if (endTale) {
                        writeSave();
                        goToTitle();
                    }
                    if (quitGame) {
                        writeSave();
#ifdef __ANDROID__
                        androidQuitProcess();
#endif
                        return 0;
                    }
                } else if (ctx.quest.menu) {
                    ctx.quest.menuKey(ctx, SDL_SCANCODE_ESCAPE);
                } else if (ctx.quest.dialogOpen()) {
                    ctx.quest.advance(ctx);
                } else {
                    openPauseMenu();
                }
                continue;
            }
#endif
            // a tap on a bag slot picks it, on the language badge switches the language
            auto tap = [&](float x, float y) {
                auto l = Hud::layout();
                SDL_FPoint p{x, y};
                if (SDL_PointInRectFloat(&p, &l.lang)) {
                    lang::toggle();
                    return true;
                }
                if (SDL_PointInRectFloat(&p, &l.music)) {
                    ctx.audio->toggleMusic();
                    return true;
                }
                if (ctx.touch && SDL_PointInRectFloat(&p, &l.menu)) {
                    if (cutscene.kind() == CutsceneKind::Title) {
                        endTitle();
                    } else if (!overlay.blocksWorld()) {
                        openPauseMenu();
                    }
                    return true;
                }
                for (int i = 0; i < Hud::BAG_SLOTS; ++i) {
                    if (SDL_PointInRectFloat(&p, &l.slots[i])) {
                        ctx.control.slot = i;
                        return true;
                    }
                }
                return false;
            };
            auto applyOverlayFlags = [&](bool quitGame, bool doSave, bool loadSave, bool newGame,
                                         bool endTale) -> bool {
                if (doSave && writeSave()) {
                    overlay.markSaved(ctx.millis);
                }
                if (loadSave && pendingSave) {
                    applyLoadedSave(*pendingSave);
                    pendingSave.reset();
                }
                if (newGame) {
                    startFreshGame();
                }
                if (endTale) {
                    writeSave();
                    goToTitle();
                }
                if (quitGame) {
                    writeSave();
#ifdef __ANDROID__
                    androidQuitProcess();
#endif
                    return true;
                }
                return false;
            };

            bool fromTouch = (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.which == SDL_TOUCH_MOUSEID) ||
                             ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
                              event.button.which == SDL_TOUCH_MOUSEID);
            if (!fromTouch && (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                               event.type == SDL_EVENT_MOUSE_MOTION)) {
                // SDL3: mouse is window pixels; map into VIEW_W×VIEW_H (letterbox / scale)
                SDL_ConvertEventToRenderCoordinates(_renderer, &event);
                float x = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.x : event.button.x;
                float y = event.type == SDL_EVENT_MOUSE_MOTION ? event.motion.y : event.button.y;
                if (overlay.kind() == OverlayKind::Story) {
                    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                        if (overlay.pointerDown(ctx, x, y)) {
                            activeFingers[-1] = {x, y};
                            continue;
                        }
                    } else if (event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
                        if (overlay.pointerMove(ctx, x, y)) {
                            activeFingers[-1] = {x, y};
                            continue;
                        }
                    } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
                        overlay.pointerUp();
                    }
                }
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && overlay.blocksWorld() && ctx.touch) {
                    bool quitGame = false, doSave = false, loadSave = false, newGame = false, endTale = false;
                    if (overlay.touch(ctx, x, y, &quitGame, &doSave, &loadSave, &newGame, &endTale)) {
                        // Story chrome UP/DOWN must stay in activeFingers for hold-to-scroll
                        if (overlay.kind() == OverlayKind::Story) {
                            activeFingers[-1] = {x, y};
                        }
                        if (applyOverlayFlags(quitGame, doSave, loadSave, newGame, endTale)) {
                            return 0;
                        }
                        continue;
                    }
                }
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && tap(x, y)) {
                    continue;
                }
                if (event.type == SDL_EVENT_MOUSE_BUTTON_UP || (event.type == SDL_EVENT_MOUSE_MOTION && !(event.motion.state & SDL_BUTTON_LMASK))) {
                    activeFingers.erase(-1);
                } else {
                    activeFingers[-1] = {x, y};
                }
            }

            if (event.type == SDL_EVENT_FINGER_DOWN || event.type == SDL_EVENT_FINGER_MOTION || event.type == SDL_EVENT_FINGER_UP) {
                // fingers come in fractions of the window, the picture may have bars at the sides
                int w = 0, h = 0;
                SDL_GetWindowSize(_window, &w, &h);
                float x = 0, y = 0;
                SDL_RenderCoordinatesFromWindow(_renderer, event.tfinger.x * float(w), event.tfinger.y * float(h), &x, &y);
                ctx.touch = true;
                int64_t fingerId = int64_t(event.tfinger.fingerID);
                if (event.type == SDL_EVENT_FINGER_UP) {
                    activeFingers.erase(fingerId);
                    if (overlay.kind() == OverlayKind::Story) {
                        overlay.pointerUp();
                    }
                } else if (event.type == SDL_EVENT_FINGER_MOTION && overlay.kind() == OverlayKind::Story) {
                    activeFingers[fingerId] = {x, y};
                    if (overlay.pointerMove(ctx, x, y)) {
                        continue;
                    }
                } else if (event.type == SDL_EVENT_FINGER_DOWN && overlay.blocksWorld()) {
                    bool quitGame = false, doSave = false, loadSave = false, newGame = false, endTale = false;
                    bool handled = overlay.touch(ctx, x, y, &quitGame, &doSave, &loadSave, &newGame, &endTale);
                    // keep the finger: Story UP/DOWN pads scroll while held via tickScroll
                    if (overlay.kind() == OverlayKind::Story) {
                        activeFingers[fingerId] = {x, y};
                    }
                    if (handled) {
                        if (applyOverlayFlags(quitGame, doSave, loadSave, newGame, endTale)) {
                            return 0;
                        }
                        continue;
                    }
                } else if (event.type == SDL_EVENT_FINGER_DOWN && tap(x, y)) {
                    continue;
                } else if (event.type == SDL_EVENT_FINGER_DOWN || activeFingers.contains(fingerId)) {
                    activeFingers[fingerId] = {x, y};
                }
            }

            gamepad.handleEvent(event);

            auto handleOverlayKey = [&](SDL_Scancode key) {
                bool quitGame = false, doSave = false, loadSave = false, newGame = false, endTale = false;
                if (!overlay.key(ctx, key, &quitGame, &doSave, &loadSave, &newGame, &endTale)) {
                    return false;
                }
                return applyOverlayFlags(quitGame, doSave, loadSave, newGame, endTale);
            };

            if (overlay.blocksWorld()) {
                if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                    if (handleOverlayKey(event.key.scancode)) {
                        return 0;
                    }
                }
                if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.which == gamepad.id()) {
                    auto ctxPad = (overlay.kind() == OverlayKind::QuitAsk ||
                                   overlay.kind() == OverlayKind::NewGameAsk ||
                                   overlay.kind() == OverlayKind::GoldDone)
                                          ? PadContext::quitQuestion
                                          : PadContext::overlay;
                    auto action = padAction((SDL_GamepadButton) event.gbutton.button, ctxPad);
                    SDL_Scancode key = SDL_SCANCODE_UNKNOWN;
                    if (overlay.kind() == OverlayKind::QuitAsk ||
                        overlay.kind() == OverlayKind::NewGameAsk ||
                        overlay.kind() == OverlayKind::GoldDone) {
                        if (action == PadAction::quitYes ||
                            (overlay.kind() == OverlayKind::GoldDone &&
                             (action == PadAction::menuConfirm || action == PadAction::menuCancel))) {
                            key = SDL_SCANCODE_RETURN;
                        } else if (action == PadAction::quitNo) {
                            key = SDL_SCANCODE_ESCAPE;
                        }
                    } else if (overlay.kind() == OverlayKind::Story) {
                        switch (event.gbutton.button) {
                            case SDL_GAMEPAD_BUTTON_DPAD_UP:
                                key = SDL_SCANCODE_UP;
                                break;
                            case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
                                key = SDL_SCANCODE_DOWN;
                                break;
                            case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
                                key = SDL_SCANCODE_LEFT;
                                break;
                            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
                                key = SDL_SCANCODE_RIGHT;
                                break;
                            case SDL_GAMEPAD_BUTTON_EAST:
                            case SDL_GAMEPAD_BUTTON_START:
                                key = SDL_SCANCODE_ESCAPE;
                                break;
                            default:
                                break;
                        }
                    } else {
                        key = padMenuScancode(action);
                    }
                    if (key != SDL_SCANCODE_UNKNOWN && handleOverlayKey(key)) {
                        return 0;
                    }
                }
                continue;
            }
            if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
                bool down = event.type == SDL_EVENT_KEY_DOWN;
                if (down && ctx.quest.menuKey(ctx, event.key.scancode)) {
                    ctx.control = Control{};
                    continue;
                }
                switch (event.key.scancode) {
                    case SDL_SCANCODE_LEFT:
                    case SDL_SCANCODE_Z:
                        keyLeft = down;
                        break;
                    case SDL_SCANCODE_RIGHT:
                    case SDL_SCANCODE_X:
                        keyRight = down;
                        break;
                    case SDL_SCANCODE_SPACE:
                    case SDL_SCANCODE_UP:
                        if (down && !event.key.repeat && cutscene.kind() == CutsceneKind::Title) {
                            endTitle();
                            break;
                        }
                        keyJump = down;
                        break;
                    case SDL_SCANCODE_RETURN:
                        if (down && (event.key.mod & SDL_KMOD_ALT)) {
                            if (!event.key.repeat) {
                                toggleFullscreen();
                            }
                            break;
                        }
                        if (down && !event.key.repeat && cutscene.kind() == CutsceneKind::Title) {
                            endTitle();
                            break;
                        }
                        keyEnter = down;
                        break;
                    case SDL_SCANCODE_1:
                    case SDL_SCANCODE_2:
                    case SDL_SCANCODE_3:
                    case SDL_SCANCODE_4:
                    case SDL_SCANCODE_5:
                    case SDL_SCANCODE_6:
                        if (down) {
                            ctx.control.slot = event.key.scancode - SDL_SCANCODE_1;
                        }
                        break;
                    case SDL_SCANCODE_Q:
                        if (down) {
                            ctx.control.slotStep = -1;
                        }
                        break;
                    case SDL_SCANCODE_E:
                    case SDL_SCANCODE_TAB:
                        if (down) {
                            ctx.control.slotStep = 1;
                        }
                        break;
                    case SDL_SCANCODE_F3:
                        if (down && !event.key.repeat) {
                            lang::toggle();
                        }
                        break;
                    case SDL_SCANCODE_M:
                        if (down && !event.key.repeat) {
                            ctx.audio->toggleMusic();
                        }
                        break;
                    case SDL_SCANCODE_F11:
                        if (down && !event.key.repeat) {
                            toggleFullscreen();
                        }
                        break;
                    case SDL_SCANCODE_ESCAPE:
                        if (down && !event.key.repeat) {
                            if (cutscene.kind() == CutsceneKind::Title) {
                                endTitle();
                            } else {
                                openPauseMenu();
                            }
                            keyLeft = keyRight = keyJump = keyEnter = false;
                            activeFingers.clear();
                            ctx.control = Control{};
                        }
                        break;
                    default:
                        break;
                }
            }
            if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.which == gamepad.id() && !_auto.enabled) {
                if (cutscene.kind() == CutsceneKind::Title) {
                    auto action = padAction((SDL_GamepadButton) event.gbutton.button, PadContext::play);
                    if (action == PadAction::jump || action == PadAction::use || action == PadAction::quit) {
                        endTitle();
                        keyLeft = keyRight = keyJump = keyEnter = false;
                        activeFingers.clear();
                        ctx.control = Control{};
                        continue;
                    }
                }
                auto action = padAction((SDL_GamepadButton) event.gbutton.button,
                                        ctx.quest.menu ? PadContext::questMenu : PadContext::play);
                switch (action) {
                    case PadAction::menuUp:
                    case PadAction::menuDown:
                    case PadAction::menuConfirm:
                    case PadAction::menuCancel:
                        // the quest list only understands keys
                        ctx.quest.menuKey(ctx, padMenuScancode(action));
                        ctx.control = Control{};
                        break;
                    case PadAction::quit:
                        openPauseMenu();
                        keyLeft = keyRight = keyJump = keyEnter = false;
                        activeFingers.clear();
                        ctx.control = Control{};
                        break;
                    case PadAction::language:
                        lang::toggle();
                        break;
                    case PadAction::slotPrev:
                        ctx.control.slotStep = -1;
                        break;
                    case PadAction::slotNext:
                        ctx.control.slotStep = 1;
                        break;
                    default:
                        break;
                }
            }
        }

        ctx.padConnected = gamepad.connected();
        bool showPads = ctx.touch && !(ctx.hidePads && ctx.padConnected);

        bool touched[TOUCH_KEYS]{};
        auto layout = Hud::layout();
        for (const auto &[id, pos]: activeFingers) {
            SDL_FPoint p{float(pos.first), float(pos.second)};
            bool onKey = false;
            if (showPads) {
                for (int k = 0; k < TOUCH_KEYS; ++k) {
                    if (SDL_PointInRectFloat(&p, &layout.keys[k])) {
                        touched[k] = onKey = true;
                    }
                }
                // a tap anywhere else in the world is a jump
                if (!onKey && p.y >= WORLD_Y && p.y < WORLD_Y + WORLD_H) {
                    touched[TOUCH_JUMP] = true;
                }
            }
        }

        // the autopilot holds its keys until its next entry; the title demo drives the hero itself
        PadHeld held = padHeld(gamepad.controller());
        if (overlay.kind() == OverlayKind::Story) {
            int dir = 0;
            const bool *keys = SDL_GetKeyboardState(nullptr);
            if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) {
                dir = 1;
            }
            if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) {
                dir = -1;
            }
            if (auto *pad = gamepad.controller()) {
                if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) {
                    dir = 1;
                }
                if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP)) {
                    dir = -1;
                }
            }
            if (ctx.touch && !(ctx.hidePads && ctx.padConnected)) {
                for (const auto &[id, pos]: activeFingers) {
                    SDL_FPoint p{float(pos.first), float(pos.second)};
                    if (SDL_PointInRectFloat(&p, &layout.keys[TOUCH_JUMP])) {
                        dir = -1;
                    }
                    if (SDL_PointInRectFloat(&p, &layout.keys[TOUCH_RIGHT])) {
                        dir = 1;
                    }
                }
            }
            overlay.tickScroll(ctx, dir);
        }
        if (cutscene.kind() == CutsceneKind::Title) {
            // phone has no Enter: tap the screen / jump / action / use all start the game
            // (must run even while drivesHero — otherwise Android can never leave the splash)
            if (keyEnter || keyJump || touched[TOUCH_ENTER] || touched[TOUCH_JUMP] ||
                touched[TOUCH_LEFT] || touched[TOUCH_RIGHT] ||
                touched[TOUCH_JUMP_LEFT] || touched[TOUCH_JUMP_RIGHT] || held.use || held.jump) {
                endTitle();
            }
        } else if (!_auto.enabled) {
            // the stick is polled, not event driven: it has no repeats and no dead keys,
            // and a pad that was pulled out holds nothing anymore
            ctx.control.moveLeft = keyLeft || touched[TOUCH_LEFT] || touched[TOUCH_JUMP_LEFT] || held.left;
            ctx.control.moveRight = keyRight || touched[TOUCH_RIGHT] || touched[TOUCH_JUMP_RIGHT] || held.right;
            ctx.control.jump = keyJump || touched[TOUCH_JUMP] || touched[TOUCH_JUMP_LEFT] ||
                               touched[TOUCH_JUMP_RIGHT] || held.jump;
            ctx.control.enter = keyEnter || touched[TOUCH_ENTER] || held.use;
        }
        if (finaleInputBlocked) {
            const bool *keys = SDL_GetKeyboardState(nullptr);
            finaleInputBlocked = keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER] ||
                                 keys[SDL_SCANCODE_SPACE] || held.use || held.jump;
            ctx.control = Control{};
        }

        while (lag >= MS_PER_UPDATE) {
            if (_auto.enabled) {
                if (auto it = _auto.keys.find(tick); it != _auto.keys.end() && it->second.find('M') != std::string::npos) {
                    ctx.quest.menuKey(ctx, SDL_SCANCODE_F2);
                } else if (it != _auto.keys.end() && ctx.quest.menu) {
                    for (char c: it->second) {
                        ctx.quest.menuKey(ctx, c == 'U' ? SDL_SCANCODE_UP : c == 'D' ? SDL_SCANCODE_DOWN
                                                                                    : c == 'E' ? SDL_SCANCODE_RETURN
                                                                                               : SDL_SCANCODE_UNKNOWN);
                    }
                } else if (it != _auto.keys.end() && it->second.find('X') != std::string::npos) {
                    openPauseMenu();
                } else if (it != _auto.keys.end() && overlay.blocksWorld()) {
                    for (char c: it->second) {
                        SDL_Scancode k = c == 'U' ? SDL_SCANCODE_UP : c == 'D' ? SDL_SCANCODE_DOWN
                                                                              : c == 'E' ? SDL_SCANCODE_RETURN
                                                                                         : SDL_SCANCODE_UNKNOWN;
                        if (k != SDL_SCANCODE_UNKNOWN) {
                            overlay.key(ctx, k, nullptr, nullptr, nullptr, nullptr);
                        }
                    }
                } else if (it != _auto.keys.end()) {
                    ctx.control.moveLeft = it->second.find('L') != std::string::npos;
                    ctx.control.moveRight = it->second.find('R') != std::string::npos;
                    ctx.control.jump = it->second.find('J') != std::string::npos;
                    ctx.control.enter = it->second.find('E') != std::string::npos;
                    auto digit = it->second.find_first_of("123456");
                    if (digit != std::string::npos) {
                        ctx.control.slot = it->second[digit] - '1';
                    }
                }
                ctx.millis = tick * MS_PER_UPDATE;
            } else {
                ctx.millis = SDL_GetTicks();
            }

            // the world waits while the quest menu or an overlay is open
            if (ctx.quest.menu || overlay.blocksWorld()) {
                ctx.dropHoldTicks = 0;
            }
            if (!ctx.quest.menu && !overlay.blocksWorld()) {
                if (ctx.quest.jumped) {
                    cutscene.stop();
                    finaleStarted = false;
                    ctx.quest.wonAt = 0;
                }
                if (cutscene.kind() != CutsceneKind::Title) {
                    ctx.quest.checkWin(ctx);
                    if (ctx.quest.won && !finaleStarted) {
                        cutscene.startFinale(ctx);
                        finaleStarted = true;
                        seekingGold = false;
                    } else if (seekingGold && ctx.quest.allCoinsFound(ctx) &&
                               overlay.kind() == OverlayKind::None) {
                        // finished the gold hunt after the feast
                        writeSave();
                        overlay.openGoldDone();
                    }
                }
                if (cutscene.active()) {
                    cutscene.update(ctx, *player);
                }
                for (size_t i = 0; i < ctx.objects.size(); ++i) {
                    ctx.objects[i]->update(ctx);
                }
                screenManager.update(ctx, *player);
                if (!ignoreSave && !cutscene.drivesHero() &&
                    screenManager.getCurrentScreen() != lastSavedScreen) {
                    lastSavedScreen = screenManager.getCurrentScreen();
                    writeSave();
                }
            }

            if (_auto.trace && tick % 5 == 0) {
                std::printf("tick=%d screen=%d x=%d y=%d coins=%d\n", tick, screenManager.getCurrentScreen(),
                            player->getX(), player->getY(), ctx.coins);
            }
            lag -= MS_PER_UPDATE;
            ++tick;
        }

        if (!_auto.enabled) {
            // animations follow the clock between updates too, on a fast display they stay smooth
            ctx.millis = SDL_GetTicks();
        } else if (tick < _auto.ticks && !_auto.shots.count(tick - 1)) {
            // nothing to show: the autopilot only draws the frames it shoots
            continue;
        }
        if (_scene) {
            SDL_SetRenderTarget(_renderer, _scene);
            SDL_SetRenderScale(_renderer, SCENE_SCALE, SCENE_SCALE);
        }
        SDL_SetRenderViewport(_renderer, nullptr);
        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
        SDL_RenderClear(_renderer);
        // the world keeps its own 640x240 coordinates and is clipped to its band of the screen
        SDL_Rect world{0, WORLD_Y, VIEW_W, WORLD_H};
        SDL_SetRenderViewport(_renderer, &world);
        SDL_SetRenderDrawColor(_renderer, ctx.background.r, ctx.background.g, ctx.background.b, 255);
        SDL_RenderFillRect(_renderer, nullptr);
        for (auto &obj: ctx.objects) {
            obj->draw(ctx);
        }
        // Firebird + fireworks under speech bubbles / HUD
        if (cutscene.kind() == CutsceneKind::Finale) {
            cutscene.draw(ctx);
        }
        for (auto &obj: ctx.objects) {
            obj->drawOverlay(ctx);
        }
        SDL_SetRenderViewport(_renderer, nullptr);
        hud.draw(ctx, ctx.touch && overlay.kind() == OverlayKind::None &&
                              cutscene.kind() != CutsceneKind::Title &&
                              !(ctx.hidePads && ctx.padConnected));
        if (cutscene.kind() == CutsceneKind::Title) {
            cutscene.draw(ctx);
        }
        overlay.draw(ctx);
        if (_scene) {
            SDL_SetRenderTarget(_renderer, nullptr);
            SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
            SDL_RenderClear(_renderer);
            SDL_RenderTexture(_renderer, _scene, nullptr, nullptr);
        }

        if (_auto.enabled) {
            if (auto it = _auto.shots.find(tick - 1); it != _auto.shots.end()) {
                screenshot(it->second);
            }
            if (tick >= _auto.ticks) {
                std::printf("done tick=%d screen=%d x=%d y=%d dead=%d coins=%d energy=%d\n", tick,
                        screenManager.getCurrentScreen(), player->getX(), player->getY(), player->isDead(), ctx.coins,
                        ctx.energy);
                std::string bag, flags;
                for (auto &item: ctx.quest.bag) {
                    bag += (bag.empty() ? "" : ",") + item;
                }
                for (auto &flag: ctx.quest.flags) {
                    flags += (flags.empty() ? "" : ",") + flag;
                }
                std::printf("quest bag=%s flags=%s deaths=%d won=%d\n", bag.c_str(), flags.c_str(), ctx.quest.deaths,
                            ctx.quest.won);
                return 0;
            }
            continue;
        }

        SDL_RenderPresent(_renderer);

#ifndef __ANDROID__
        // on desktop without working VSync, cap the frame rate
        long delta = (long) MS_PER_UPDATE - (long) (SDL_GetTicks() - now);
        if (delta > 0) {
            SDL_Delay(delta);
        }
#endif
    }
}

void Game::listPads() {
    int count = 0;
    SDL_JoystickID *joysticks = SDL_GetJoysticks(&count);
    std::printf("video driver: %s, joystick devices: %d\n", SDL_GetCurrentVideoDriver(), count);
    for (int i = 0; i < count; ++i) {
        SDL_JoystickID instanceId = joysticks[i];
        SDL_Joystick *j = SDL_OpenJoystick(instanceId);
        if (!j) {
            std::printf("%d: cannot open: %s\n", i, SDL_GetError());
            continue;
        }
        std::printf("%d: %s  gamepad=%s  buttons=%d axes=%d balls=%d hats=%d\n", i,
                    SDL_GetJoystickName(j), SDL_IsGamepad(instanceId) ? "yes" : "NO",
                    SDL_GetNumJoystickButtons(j), SDL_GetNumJoystickAxes(j),
                    SDL_GetNumJoystickBalls(j), SDL_GetNumJoystickHats(j));
        std::printf("   vendor=0x%04x product=0x%04x\n",
                    SDL_GetJoystickVendor(j), SDL_GetJoystickProduct(j));
        if (!SDL_IsGamepad(instanceId)) {
            std::printf("   the game cannot drive this one: put the pad in XInput/Android mode,"
                        " or give its mapping in the SDL_GAMECONTROLLERCONFIG variable\n");
        }
        SDL_CloseJoystick(j);
    }
    SDL_free(joysticks);
}

void Game::toggleFullscreen() {
    bool full = SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN;
    SDL_SetWindowFullscreen(_window, full ? 0 : SDL_WINDOW_FULLSCREEN);
}

void Game::destroy() {
    if (_scene) {
        SDL_DestroyTexture(_scene);
        _scene = nullptr;
    }
    if (_renderer) {
        SDL_DestroyRenderer(_renderer);
        _renderer = nullptr;
    }

    if (_window) {
        SDL_DestroyWindow(_window);
        _window = nullptr;
    }
    if (_mixer) { MIX_DestroyMixer(_mixer); _mixer = nullptr; };
    MIX_Quit();

    SDL_Quit();
}

Game::~Game() {
    destroy();
}
