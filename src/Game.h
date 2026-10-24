//
// Created by Ivan Kishchenko on 26.09.2021.
//

#pragma once

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <map>
#include <string>
#include <vector>

// Command line. --fullscreen and --window W H only set up the window (HD by default, the picture keeps
// its 16:9 logical size whatever the window or display is); everything else is a scripted run
// for checking levels without a keyboard:
//   kolobok --screen darkforest --pos 40 180 --keys "0:R,60:RJ,61:R" --shot 90 out.png --ticks 120 --trace
// KEYS: L, R, J (jump), E (ENTER), 1-6 (bag slot); M (F2), then U, D, E in the quest menu
// Story setup, for playing as well: --quest kasha (jump to a quest, --list-quests prints them),
// --give, --flag(s), --coins, --energy, --debug (F2 quest menu in a release build)
// --lang ru|en; a phone on desktop: --view-h 288 (the logical height of a 20:9 screen), --touch (the buttons)
// Gamepad checks: --pads lists the joystick devices SDL sees and says whether a mapping fits;
// the mapping and the hot plug of the pad are tested without hardware by pad_test (tools/pad_test.sh)
// Title / finale: by default a title demo plays on the meadow; --no-title skips it;
// --cutscene title|finale jumps straight into that scene (for screenshots and checks)
struct AutoPilot {
    bool fullscreen{false};
    SDL_Point window{1280, 720};
    bool enabled{false};
    // index or name of the first screen (assets/hd/<name>.json)
    std::string screen{"0"};
    bool hasPos{false};
    SDL_Point pos{};
    std::map<int, std::string> keys;
    std::map<int, std::string> shots;
    int ticks{0};
    bool trace{false};
    // a story already under way: --give "topor,sol" puts things in the bag, --flags "kasha,izba" sets flags
    std::string give;
    std::string flags;
    int coins{0};
    // a tired hero: --energy 40 starts him with that much strength
    int energy{-1};
    std::string quest;
    bool listQuests{false};
    bool debug{false};
    std::string lang;
    int viewH{0};
    bool touch{false};
    // --pads: print what SDL sees on the joystick devices and exit
    bool pads{false};
    bool noTitle{false};
    // "title" or "finale"; empty = normal start
    std::string cutscene;

    bool parse(int argc, char *argv[]);
};

class Game {
    SDL_Window* _window{};
    SDL_Renderer* _renderer{};
    MIX_Mixer* _mixer{};
    // the frame is drawn here at the HD assets' own resolution, then smoothly scaled to the window
    SDL_Texture* _scene{};
    AutoPilot _auto;

    void createScene();

    // the logical height for the window's shape (Android) and the frame texture to match
    void fitView();

    void screenshot(const std::string &path);

    void toggleFullscreen();

public:
    bool create(int argc = 0, char *argv[] = nullptr);

    int run();

    void destroy();

    // every joystick device SDL knows: name, buttons, axes, hats, and whether a controller mapping fits
    void listPads();

    virtual ~Game();
};
