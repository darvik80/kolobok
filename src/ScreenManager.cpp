//
// Created by Ivan Kishchenko on 11.10.2026.
//

#include "ScreenManager.h"
#include "GameContext.h"
#include "Player.h"
#include "GameMap.h"
#include "Audio.h"
#include "Quest.h"
#include <algorithm>

namespace {
    constexpr int SCREEN_WIDTH = 640;
}

void ScreenManager::loadScreens() {
    // regions of two or three screens in one style, walked through left to right;
    // a screen whose edge leads nowhere closes it with the exitLeft / exitRight map property
    _screens = {
            // the oak meadow
            "assets/hd/meadow.json",
            "assets/hd/meadow_edge.json",
            "assets/hd/meadow_creek.json",
            // the dark forest
            "assets/hd/darkforest.json",
            "assets/hd/darkforest_thicket.json",
            "assets/hd/darkforest_glade.json",
            // the snowy pass
            "assets/hd/mountains_foot.json",
            "assets/hd/mountains.json",
            // the castle outside, the gate is a door to its halls
            "assets/hd/castle_moat.json",
            "assets/hd/kalinov.json",
            "assets/hd/castle.json",
            "assets/hd/hall.json",
            "assets/hd/hall_throne.json",
            // the Halloween region, entered by the gate in the dark forest
            "assets/hd/pumpkins.json",
            "assets/hd/pogost.json",
            "assets/hd/boloto.json",
            // rooms of the story (tools/quests.py), reached by their doors only
            "assets/hd/izba_inside.json",
            "assets/hd/reka.json",
            // title splash: friends from every tale, not on the walk
            "assets/hd/title.json",
    };
}

int ScreenManager::indexOf(const std::string &screen) const {
    auto path = "assets/hd/" + screen + ".json";
    auto it = std::find(_screens.begin(), _screens.end(), path);
    if (it != _screens.end()) {
        return int(it - _screens.begin());
    }
    if (!screen.empty() && std::all_of(screen.begin(), screen.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        return std::stoi(screen);
    }
    return -1;
}

bool ScreenManager::load(GameContext &ctx, int index) {
    if (index < 0 || index >= (int) _screens.size()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No screen %d", index);
        return false;
    }
    auto map = std::make_shared<GameMap>();
    if (auto err = map->load(ctx, _screens.at(index))) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Failed to load screen %s", _screens.at(index).c_str());
        return false;
    }

    auto quest = std::make_shared<QuestLayer>();
    quest->load(ctx, _screens.at(index));

    if (_map) {
        ctx.objects.erase(std::remove(ctx.objects.begin(), ctx.objects.end(), _map), ctx.objects.end());
    }
    if (_quest) {
        ctx.objects.erase(std::remove(ctx.objects.begin(), ctx.objects.end(), _quest), ctx.objects.end());
    }
    _map = map;
    _quest = quest;
    _currentScreen = index;
    ctx.objects.push_back(_map);
    ctx.objects.push_back(_quest);
    std::stable_sort(ctx.objects.begin(), ctx.objects.end(), OrderedLess<GameObject>());

    // the story knows where the hero has been (the Leshy lets him out to the pass with the ball only)
    auto &path = _screens[index];
    ctx.quest.flags.insert("visit_" + path.substr(path.rfind('/') + 1, path.size() - path.rfind('/') - 6));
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
    auto &quest = ctx.quest;
    if (ctx.control.slot >= 0 && ctx.control.slot < QuestState::CAPACITY) {
        quest.selected = std::min(ctx.control.slot, std::max(0, int(quest.bag.size()) - 1));
    }
    if (ctx.control.slotStep && !quest.bag.empty()) {
        int n = int(quest.bag.size());
        quest.selected = ((quest.selected + ctx.control.slotStep) % n + n) % n;
    }
    ctx.control.slot = -1;
    ctx.control.slotStep = 0;
    if (player.isDead() != _wasDead) {
        _wasDead = player.isDead();
        quest.deaths += _wasDead ? 1 : 0;
    }
    auto travel = [&]() {
        auto spawn = quest.travelSpawn;
        auto target = indexOf(quest.travel);
        quest.travel.clear();
        quest.jumped = false;
        if (load(ctx, target)) {
            player.placeAt(spawn.x, spawn.y);
        }
    };
    if (quest.jumped) {
        travel();
        _wasDead = false;
        _dropTicks = 0;
        ctx.dropHoldTicks = 0;
        return;
    }
    if (player.isDead() || (quest.won && quest.wonAt)) {
        _dropTicks = 0;
        ctx.dropHoldTicks = 0;
        return;
    }
    if (enter) {
        // someone speaking is listened to first; then a place where everything needed is at hand,
        // a thing right at hand, someone not yet spoken to, a door, whatever else is here, the people again
        auto talk = [&](Npc &npc) {
            if (npc.healDue(ctx) || !_quest->talkUse(ctx, npc.name())) {
                quest.messages.clear();
                npc.talk(ctx);
            }
            npc.markTalked();
        };
        bool used = true;
        if (quest.dialogOpen()) {
            quest.advance(ctx);
        } else if (_quest->useComplete(ctx)) {
        } else if (_quest->pickUp(ctx)) {
        } else if (auto npc = _map->talkTarget(ctx.playerRect, true)) {
            talk(*npc);
        } else if (auto door = _map->doorAt(ctx.playerRect)) {
            auto spawn = door->spawn;
            if (load(ctx, indexOf(door->target))) {
                player.placeAt(spawn.x, spawn.y);
            }
            _dropTicks = 0;
            ctx.dropHoldTicks = 0;
            return;
        } else if (_quest->interact(ctx, false)) {
        } else if (auto again = _map->talkTarget(ctx.playerRect, false)) {
            talk(*again);
        } else {
            used = false;
        }
        _dropTicks = (!used && !quest.bag.empty()) ? 1 : 0;
        if (!quest.travel.empty()) {
            travel();
            return;
        }
    } else if (!ctx.control.enter) {
        _dropTicks = 0;
    } else if (_dropTicks > 0) {
        _dropTicks++;
        if (_dropTicks >= GameContext::DROP_HOLD_TICKS) {
            _quest->interact(ctx, true);
            _dropTicks = 0;
            if (!quest.travel.empty()) {
                travel();
                ctx.dropHoldTicks = 0;
                return;
            }
        }
    }
    ctx.dropHoldTicks = _dropTicks;
    if (player.centerX() < 0 && ctx.exitLeft) {
        if (_quest->loopAt(ctx, false)) {
            travel();
        } else if (load(ctx, _currentScreen - 1)) {
            player.enterScreen(ctx, false);
        }
    } else if (player.centerX() >= SCREEN_WIDTH && ctx.exitRight) {
        if (_quest->loopAt(ctx, true)) {
            travel();
        } else if (load(ctx, _currentScreen + 1)) {
            player.enterScreen(ctx, true);
        }
    }
}

std::string ScreenManager::screenName() const {
    if (_currentScreen < 0 || _currentScreen >= (int) _screens.size()) {
        return {};
    }
    auto &path = _screens[_currentScreen];
    auto slash = path.rfind('/');
    auto start = slash == std::string::npos ? 0 : slash + 1;
    auto end = path.rfind('.');
    return path.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

bool ScreenManager::canGoNext() const {
    return _currentScreen < (int) _screens.size() - 1;
}

bool ScreenManager::canGoPrev() const {
    return _currentScreen > 0;
}
