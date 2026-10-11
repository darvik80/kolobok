//
// Created by Ivan Kishchenko on 26.09.2021.
//

#pragma once

#include <SDL2/SDL.h>
#include <map>
#include <string>
#include <vector>

// Command line. --fullscreen and --window W H only set up the window (HD by default, the picture keeps
// its 16:9 logical size whatever the window or display is); everything else is a scripted run
// for checking levels without a keyboard:
//   dizzy --screen darkforest --pos 40 180 --keys "0:R,60:RJ,61:R" --shot 90 out.png --ticks 120 --trace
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

    bool parse(int argc, char *argv[]);
};

class Game {
    SDL_Window* _window{};
    SDL_Renderer* _renderer{};
    // the frame is drawn here at the HD assets' own resolution, then smoothly scaled to the window
    SDL_Texture* _scene{};
    AutoPilot _auto;

    void createScene();

    void screenshot(const std::string &path);

    void toggleFullscreen();

public:
    bool create(int argc = 0, char *argv[] = nullptr);

    int run();

    void destroy();

    virtual ~Game();
};
