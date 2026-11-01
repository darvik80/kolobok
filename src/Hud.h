#pragma once

#include <SDL3/SDL.h>
#include <string>

struct GameContext;

// On-screen buttons: walk left/right together, action then jump on the right.
// Jump-left / jump-right sit above the outer keys.
enum TouchKey {
    TOUCH_LEFT,
    TOUCH_RIGHT,
    TOUCH_ENTER,
    TOUCH_JUMP,
    TOUCH_JUMP_LEFT,
    TOUCH_JUMP_RIGHT,
    TOUCH_KEYS
};

// cells of assets/hd/touch.png (4 columns, 2 rows)
enum TouchGfx {
    TOUCH_GFX_LEFT,
    TOUCH_GFX_RIGHT,
    TOUCH_GFX_UP,
    TOUCH_GFX_DOWN,
    TOUCH_GFX_JUMP_LEFT,
    TOUCH_GFX_JUMP_RIGHT,
    TOUCH_GFX_CIRCLE,
    TOUCH_GFX_PAD,
    TOUCH_GFX_COUNT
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

    // height taken by the pads at the bottom; overlays keep their panels above it
    static int touchChromeH();

    // a wooden pad from the atlas, optional label, optional hold-to-drop fill
    static void drawPad(GameContext &ctx, SDL_FRect rect, TouchGfx gfx, bool overWorld,
                        const std::string &label = {}, bool holdFill = false);

    void draw(GameContext &ctx, bool showPads = true);

private:
    void banner(GameContext &ctx, const std::string &text, uint32_t since, int y);

    std::string _title;
    uint32_t _titleAt{0};
    int _selected{-1};
    size_t _bagSize{0};
    uint32_t _selectedAt{0};
};
