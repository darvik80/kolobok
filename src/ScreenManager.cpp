//
// Created by Ivan Kishchenko on 11.10.2026.
//

#include "ScreenManager.h"
#include "GameContext.h"
#include "Player.h"
#include "GameMap.h"
#include "Audio.h"
#include <algorithm>

namespace {
    constexpr int SCREEN_WIDTH = 640;
}

void ScreenManager::loadScreens() {
    _screens = {
            "assets/hd/meadow.json",
            "assets/hd/darkforest.json",
            "assets/hd/mountains.json",
            "assets/hd/castle.json",
            "assets/hd/hall.json",
    };
}

bool ScreenManager::load(GameContext &ctx, int index) {
    auto map = std::make_shared<GameMap>();
    if (auto err = map->load(ctx, _screens.at(index))) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to load screen %s", _screens.at(index).c_str());
        return false;
    }

    if (_map) {
        ctx.objects.erase(std::remove(ctx.objects.begin(), ctx.objects.end(), _map), ctx.objects.end());
    }
    _map = map;
    _currentScreen = index;
    ctx.objects.push_back(_map);
    std::stable_sort(ctx.objects.begin(), ctx.objects.end(), OrderedLess<GameObject>());

    ctx.background = _map->background();
    ctx.title = _map->title();
    if (ctx.audio) {
        ctx.audio->ambience(_map->sound());
    }
    ctx.exitLeft = _map->exitLeft().value_or(canGoPrev());
    ctx.exitRight = _map->exitRight().value_or(canGoNext());
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Screen %d: %s", index, _screens[index].c_str());
    return true;
}

void ScreenManager::update(GameContext &ctx, Player &player) {
    bool enter = ctx.control.enter && !_enterHeld;
    _enterHeld = ctx.control.enter;
    if (player.isDead()) {
        return;
    }
    if (enter) {
        if (auto door = _map->doorAt(ctx.playerRect)) {
            auto spawn = door->spawn;
            if (load(ctx, door->target)) {
                player.placeAt(spawn.x, spawn.y);
            }
            return;
        }
    }
    if (player.centerX() < 0 && ctx.exitLeft) {
        if (load(ctx, _currentScreen - 1)) {
            player.enterScreen(ctx, false);
        }
    } else if (player.centerX() >= SCREEN_WIDTH && ctx.exitRight) {
        if (load(ctx, _currentScreen + 1)) {
            player.enterScreen(ctx, true);
        }
    }
}

bool ScreenManager::canGoNext() const {
    return _currentScreen < (int) _screens.size() - 1;
}

bool ScreenManager::canGoPrev() const {
    return _currentScreen > 0;
}
