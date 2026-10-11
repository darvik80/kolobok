#pragma once

#include <SDL2/SDL.h>
#include <string_view>
#include "Texture.h"

// A small animal of a screen, drawn from a row of assets/hd/critters.png (pictures face right).
// The first `moving` frames of the row are played while it moves, the rest while it rests.
class Critter {
public:
    enum Mode {
        IDLE,   // stays, plays its frames
        WALK,   // walks between minX and maxX, resting now and then
        HOP,    // rests, then jumps a step along the range
        FLY,    // circles over the range
    };

    struct Spec {
        int row{0};
        int frames{1};
        int moving{0};
        uint32_t frameMs{150};
        Mode mode{IDLE};
        float speed{10.0f};    // px per second; for HOP the length of a jump
        float minX{0}, maxX{0};
        float y{0};            // where its feet are; for FLY the middle of its path
        bool faceLeft{false};
    };

    static Mode parseMode(std::string_view mode);

    explicit Critter(const Spec &spec);

    void update(GameContext &ctx);

    void draw(GameContext &ctx, Texture &sheet) const;

private:
    Spec _spec;
    float _x;
    float _lift{0};     // how high above its feet line it is now
    int _dir;
    bool _moving{false};
    float _phase{0};    // seconds left of the current walk or rest; progress of a jump
    float _clock{0};
    uint32_t _seed;

    float random(float lo, float hi);

    void rest();
};
