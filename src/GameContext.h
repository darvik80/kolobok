//
// Created by Ivan Kishchenko on 26.09.2021.
//

#pragma once

#include <SDL3/SDL.h>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "GameObject.h"
#include "Quest.h"

struct GameContext;
class Font;
class Texture;
class Audio;

// SDL3 renders through floats: a proper conversion, not a byte reinterpretation
inline SDL_FRect toFRect(const SDL_Rect &r) {
    return {float(r.x), float(r.y), float(r.w), float(r.h)};
}

class AnimationStrategy {
public:
    virtual size_t nextFrame(GameContext &ctx, uint64_t delay, size_t size) = 0;
};

class AnimationStrategyRepeat : public AnimationStrategy {
public:
    size_t nextFrame(GameContext &ctx, uint64_t delay, size_t size) override;
};

class AnimationStrategySingle : public AnimationStrategy {
    uint64_t millis{0};
    size_t _nextFrame{UINT64_MAX};
public:
    size_t nextFrame(GameContext &ctx, uint64_t delay, size_t size) override;
};

struct Control {
    bool moveLeft = false;
    bool moveRight = false;
    bool jump = false;
    bool enter = false;
    // a bag slot picked by its number (0-based), -1: none; next/previous slot
    int slot = -1;
    int slotStep = 0;
};

struct GameContext {
    SDL_Renderer* renderer{};
    uint32_t millis{};
    Control control;
    AnimationStrategyRepeat strategyRepeat;
    AnimationStrategySingle strategySingle;
    std::vector<std::shared_ptr<GameObject>> objects;

    // the screen has been touched (always on Android): the on-screen buttons are shown
    bool touch{false};
    // a stick is plugged in; hidePads (on by default) keeps the wooden keys off
    bool padConnected{false};
    bool hidePads{true};
    SDL_Color background{0x51, 0xa2, 0xf3, 0xff};
    std::shared_ptr<Font> font;
    // Player hitbox, NPCs use it to notice Kolobok
    SDL_Rect playerRect{};
    // an enemy touches the hero this tick, and where it stands
    bool danger{false};
    float dangerX{0};
    // the hero's strength: enemies wear it down, at zero he dies; full again after a respawn
    static constexpr int MAX_ENERGY = 100;
    int energy{MAX_ENERGY};
    // when an apple or a pie last gave him strength: the bar flashes for a moment
    uint32_t healedAt{0};
    // empty-spot ENTER held this many ticks; drop after DROP_HOLD_TICKS so a tap does not throw
    static constexpr int DROP_HOLD_TICKS = 32; // ~0.5 s
    int dropHoldTicks{0};
    // Whether Kolobok may walk off the screen edge to a neighbour screen
    bool exitLeft{false};
    bool exitRight{false};

    // Animated effects sheet (assets/hd/fx.png): rows of 8 square frames, each covers 16x16 world pixels
    std::shared_ptr<Texture> fx;
    int fxFrame{32};
    // a soft round spot for lights, glows and motes
    std::shared_ptr<Texture> glow;
    // a soft teardrop for live flames
    std::shared_ptr<Texture> flame;
    // wooden touch pads (assets/hd/touch.png), four cells a row
    std::shared_ptr<Texture> pad;
    // world sounds, none when the audio device didn't open
    std::shared_ptr<Audio> audio;

    [[nodiscard]] SDL_Rect fxRect(int row, int frame) const {
        return SDL_Rect{(frame % 8) * fxFrame, row * fxFrame, fxFrame, fxFrame};
    }
    // name of the current screen for the status bar
    std::string title;
    int coins{0};
    // coins ever picked up (spending at Yaga or the smiths does not undo a find)
    int coinsFound{0};
    // "map path#object id" of every coin already picked up, they stay gone when the screen is reloaded
    std::set<std::string> collected;
    // the story: flags, the bag, messages (Quest.h)
    QuestState quest;
};

// Rows of the effects sheet
enum FxRow {
    FX_CAMPFIRE = 0,
    FX_COIN = 1,
    FX_TORCH = 2,
    FX_SPARKLE = 3,
    FX_FLAMES = 4,
};

// A row of the effects sheet played with cross-fades between its frames
void drawFx(GameContext &ctx, FxRow row, uint32_t millis, uint32_t frameMs, SDL_FRect dst);

// A live flame standing on base (world pixels), height tall; seed keeps neighbours out of step
void drawFlame(GameContext &ctx, SDL_FPoint base, float height, float seed);

// A coin turning around its vertical axis; turns counts full turns, the fraction is the angle
void drawCoin(GameContext &ctx, SDL_FRect dst, float turns);

// Logical screen: a status bar, the 640x240 world, the bag panel. 16:9 on desktop; on a phone
// wider than that the height follows the screen so the world fills its width (Hud's compact layout)
constexpr int VIEW_W = 640;
inline int VIEW_H = 360;
constexpr int WORLD_Y = 40;
constexpr int WORLD_H = 240;
// texels per logical pixel of the frame before it is scaled to the window, as in the HD assets
constexpr int SCENE_SCALE = 3;
