#include "Save.h"
#include "FileIO.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace {
    std::string prefDir() {
        char *dir = SDL_GetPrefPath("Kolobok", "Kolobok");
        if (!dir) {
            return {};
        }
        std::string path = dir;
        SDL_free(dir);
        return path;
    }
}

std::string Save::path() {
    auto dir = prefDir();
    return dir.empty() ? std::string{} : dir + "save.json";
}

namespace {
    std::string settingsFile() {
        auto dir = prefDir();
        return dir.empty() ? std::string{} : dir + "settings.json";
    }

    void writeSettings(nlohmann::json &j) {
        auto path = settingsFile();
        if (path.empty()) {
            return;
        }
        auto text = j.dump();
        if (SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "wb")) {
            SDL_WriteIO(io, text.data(), text.size());
            SDL_CloseIO(io);
        }
    }
}

bool Save::exists() {
    auto p = path();
    if (p.empty()) {
        return false;
    }
    return SDL_GetPathInfo(p.c_str(), nullptr);
}

bool Save::write(const SaveData &data) {
    auto p = path();
    if (p.empty()) {
        return false;
    }
    nlohmann::json j;
    j["screen"] = data.screen.empty() ? "meadow" : data.screen;
    j["x"] = data.x;
    j["y"] = data.y;
    j["coins"] = data.coins;
    j["coinsFound"] = data.coinsFound;
    j["energy"] = data.energy;
    j["deaths"] = data.deaths;
    j["won"] = data.won;
    j["selected"] = data.selected;
    j["bag"] = data.bag;
    j["flags"] = data.flags;
    j["collected"] = data.collected;
    nlohmann::json dropped = nlohmann::json::object();
    for (const auto &[screen, items]: data.dropped) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto &d: items) {
            list.push_back({{"item", d.item}, {"x", d.pos.x}, {"y", d.pos.y}});
        }
        dropped[screen] = list;
    }
    j["dropped"] = dropped;
    auto text = j.dump(2);
    // write to .tmp then replace — a kill mid-save must not leave a half file
    auto tmp = p + ".tmp";
    SDL_IOStream *io = SDL_IOFromFile(tmp.c_str(), "wb");
    if (!io) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot write save %s: %s", tmp.c_str(), SDL_GetError());
        return false;
    }
    size_t written = SDL_WriteIO(io, text.data(), text.size());
    SDL_CloseIO(io);
    if (written != text.size()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Short write to save (%zu / %zu)", written, text.size());
        SDL_RemovePath(tmp.c_str());
        return false;
    }
    if (!SDL_CopyFile(tmp.c_str(), p.c_str())) {
        // CopyFile overwrites on SDL3; fall back to remove+rename if needed
        SDL_RemovePath(p.c_str());
        if (!SDL_RenamePath(tmp.c_str(), p.c_str())) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Cannot replace save %s: %s", p.c_str(), SDL_GetError());
            SDL_RemovePath(tmp.c_str());
            return false;
        }
    } else {
        SDL_RemovePath(tmp.c_str());
    }
    return true;
}

std::optional<SaveData> Save::read() {
    auto p = path();
    if (p.empty()) {
        return std::nullopt;
    }
    auto json = readJson(p);
    if (!json) {
        return std::nullopt;
    }
    SaveData data;
    data.screen = json->value("screen", "meadow");
    data.x = json->value("x", 64);
    data.y = json->value("y", 180);
    data.coins = json->value("coins", 0);
    data.coinsFound = json->value("coinsFound", data.coins);
    data.energy = json->value("energy", GameContext::MAX_ENERGY);
    data.deaths = json->value("deaths", 0);
    data.won = json->value("won", false);
    data.selected = json->value("selected", 0);
    if (json->contains("bag") && (*json)["bag"].is_array()) {
        for (auto &v: (*json)["bag"]) {
            if (v.is_string()) {
                data.bag.push_back(v.get<std::string>());
            }
        }
    }
    if (json->contains("flags") && (*json)["flags"].is_array()) {
        for (auto &v: (*json)["flags"]) {
            if (v.is_string()) {
                data.flags.insert(v.get<std::string>());
            }
        }
    }
    if (json->contains("collected") && (*json)["collected"].is_array()) {
        for (auto &v: (*json)["collected"]) {
            if (v.is_string()) {
                data.collected.insert(v.get<std::string>());
            }
        }
    }
    if (json->contains("dropped") && (*json)["dropped"].is_object()) {
        for (auto &[screen, list]: (*json)["dropped"].items()) {
            if (!list.is_array()) {
                continue;
            }
            for (auto &entry: list) {
                QuestState::Dropped d;
                d.item = entry.value("item", "");
                d.pos = {entry.value("x", 0), entry.value("y", 0)};
                if (!d.item.empty()) {
                    data.dropped[screen].push_back(d);
                }
            }
        }
    }
    return data;
}

void Save::clear() {
    auto p = path();
    if (!p.empty()) {
        SDL_RemovePath(p.c_str());
    }
}

bool Save::hidePads() {
    auto path = settingsFile();
    if (path.empty()) {
        return true;
    }
    if (auto json = readJson(path)) {
        return json->value("hidePads", true);
    }
    return true;
}

void Save::setHidePads(bool hide) {
    auto path = settingsFile();
    if (path.empty()) {
        return;
    }
    nlohmann::json j;
    if (auto old = readJson(path)) {
        j = *old;
    }
    j["hidePads"] = hide;
    writeSettings(j);
}

SaveData Save::capture(const GameContext &ctx, const std::string &screen, int x, int y) {
    SaveData data;
    data.screen = screen;
    data.x = x;
    data.y = y;
    data.coins = ctx.coins;
    data.coinsFound = ctx.coinsFound;
    data.energy = ctx.energy;
    data.collected = ctx.collected;
    data.flags = ctx.quest.flags;
    data.bag = ctx.quest.bag;
    data.selected = ctx.quest.selected;
    data.dropped = ctx.quest.dropped;
    data.deaths = ctx.quest.deaths;
    data.won = ctx.quest.won;
    return data;
}

void Save::apply(GameContext &ctx, const SaveData &data) {
    ctx.coins = std::max(0, data.coins);
    ctx.coinsFound = std::max(ctx.coins, data.coinsFound);
    ctx.energy = std::clamp(data.energy, 0, GameContext::MAX_ENERGY);
    ctx.collected = data.collected;
    ctx.quest.flags = data.flags;
    ctx.quest.bag = data.bag;
    ctx.quest.selected = data.selected;
    if (!ctx.quest.bag.empty()) {
        ctx.quest.selected = std::clamp(ctx.quest.selected, 0, int(ctx.quest.bag.size()) - 1);
    } else {
        ctx.quest.selected = 0;
    }
    ctx.quest.dropped = data.dropped;
    ctx.quest.deaths = std::max(0, data.deaths);
    ctx.quest.won = data.won;
    // feast / flight only after a live win (startFinale stamps wonAt)
    ctx.quest.wonAt = 0;
}
