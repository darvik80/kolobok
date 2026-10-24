#pragma once

#include "GameContext.h"
#include "Texture.h"
#include <memory>
#include <string>
#include <vector>

class Player;

// Title demo (Kolobok walks the meadow and chats) and the finale (Firebird flies, fireworks, feast).
enum class CutsceneKind {
    None,
    Title,
    Finale,
};

class Cutscene {
    CutsceneKind _kind{CutsceneKind::None};
    uint32_t _start{0};
    int _titlePhase{0};
    uint32_t _phaseAt{0};
    int _titleDir{1}; // sticky roam ±1 with hysteresis (no jitter at the edge)
    // Firebird flight
    float _birdX{0}, _birdY{0};
    float _birdFacing{1};
    std::shared_ptr<Texture> _people;
    std::shared_ptr<Texture> _titleLogo;
    int _birdRow{-1};
    // people.png cell: 64×48 world → square width / 16, height = width * 48/64
    int _birdCw{192};
    int _birdCh{144};
    int _birdCols{16};

    void ensureTitleLogo(GameContext &ctx);

    struct Spark {
        float x, y, vx, vy;
        SDL_Color color;
        float size;
        int life, maxLife;
    };
    std::vector<Spark> _sparks;
    uint32_t _seed{0xC01DBu};

    float rnd(float lo, float hi);
    void boom(float x, float y, int n);
    void updateSparks();
    void drawSparks(GameContext &ctx) const;
    void drawBird(GameContext &ctx) const;
    void drawTitleBanner(GameContext &ctx) const;
    void driveTitle(GameContext &ctx, Player &player);

public:
    static constexpr float FINALE_FEAST_SEC = 5.0f;

    [[nodiscard]] CutsceneKind kind() const { return _kind; }
    [[nodiscard]] bool active() const { return _kind != CutsceneKind::None; }
    // title: player must not steer; finale: world already frozen by won
    [[nodiscard]] bool drivesHero() const { return _kind == CutsceneKind::Title; }
    // feast text waits until the bird has flown
    [[nodiscard]] bool feastReady(const GameContext &ctx) const;

    void startTitle(GameContext &ctx, Player &player);
    void startFinale(GameContext &ctx);
    void stop();

    // ENTER / Start / tap: leave the title and begin the game
    bool trySkipTitle(GameContext &ctx, Player &player, int spawnX, int spawnY);
    bool trySkipFinale(GameContext &ctx);

    void update(GameContext &ctx, Player &player);
    void draw(GameContext &ctx) const;
};
