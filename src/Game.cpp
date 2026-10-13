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

#include <algorithm>
#include <memory>
#include <optional>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <cmath>

#include "Lang.h"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>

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

    SDL_LogSetAllPriority(_auto.enabled ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_INFO);

#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't initialize SDL: %s", SDL_GetError());
        return false;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Init success");

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) < 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "No gamepad support: %s", SDL_GetError());
    } else {
        // the plug and pull of a pad are events like any other
        SDL_JoystickEventState(SDL_ENABLE);
        SDL_GameControllerEventState(SDL_ENABLE);
    }

    if (_auto.pads) {
        listPads();
        std::exit(0);
    }

    uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
#ifdef __ANDROID__
    flags |= SDL_WINDOW_FULLSCREEN;
#else
    if (_auto.fullscreen && !_auto.enabled) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }
#endif
    _window = SDL_CreateWindow("Колобок", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, _auto.window.x, _auto.window.y, flags);
    if (_window == nullptr) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't create SDL Window: %s", SDL_GetError());
        destroy();
        return false;
    }

    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Window created");

    uint32_t rendererFlags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE;
    if (!_auto.enabled) {
        rendererFlags |= SDL_RENDERER_PRESENTVSYNC;
    }
    _renderer = SDL_CreateRenderer(_window, -1, rendererFlags);
    if (!_renderer) {
        _renderer = SDL_CreateRenderer(_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!_renderer) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Failed to create renderer: %s", SDL_GetError());
        destroy();
        return false;
    }

    fitView();

    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Renderer created");

    int imgFlags = IMG_INIT_PNG | IMG_INIT_JPG;
    if (!(IMG_Init(imgFlags) & imgFlags)) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't initialize SDL_Image: %s", SDL_GetError());
        destroy();
        return false;
    }

    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_SYSTEM, "SDL_mixer could not initialize! SDL_mixer Error: %s", Mix_GetError());
    }

    return true;
}

void Game::fitView() {
    if (_auto.viewH > 0) {
        VIEW_H = std::clamp(_auto.viewH, WORLD_Y + WORLD_H + 8, 360);
    }
#ifdef __ANDROID__
    int w = 0, h = 0;
    SDL_GetRendererOutputSize(_renderer, &w, &h);
    if (w > 0 && h > 0 && _auto.viewH <= 0) {
        // the world spans the whole width; a screen even wider than 20:9 gets bars at the sides
        VIEW_H = std::clamp(int(std::lround(double(VIEW_W) * h / w)), WORLD_Y + WORLD_H + 8, 360);
    }
#endif
    SDL_RenderSetLogicalSize(_renderer, VIEW_W, VIEW_H);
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
    SDL_SetTextureScaleMode(_scene, SDL_ScaleModeLinear);
#endif
}

void Game::screenshot(const std::string &path) {
    int w, h;
    SDL_GetRendererOutputSize(_renderer, &w, &h);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (SDL_RenderReadPixels(_renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch) == 0) {
        IMG_SavePNG(surface, path.c_str());
    }
    SDL_FreeSurface(surface);
}

int Game::run() {
    lang::init(_auto.lang);
    GameContext ctx{_renderer};
#ifdef __ANDROID__
    ctx.touch = true;
#else
    ctx.touch = _auto.touch;
#endif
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
    int frequency, channels;
    Uint16 format;
    if (Mix_QuerySpec(&frequency, &format, &channels)) {
        ctx.audio = std::make_shared<Audio>();
        // the tune stays under the sounds of the world
        Mix_VolumeMusic(MIX_MAX_VOLUME * 2 / 5);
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

    Mix_Music *music = _auto.enabled ? nullptr : Mix_LoadMUS("assets/music/main.ogg");
    if (music) {
        Mix_PlayMusic(music, -1);
    }

    const uint32_t MS_PER_UPDATE = 1000 / 60;
    uint32_t lastTime = SDL_GetTicks(), lag = 0;
    int tick = 0;

    bool keyLeft = false, keyRight = false, keyJump = false, keyEnter = false;
    Gamepad gamepad;
    // a pad that was plugged in before the game started is waiting in the device list, not in the queue
    gamepad.acquire();
    // ESC asks first; the world waits for the answer
    bool askQuit = false;
    auto drawQuitPrompt = [&]() {
        SDL_SetRenderDrawBlendMode(_renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 150);
        SDL_RenderFillRect(_renderer, nullptr);
        if (!ctx.font) {
            return;
        }
        std::string question = tr("Выйти из игры?");
        std::string answer = gamepad.connected() ? tr("A - да   B - нет") : tr("ENTER - да   ESC - нет");
        int w = std::max(ctx.font->width(question, 12), ctx.font->width(answer, 8)) + 32;
        SDL_Rect box{(VIEW_W - w) / 2, VIEW_H / 2 - 30, w, 60};
        SDL_SetRenderDrawColor(_renderer, 0x1a, 0x14, 0x2a, 255);
        SDL_RenderFillRect(_renderer, &box);
        SDL_SetRenderDrawColor(_renderer, 0xf0, 0xc0, 0x30, 255);
        SDL_RenderDrawRect(_renderer, &box);
        ctx.font->draw(ctx, question, (VIEW_W - ctx.font->width(question, 12)) / 2, box.y + 12, 12);
        ctx.font->draw(ctx, answer, (VIEW_W - ctx.font->width(answer, 8)) / 2, box.y + 38, 8);
    };
    std::map<int64_t, std::pair<float, float>> activeFingers;

    while (true) {
        uint32_t now = SDL_GetTicks();
        lag += (now - lastTime);
        lastTime = now;
        if (_auto.enabled) {
            lag = MS_PER_UPDATE;
        }
        // prevent huge lag spike after returning from background
        lag = std::min(lag, 250u);

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                Mix_FreeMusic(music);
                return 0;
            }
            if (event.type == SDL_RENDER_DEVICE_RESET) {
                createScene();
            }
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                fitView();
            }
#ifdef __ANDROID__
            if (event.type == SDL_APP_WILLENTERBACKGROUND) {
                Mix_PauseMusic();
                Mix_Pause(-1);
                ctx.control = Control{};
            }
            if (event.type == SDL_APP_DIDENTERFOREGROUND) {
                Mix_ResumeMusic();
                Mix_Resume(-1);
                lastTime = SDL_GetTicks();
                lag = 0;
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.scancode == SDL_SCANCODE_AC_BACK) {
                if (ctx.quest.menu) {
                    ctx.quest.menuKey(ctx, SDL_SCANCODE_ESCAPE);
                } else if (ctx.quest.dialogOpen()) {
                    ctx.quest.advance(ctx);
                } else {
                    SDL_MinimizeWindow(_window);
                }
                continue;
            }
#endif
            // a tap on a bag slot picks it, on the language badge switches the language
            auto tap = [&](float x, float y) {
                auto l = Hud::layout();
                SDL_Point p{int(x), int(y)};
                if (SDL_PointInRect(&p, &l.lang)) {
                    lang::toggle();
                    return true;
                }
                for (int i = 0; i < Hud::BAG_SLOTS; ++i) {
                    if (SDL_PointInRect(&p, &l.slots[i])) {
                        ctx.control.slot = i;
                        return true;
                    }
                }
                return false;
            };
            bool fromTouch = (event.type == SDL_MOUSEMOTION && event.motion.which == SDL_TOUCH_MOUSEID) ||
                             ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) &&
                              event.button.which == SDL_TOUCH_MOUSEID);
            if (!fromTouch && (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP ||
                               event.type == SDL_MOUSEMOTION)) {
                // the mouse already comes in logical coordinates
                float x = event.type == SDL_MOUSEMOTION ? event.motion.x : event.button.x;
                float y = event.type == SDL_MOUSEMOTION ? event.motion.y : event.button.y;
                if (event.type == SDL_MOUSEBUTTONDOWN && tap(x, y)) {
                    continue;
                }
                if (event.type == SDL_MOUSEBUTTONUP || (event.type == SDL_MOUSEMOTION && !(event.motion.state & SDL_BUTTON_LMASK))) {
                    activeFingers.erase(-1);
                } else {
                    activeFingers[-1] = {x, y};
                }
            }
            if (event.type == SDL_FINGERDOWN || event.type == SDL_FINGERMOTION || event.type == SDL_FINGERUP) {
                // fingers come in fractions of the window, the picture may have bars at the sides
                int w = 0, h = 0;
                SDL_GetWindowSize(_window, &w, &h);
                float x = 0, y = 0;
                SDL_RenderWindowToLogical(_renderer, int(event.tfinger.x * float(w)), int(event.tfinger.y * float(h)), &x, &y);
                ctx.touch = true;
                if (event.type == SDL_FINGERUP) {
                    activeFingers.erase(event.tfinger.fingerId);
                } else if (event.type == SDL_FINGERDOWN && tap(x, y)) {
                    continue;
                } else {
                    activeFingers[event.tfinger.fingerId] = {x, y};
                }
            }

            gamepad.handleEvent(event);

            if (askQuit) {
                if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                    auto key = event.key.keysym.scancode;
                    if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_Y) {
                        Mix_FreeMusic(music);
                        return 0;
                    }
                    if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_N) {
                        askQuit = false;
                    }
                }
                if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.which == gamepad.id()) {
                    switch (padAction((SDL_GameControllerButton) event.cbutton.button, PadContext::quitQuestion)) {
                        case PadAction::quitYes:
                            Mix_FreeMusic(music);
                            return 0;
                        case PadAction::quitNo:
                            askQuit = false;
                            break;
                        default:
                            break;
                    }
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                bool down = event.type == SDL_KEYDOWN;
                if (down && ctx.quest.menuKey(ctx, event.key.keysym.scancode)) {
                    ctx.control = Control{};
                    continue;
                }
                switch (event.key.keysym.scancode) {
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
                        keyJump = down;
                        break;
                    case SDL_SCANCODE_RETURN:
                        if (down && (event.key.keysym.mod & KMOD_ALT)) {
                            if (!event.key.repeat) {
                                toggleFullscreen();
                            }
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
                            ctx.control.slot = event.key.keysym.scancode - SDL_SCANCODE_1;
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
                    case SDL_SCANCODE_F11:
                        if (down && !event.key.repeat) {
                            toggleFullscreen();
                        }
                        break;
                    case SDL_SCANCODE_ESCAPE:
                        if (down && !event.key.repeat) {
                            askQuit = true;
                            keyLeft = keyRight = keyJump = keyEnter = false;
                            activeFingers.clear();
                            ctx.control = Control{};
                        }
                        break;
                    default:
                        break;
                }
            }
            if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.which == gamepad.id() && !_auto.enabled) {
                auto action = padAction((SDL_GameControllerButton) event.cbutton.button,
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
                        askQuit = true;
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

        bool touched[TOUCH_KEYS]{};
        auto layout = Hud::layout();
        for (const auto &[id, pos]: activeFingers) {
            SDL_Point p{int(pos.first), int(pos.second)};
            bool onKey = false;
            for (int k = 0; k < TOUCH_KEYS; ++k) {
                if (ctx.touch && SDL_PointInRect(&p, &layout.keys[k])) {
                    touched[k] = onKey = true;
                }
            }
            // a tap anywhere else in the world is a jump
            if (!onKey && p.y >= WORLD_Y && p.y < WORLD_Y + WORLD_H) {
                touched[TOUCH_JUMP] = true;
            }
        }

        // the autopilot holds its keys until its next entry
        if (!_auto.enabled) {
            // the stick is polled, not event driven: it has no repeats and no dead keys,
            // and a pad that was pulled out holds nothing anymore
            PadHeld held = padHeld(gamepad.controller());
            ctx.control.moveLeft = keyLeft || touched[TOUCH_LEFT] || held.left;
            ctx.control.moveRight = keyRight || touched[TOUCH_RIGHT] || held.right;
            ctx.control.jump = keyJump || touched[TOUCH_JUMP] || held.jump;
            ctx.control.enter = keyEnter || touched[TOUCH_ENTER] || held.use;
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
                    askQuit = true;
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

            // the world waits while the quest menu is open
            if (!ctx.quest.menu && !askQuit) {
                for (size_t i = 0; i < ctx.objects.size(); ++i) {
                    ctx.objects[i]->update(ctx);
                }
                screenManager.update(ctx, *player);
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
            SDL_RenderSetScale(_renderer, SCENE_SCALE, SCENE_SCALE);
        }
        SDL_RenderSetViewport(_renderer, nullptr);
        SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
        SDL_RenderClear(_renderer);
        // the world keeps its own 640x240 coordinates and is clipped to its band of the screen
        SDL_Rect world{0, WORLD_Y, VIEW_W, WORLD_H};
        SDL_RenderSetViewport(_renderer, &world);
        SDL_SetRenderDrawColor(_renderer, ctx.background.r, ctx.background.g, ctx.background.b, 255);
        SDL_RenderFillRect(_renderer, nullptr);
        for (auto &obj: ctx.objects) {
            obj->draw(ctx);
        }
        for (auto &obj: ctx.objects) {
            obj->drawOverlay(ctx);
        }
        SDL_RenderSetViewport(_renderer, nullptr);
        hud.draw(ctx);
        if (askQuit) {
            drawQuitPrompt();
        }
        if (_scene) {
            SDL_SetRenderTarget(_renderer, nullptr);
            SDL_SetRenderDrawColor(_renderer, 0, 0, 0, 255);
            SDL_RenderClear(_renderer);
            SDL_RenderCopy(_renderer, _scene, nullptr, nullptr);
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
    int n = SDL_NumJoysticks();
    std::printf("video driver: %s, joystick devices: %d\n", SDL_GetCurrentVideoDriver(), n);
    for (int i = 0; i < n; ++i) {
        SDL_Joystick *j = SDL_JoystickOpen(i);
        if (!j) {
            std::printf("%d: cannot open: %s\n", i, SDL_GetError());
            continue;
        }
        std::printf("%d: %s  controller=%s  buttons=%d axes=%d balls=%d hats=%d\n", i,
                    SDL_JoystickName(j), SDL_IsGameController(i) ? "yes" : "NO",
                    SDL_JoystickNumButtons(j), SDL_JoystickNumAxes(j),
                    SDL_JoystickNumBalls(j), SDL_JoystickNumHats(j));
        constexpr int GUID_SIZE = 33;
        char guid[GUID_SIZE];
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), guid, sizeof(guid));
        std::printf("   guid=%s  vendor=0x%04x product=0x%04x\n", guid,
                    SDL_JoystickGetDeviceVendor(i), SDL_JoystickGetDeviceProduct(i));
        if (!SDL_IsGameController(i)) {
            std::printf("   the game cannot drive this one: put the pad in XInput/Android mode,"
                        " or give its mapping in the SDL_GAMECONTROLLERCONFIG variable\n");
        }
        SDL_JoystickClose(j);
    }
}

void Game::toggleFullscreen() {
    bool full = SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_SetWindowFullscreen(_window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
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
    Mix_CloseAudio();
    Mix_Quit();

    IMG_Quit();

    SDL_Quit();
}

Game::~Game() {
    destroy();
}
