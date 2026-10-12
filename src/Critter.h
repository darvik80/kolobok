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
        HOP,    // sits, then jumps forward a few times in a row
        FLY,    // circles over the range
    };

    // what it does when Kolobok comes close
    enum React {
        CALM,
        FLEE,   // runs or hops away from him
        HIDE,   // curls up or hides in its shell until he is gone
        WATCH,  // turns to look at him
    };

    struct Spec {
        int row{0};
        int frames{1};
        int moving{0};
        int hideFrame{-1};
        int perchFrame{-1};    // the branch or rock it sits on: drawn under it and never turned round
        int burst{1};          // HOP: up to this many jumps in a row
        uint32_t frameMs{150};
        Mode mode{IDLE};
        React react{CALM};
        float speed{10.0f};    // px per second; for HOP the length of a jump
        float minX{0}, maxX{0};
        float y{0};            // where its feet are; for FLY the middle of its path
        bool faceLeft{false};
    };

    static Mode parseMode(std::string_view mode);

    static React parseReact(std::string_view react);

    explicit Critter(const Spec &spec);

    void update(GameContext &ctx);

    void draw(GameContext &ctx, Texture &sheet) const;

private:
    enum State {
        REST,
        MOVE,
        AIR,
        HIDDEN,
    };

    Spec _spec;
    State _state{REST};
    float _x;
    float _lift{0};     // how high above its feet line it is now
    int _dir;
    float _timer{0};    // seconds left of the current rest or walk
    float _phase{0};    // progress of a jump
    float _calm{0};     // HIDE: how long Kolobok has to stay away before it comes out
    int _hops{0};       // jumps left in the current burst
    bool _fleeing{false};
    bool _leap{false};  // a high jump over Kolobok out of a corner
    float _clock{0};
    uint32_t _seed;

    float random(float lo, float hi);

    void rest(float lo, float hi);

    void react(GameContext &ctx);

    void walk();

    void hop();
};
