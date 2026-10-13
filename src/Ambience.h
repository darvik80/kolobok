#pragma once

#include <SDL3/SDL.h>
#include <string_view>
#include <vector>

struct GameContext;

// Life in the air of a screen: falling leaves or petals, fireflies, snow, dust in the light,
// fog creeping over the ground with ghostly lights in it
class Ambience {
public:
    enum Kind {
        NONE,
        LEAVES,
        PETALS,
        FIREFLIES,
        SNOW,
        DUST,
        MIST,
    };

    void setup(std::string_view kind, uint32_t seed);

    void update(GameContext &ctx);

    void draw(GameContext &ctx);

private:
    struct Mote {
        float x, y, vx, vy;
        float phase;
        float size;
        SDL_Color color;
    };

    Kind _kind{NONE};
    std::vector<Mote> _motes;
    uint32_t _seed{1};

    float random(float lo, float hi);

    // anywhere: scattered over the screen when it opens, otherwise coming in from above
    void spawn(Mote &mote, bool anywhere);
};
