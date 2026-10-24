#pragma once

#include <SDL3/SDL.h>
#include <string>

struct GameContext;

// On-screen buttons of the touch controls
enum TouchKey {
    TOUCH_LEFT,
    TOUCH_RIGHT,
    TOUCH_ENTER,
    TOUCH_JUMP,
    TOUCH_KEYS
};

// Status bar above the world (screen name, coins, strength) and the bag panel below it.
// A screen wider than 16:9 leaves no room under the world: the compact layout puts the bag
// into the status bar, the screen name into a passing banner and the buttons over the world.
class Hud {
public:
    static constexpr int BAG_SLOTS = 6;

    struct Layout {
        bool compact{false};
        SDL_FRect lang{};
        SDL_FRect music{};
        SDL_FRect menu{}; // touch: pause / story / save
        SDL_FRect slots[BAG_SLOTS]{};
        SDL_FRect keys[TOUCH_KEYS]{};
    };
    static Layout layout();

    void draw(GameContext &ctx);

private:
    void banner(GameContext &ctx, const std::string &text, uint32_t since, int y);

    std::string _title;
    uint32_t _titleAt{0};
    int _selected{-1};
    size_t _bagSize{0};
    uint32_t _selectedAt{0};
};
