#pragma once

struct GameContext;

// Status bar above the world (screen name, coins) and the bag panel below it
class Hud {
public:
    static constexpr int BAG_SLOTS = 6;

    void draw(GameContext &ctx);
};
