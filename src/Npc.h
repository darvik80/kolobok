#pragma once

#include "Texture.h"
#include <string>
#include <string_view>
#include <vector>

// A fairy-tale friend or enemy of the hero, drawn from a row of assets/hd/people.png.
// A row holds `idle` frames and then `action` frames: a happy bounce, a spell or a walk.
// Friends talk and enemies taunt when the hero presses ENTER close by (a hint shows he can); enemies kill at a touch.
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
        // the story (QuestState::check conditions): shown only while showIf holds, an enemy makes peace
        // once peaceIf holds, says lines2 instead of lines once text2If holds
        std::string showIf;
        std::string peaceIf;
        std::string text2If;
        std::vector<std::string> lines2;
        // a friend that feeds a tired hero: these words, and his strength is full again
        std::string heal;
    };

    static Mode parseMode(std::string_view mode);

    explicit Npc(Spec spec);

    void update(GameContext &ctx);

    void draw(GameContext &ctx, Texture &sheet) const;

    void drawOverlay(GameContext &ctx) const;

    [[nodiscard]] const std::string &name() const { return _spec.name; }

    // close enough and with something to say (or a pie to give)
    [[nodiscard]] bool canTalk() const;

    // already spoken to since the hero came close: a door or a thing nearby comes first then
    [[nodiscard]] bool talked() const { return _talked; }

    void markTalked() { _talked = true; }

    [[nodiscard]] float distance(const SDL_Rect &player) const;

    // a tired hero gets a pie on ENTER, not more often than FEED_PAUSE
    [[nodiscard]] bool healDue(const GameContext &ctx) const;

    // ENTER next to it: feeds the hero or says its lines (QuestState dialog)
    void talk(GameContext &ctx);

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
    bool _shown{true};      // the story lets it be here
    bool _angry{false};     // an enemy that hasn't made peace
    bool _alt{false};       // says its second lines
    bool _near{false};      // close enough to talk
    bool _talked{false};    // spoken to on this visit
    float _feedPause{0};    // seconds before it may feed him again
    uint32_t _seed;

    float random(float lo, float hi);

    [[nodiscard]] float visibility() const;

    [[nodiscard]] SDL_FRect body() const;

    void patrol();

    void teleport();

    [[nodiscard]] const std::vector<std::string> &lines() const { return _alt ? _spec.lines2 : _spec.lines; }
};
