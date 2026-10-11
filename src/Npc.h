#pragma once

#include "Texture.h"
#include <string>
#include <string_view>
#include <vector>

// A fairy-tale friend or enemy of the hero, drawn from a row of assets/hd/people.png.
// A row holds `idle` frames and then `action` frames: a happy bounce, a spell or a walk.
// Friends talk when the hero comes close; enemies taunt him and kill him at a touch.
class Npc {
public:
    enum Mode {
        STAND,      // stays, bounces and talks when the hero is near
        SLEEP,      // snores, Z letters float up
        PATROL,     // walks between minX and maxX; with `hide` goes into its tent at maxX for a while
        FLY,        // swoops back and forth over the range
        TELEPORT,   // shows up at one of its spots, stays a while and vanishes in sparks
    };

    struct Spec {
        std::string name;
        std::vector<std::string> lines;
        int row{0};
        int idle{1};
        int action{0};
        uint32_t frameMs{200};
        Mode mode{STAND};
        bool hostile{false};
        bool hide{false};
        float speed{10.0f};
        float minX{0}, maxX{0};
        float y{0};                 // where its feet are
        float bodyW{12}, bodyH{20};
        float glowX{0}, glowY{0};   // a magic glow from the feet, as the picture is drawn
        bool glow{false};
        SDL_Color glowColor{90, 255, 120, 255};
        float glowR{8};
        int facing{1};              // which way the picture looks
        std::vector<SDL_FPoint> spots;
    };

    static Mode parseMode(std::string_view mode);

    explicit Npc(Spec spec);

    void update(GameContext &ctx);

    void draw(GameContext &ctx, Texture &sheet) const;

    // hushed: a friend is talking, an enemy keeps its taunt to itself
    void drawOverlay(GameContext &ctx, bool hushed) const;

    [[nodiscard]] bool talking() const {
        return _near && !_spec.hostile && !_spec.lines.empty();
    }

private:
    enum State {
        SHOWN,
        WALKING,
        PAUSED,
        HIDDEN,
        FADE_OUT,
        GONE,
        FADE_IN,
    };

    Spec _spec;
    State _state{SHOWN};
    float _x;
    float _y;
    float _lift{0};
    int _dir;
    float _timer{0};
    float _clock{0};
    size_t _spot{0};
    bool _near{false};      // close enough to talk
    bool _seen{false};      // close enough for an enemy to shout at the hero
    uint32_t _seed;

    float random(float lo, float hi);

    [[nodiscard]] float visibility() const;

    [[nodiscard]] SDL_FRect body() const;

    void patrol();

    void teleport();

    void drawBubble(GameContext &ctx, bool withName) const;
};
