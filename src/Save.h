#pragma once

#include "GameContext.h"
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// One autosave slot next to settings.json (SDL_GetPrefPath).
struct SaveData {
    std::string screen;
    int x{0};
    int y{0};
    int coins{0};
    int coinsFound{0};
    int energy{GameContext::MAX_ENERGY};
    std::set<std::string> collected;
    std::set<std::string> flags;
    std::vector<std::string> bag;
    int selected{0};
    std::map<std::string, std::vector<QuestState::Dropped>> dropped;
    int deaths{0};
    bool won{false};
};

namespace Save {
    [[nodiscard]] std::string path();

    [[nodiscard]] bool exists();

    bool write(const SaveData &data);

    [[nodiscard]] std::optional<SaveData> read();

    void clear();

    // settings.json next to the save: hide on-screen pads while a stick is plugged in
    [[nodiscard]] bool hidePads();
    void setHidePads(bool hide);

    // snapshot from the live world
    [[nodiscard]] SaveData capture(const GameContext &ctx, const std::string &screen, int x, int y);

    // apply into ctx (screen load is caller's job)
    void apply(GameContext &ctx, const SaveData &data);
}
