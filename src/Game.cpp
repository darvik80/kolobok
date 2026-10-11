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
#include <cstdio>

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
            // "tick:KEYS,tick:KEYS", KEYS of L, R, J, E; "-" releases everything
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

    SDL_LogSetAllPriority(_auto.enabled ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_INFO);
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        SDL_LogCritical(SDL_LOG_CATEGORY_SYSTEM, "Couldn't initialize SDL: %s", SDL_GetError());
        return false;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_SYSTEM, "SDL Init success");

    uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (_auto.fullscreen && !_auto.enabled) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }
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

    ScreenManager screenManager;
    screenManager.loadScreens();
    if (!screenManager.load(ctx, screenManager.indexOf(_auto.screen))) {
        return 1;
    }

    auto player = std::make_shared<Player>();
    if (player->load(ctx, "assets/hd/hero.png")) {
        return 1;
    }
    auto spawn = screenManager.map()->spawn().value_or(SDL_Point{10, 96});
    if (_auto.hasPos) {
        spawn = _auto.pos;
    }
    player->placeAt(spawn.x, spawn.y);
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

    while (true) {
        uint32_t now = SDL_GetTicks();
        lag += (now - lastTime);
        lastTime = now;
        if (_auto.enabled) {
            lag = MS_PER_UPDATE;
        }

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                Mix_FreeMusic(music);
                return 0;
            }
            if (event.type == SDL_RENDER_DEVICE_RESET) {
                createScene();
            }
            if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                bool down = event.type == SDL_KEYDOWN;
                switch (event.key.keysym.scancode) {
                    case SDL_SCANCODE_LEFT:
                    case SDL_SCANCODE_Z:
                        ctx.control.moveLeft = down;
                        break;
                    case SDL_SCANCODE_RIGHT:
                    case SDL_SCANCODE_X:
                        ctx.control.moveRight = down;
                        break;
                    case SDL_SCANCODE_SPACE:
                    case SDL_SCANCODE_UP:
                        ctx.control.jump = down;
                        break;
                    case SDL_SCANCODE_RETURN:
                        if (down && (event.key.keysym.mod & KMOD_ALT)) {
                            if (!event.key.repeat) {
                                toggleFullscreen();
                            }
                            break;
                        }
                        ctx.control.enter = down;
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

        while (lag >= MS_PER_UPDATE) {
            if (_auto.enabled) {
                if (auto it = _auto.keys.find(tick); it != _auto.keys.end()) {
                    ctx.control.moveLeft = it->second.find('L') != std::string::npos;
                    ctx.control.moveRight = it->second.find('R') != std::string::npos;
                    ctx.control.jump = it->second.find('J') != std::string::npos;
                    ctx.control.enter = it->second.find('E') != std::string::npos;
                }
                ctx.millis = tick * MS_PER_UPDATE;
            } else {
                ctx.millis = SDL_GetTicks();
            }

            for (size_t i = 0; i < ctx.objects.size(); ++i) {
                ctx.objects[i]->update(ctx);
            }
            screenManager.update(ctx, *player);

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
                return 0;
            }
            continue;
        }

        SDL_RenderPresent(_renderer);

        long delta = (long) MS_PER_UPDATE - (long) (SDL_GetTicks() - now);
        if (delta > 0) {
            SDL_Delay(delta);
        }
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
