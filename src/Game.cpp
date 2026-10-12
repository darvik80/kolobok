//
// Created by Ivan Kishchenko on 26.09.2021.
//

#include "Game.h"
#include "GameContext.h"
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
        } else if (arg == "--debug") {
            debug = true;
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

    uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
#ifdef __ANDROID__
    flags |= SDL_WINDOW_FULLSCREEN;
#else
    if (_auto.fullscreen && !_auto.enabled) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }
#endif
    _window = SDL_CreateWindow("Dizzy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, _auto.window.x, _auto.window.y, flags);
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

    SDL_RenderSetLogicalSize(_renderer, VIEW_W, VIEW_H);
    createScene();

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
    GameContext ctx{_renderer};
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
    bool touchLeft = false, touchRight = false, touchJump = false, touchEnter = false;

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
            if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP || event.type == SDL_MOUSEMOTION) {
                int x = 0, y = 0;
                if (event.type == SDL_MOUSEMOTION) {
                    x = event.motion.x;
                    y = event.motion.y;
                    if (!(event.motion.state & SDL_BUTTON_LMASK)) {
                        touchLeft = false;
                        touchRight = false;
                        continue;
                    }
                } else {
                    x = event.button.x;
                    y = event.button.y;
                }

                if (event.type == SDL_MOUSEBUTTONUP) {
                    touchLeft = false;
                    touchRight = false;
                } else if (event.type == SDL_MOUSEBUTTONDOWN) {
                    if (x >= 20 && x <= 90 && y >= 285 && y <= 325) {
                        touchLeft = true;
                        touchRight = false;
                    } else if (x >= 100 && x <= 170 && y >= 285 && y <= 325) {
                        touchRight = true;
                        touchLeft = false;
                    } else if (x >= 460 && x <= 530 && y >= 285 && y <= 325) {
                        touchEnter = true;
                    } else if (x >= 540 && x <= 620 && y >= 285 && y <= 325) {
                        touchJump = true;
                    } else if (y >= WORLD_Y && y < WORLD_Y + WORLD_H) {
                        touchJump = true;
                    }
                } else if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
                    touchLeft = (x >= 20 && x <= 90 && y >= 285 && y <= 325);
                    touchRight = (x >= 100 && x <= 170 && y >= 285 && y <= 325);
                    touchEnter = (x >= 460 && x <= 530 && y >= 285 && y <= 325);
                    touchJump = (x >= 540 && x <= 620 && y >= 285 && y <= 325);
                }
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
                    case SDL_SCANCODE_F11:
                        if (down && !event.key.repeat) {
                            toggleFullscreen();
                        }
                        break;
                    case SDL_SCANCODE_ESCAPE:
                        Mix_FreeMusic(music);
                        return 0;
                    default:
                        break;
                }
            }
        }

        ctx.control.moveLeft = keyLeft || touchLeft;
        ctx.control.moveRight = keyRight || touchRight;
        ctx.control.jump = keyJump || touchJump;
        ctx.control.enter = keyEnter || touchEnter;
        touchJump = false;
        touchEnter = false;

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
            if (!ctx.quest.menu) {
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
