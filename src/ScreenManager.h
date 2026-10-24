//
// Created by Ivan Kishchenko on 11.10.2026.
//

#pragma once

#include <string>
#include <vector>
#include <memory>

struct GameContext;
class Player;
class GameMap;
class QuestLayer;

// Screens are laid out left to right; Kolobok walks off an edge to get to the neighbour or uses a door
class ScreenManager {
    std::vector<std::string> _screens;
    int _currentScreen{-1};
    std::shared_ptr<GameMap> _map;
    std::shared_ptr<QuestLayer> _quest;
    bool _enterHeld{false};
    int _dropTicks{0};
    bool _wasDead{false};

public:
    void loadScreens();

    [[nodiscard]] const std::vector<std::string> &screens() const { return _screens; }

    bool load(GameContext &ctx, int index);

    // Index of a screen by its name (assets/hd/<name>.json) or by its number; -1 if there is none
    [[nodiscard]] int indexOf(const std::string &screen) const;

    // Switches the screen when Kolobok has crossed its edge
    void update(GameContext &ctx, Player &player);

    [[nodiscard]] bool canGoNext() const;

    [[nodiscard]] bool canGoPrev() const;

    [[nodiscard]] int getCurrentScreen() const { return _currentScreen; }

    // short name without path or .json, e.g. "meadow"
    [[nodiscard]] std::string screenName() const;

    [[nodiscard]] const std::shared_ptr<GameMap> &map() const { return _map; }
};
