//
// Created by Ivan Kishchenko on 26.09.2021.
//

#pragma once

#include "GameObject.h"
#include "GameContext.h"
#include "AnimationSprite.h"
#include "Texture.h"

#define PLAYER_WIDTH 25
#define PLAYER_HEIGHT 22

class Player : public GameObject {
    // left-facing frames are the right-facing ones mirrored
    enum Anim {
        A_STAY,
        A_WALK,
        A_ROLL,
        A_FALL,
        A_LAND,
        A_DIE,
        A_BORED,
        A_CHEER,
        A_BURN,
    };

    struct Probe {
        bool solid{false};
        bool cloud{false};
        bool damage{false};
        Hazard hazard{HAZARD_NONE};
        Material material{MATERIAL_NONE};
    };

    // splashes, bubbles, smoke and blood of the death scenes, in world pixels
    struct Particle {
        float x, y, vx, vy;
        SDL_Color color;
        float size;
        int life, maxLife;
        bool rises{false};
        bool stuck{false};
    };

    std::vector<std::unique_ptr<AnimationSprite>> _sprites;
    Anim _anim{A_STAY};

    int _x{0};
    int _y{0};
    float _remX{0.0f};
    float _remY{0.0f};
    float _velocityY{0.0f};
    // -1, 0, 1: walking direction on the ground, locked while in the air
    int _dir{0};
    int _facing{1};
    int _airTicks{0};
    int _landTicks{0};
    int _idleTicks{0};
    int _cheerTicks{0};
    int _coinsSeen{0};

    bool _rolling{false};
    int _rollTicks{0};
    int _walkTicks{0};
    uint32_t _lastSink{0};

    bool _dead{false};
    int _deadTicks{0};
    // ticks left of the blinking after an enemy's touch
    int _hurtTicks{0};
    Hazard _death{HAZARD_NONE};
    // where Kolobok floats after falling into water
    int _floatY{0};
    float _sinkY{0.0f};
    std::vector<Particle> _particles;
    uint32_t _seed{12345};
    SDL_Point _spawn{0, 0};

private:
    static SDL_Rect hitbox(int x, int y);

    Probe probe(GameContext &ctx, SDL_Rect rect);

    // Something to stand on right under the feet; inCloud is set when it is a cloud
    bool supported(GameContext &ctx, int x, int y, bool &inCloud);

    void moveHorizontal(GameContext &ctx, int dx);

    void moveVertical(GameContext &ctx);

    void fall(GameContext &ctx);

    void updateAnimation(GameContext &ctx, bool grounded);

    void die(Hazard hazard);

    void updateDeath(GameContext &ctx);

    [[nodiscard]] int respawnTicks() const;

    float random(float lo, float hi);

    void emit(int count, float x, float y, float spread, float vxMax, float vyLo, float vyHi,
              SDL_Color color, float size, int life, bool rises = false);

    void updateParticles(GameContext &ctx);

    void drawParticles(GameContext &ctx);

    void respawn();

public:
    int order() override {
        return 2;
    }

    std::error_code load(GameContext &ctx, std::string_view path) override;

    void update(GameContext &ctx) override;

    void draw(GameContext &ctx) override;

    [[nodiscard]] int getX() const { return _x; }

    [[nodiscard]] int getY() const { return _y; }

    [[nodiscard]] int centerX() const { return _x + PLAYER_WIDTH / 2; }

    [[nodiscard]] bool isDead() const { return _dead; }

    // Teleports Kolobok and makes the position his respawn point
    void placeAt(int x, int y);

    // Puts Kolobok at the screen edge he came through, keeping his height and motion
    void enterScreen(GameContext &ctx, bool fromLeft);
};
