//
// Created by Ivan Kishchenko on 26.09.2021.
//

#include "Player.h"
#include "Audio.h"
#include <algorithm>
#include <cmath>

namespace {
    // Movement is tuned per update tick (60 per second)
    constexpr float WALK_SPEED = 1.5f;
    constexpr float JUMP_VELOCITY = -5.6f;
    constexpr float GRAVITY = 0.4f;
    constexpr float MAX_FALL = 6.0f;

    // One somersault lasts as long as a jump on flat ground
    constexpr int ROLL_FRAMES = 7;
    constexpr int ROLL_FRAME_TICKS = 4;
    constexpr int ROLL_TICKS = ROLL_FRAMES * ROLL_FRAME_TICKS;
    constexpr int WALK_FRAME_TICKS = 4;
    constexpr int STEP_TICKS = 4 * WALK_FRAME_TICKS;
    constexpr int DIE_FRAME_TICKS = 10;
    constexpr int RESPAWN_TICKS = 120;
    constexpr int FALL_FRAME_TICKS = 5;
    // a fall longer than this ends with a squash
    constexpr int HARD_LANDING_TICKS = 10;
    constexpr int LAND_TICKS = 6;
    constexpr int BORED_AFTER_TICKS = 360;
    constexpr int BORED_FRAME_TICKS = 10;
    constexpr int CHEER_FRAME_TICKS = 4;
    constexpr int CHEER_TICKS = 8 * CHEER_FRAME_TICKS;

    // Stones, roots and stair steps up to this height are walked over without jumping
    constexpr int STEP_UP = 10;
    constexpr int COYOTE_TICKS = 5;
    constexpr uint32_t CLOUD_SINK_MS = 90;

    constexpr int HB_X = 6;
    constexpr int HB_Y = 1;
    constexpr int HB_W = 13;
    constexpr int HB_H = 21;
    // hazards have to be really touched, not just brushed with a glove
    constexpr int DAMAGE_INSET = 2;

    constexpr int SCREEN_WIDTH = 640;
    constexpr int SCREEN_HEIGHT = 240;

    // Sprite sheet: 9 rows of 8 frames drawn into 32x24 world pixels, feet on the bottom edge
    constexpr int SHEET_COLUMNS = 8;
    constexpr int SHEET_ROWS = 9;
    const SDL_Rect DRAW_RECT{-4, -2, 32, 24};
    constexpr float BODY_X = HB_X + HB_W / 2.0f;

    // drowning: bobbing on the surface half under water, then going down
    constexpr int FLOAT_TICKS = 80;
    constexpr float FLOAT_DEPTH = 8.0f;
    constexpr float SINK_SPEED = 0.35f;
    constexpr int DROWN_TICKS = 200;
    // burning: catching fire, charred and blinking, crumbling to ash
    constexpr int FLAME_TICKS = 90;
    constexpr uint32_t FLAME_FRAME_MS = 90;
    constexpr int BURN_TICKS = 170;
    // spikes: blood spurts out, then keeps dripping
    constexpr int BLEED_TICKS = 170;
    constexpr int DRIP_FROM = 12;
    constexpr int DRIP_UNTIL = 130;
    constexpr int PUDDLE_W = 20;

    constexpr float PARTICLE_GRAVITY = 0.25f;

    // an enemy's touch takes this much strength, then knocks him back and spares him a while
    constexpr int MAX_ENERGY = GameContext::MAX_ENERGY;
    constexpr int ENEMY_DAMAGE = 25;
    constexpr int HURT_TICKS = 100;
    constexpr float KNOCK_VELOCITY = -3.2f;

    std::vector<SDL_Rect> frames(int w, int h, int row, std::initializer_list<int> columns) {
        std::vector<SDL_Rect> result;
        for (int c: columns) {
            result.push_back(SDL_Rect{c * w, row * h, w, h});
        }
        return result;
    }
}

std::error_code Player::load(GameContext &ctx, std::string_view path) {
    auto texture = std::make_shared<Texture>();
    if (auto err = texture->load(ctx, path)) {
        return err;
    }

    texture->setSmooth();
    int w = texture->getWidth() / SHEET_COLUMNS;
    int h = texture->getHeight() / SHEET_ROWS;
    const std::initializer_list<int> all{0, 1, 2, 3, 4, 5, 6, 7};
    std::vector<std::vector<SDL_Rect>> anims{
            frames(w, h, 0, all),       // A_STAY: breathing and blinking
            frames(w, h, 1, all),       // A_WALK
            frames(w, h, 2, all),       // A_ROLL: a full turn
            frames(w, h, 3, {2, 3, 4}), // A_FALL: arms flailing
            frames(w, h, 3, {5}),       // A_LAND: squashed
            frames(w, h, 4, all),       // A_DIE: surprised, wobbling, flat
            frames(w, h, 5, all),       // A_BORED: yawning, looking around
            frames(w, h, 7, all),       // A_CHEER: jumping for joy
            frames(w, h, 8, all),       // A_BURN: catching fire, charred, blinking, crumbling, ash
    };
    for (auto &anim: anims) {
        _sprites.emplace_back(std::make_unique<AnimationSprite>(texture, anim, 0));
    }

    return {};
}

SDL_Rect Player::hitbox(int x, int y) {
    return SDL_Rect{x + HB_X, y + HB_Y, HB_W, HB_H};
}

Player::Probe Player::probe(GameContext &ctx, SDL_Rect rect) {
    Probe result;
    for (auto &obj: ctx.objects) {
        if (obj.get() == this) {
            continue;
        }
        for (auto &attr: obj->collision(ctx, rect)) {
            result.damage |= attr.isDamage;
            if (attr.isDamage && attr.hazard != HAZARD_NONE) {
                result.hazard = attr.hazard;
            }
            // fire and spikes don't stop Kolobok, they kill him; his body lies on them though. Water swallows it
            if (!attr.isDamage || (_dead && attr.hazard != HAZARD_WATER)) {
                (attr.isCloud ? result.cloud : result.solid) = true;
                if (attr.material != MATERIAL_NONE) {
                    result.material = attr.material;
                }
            }
        }
    }
    return result;
}

bool Player::supported(GameContext &ctx, int x, int y, bool &inCloud) {
    auto below = probe(ctx, SDL_Rect{x + HB_X, y + HB_Y + HB_H, HB_W, 1});
    auto feet = probe(ctx, SDL_Rect{x + HB_X, y + HB_Y + HB_H - 6, HB_W, 6});
    inCloud = !below.solid && (below.cloud || feet.cloud);
    return below.solid || below.cloud || feet.cloud;
}

void Player::moveHorizontal(GameContext &ctx, int dx) {
    int step = dx > 0 ? 1 : -1;
    int minX = ctx.exitLeft ? -(HB_X + HB_W) : -HB_X;
    int maxX = ctx.exitRight ? SCREEN_WIDTH - HB_X : SCREEN_WIDTH - HB_X - HB_W;

    for (int moved = 0; moved != dx; moved += step) {
        int nx = _x + step;
        if (nx < minX || nx > maxX) {
            _remX = 0;
            return;
        }
        if (!probe(ctx, hitbox(nx, _y)).solid) {
            _x = nx;
            continue;
        }
        // a small obstacle: lift Kolobok on top of it instead of stopping
        bool climbed = false;
        if (_velocityY >= 0) {
            for (int up = 1; up <= STEP_UP; ++up) {
                if (probe(ctx, hitbox(_x, _y - up)).solid) {
                    break;
                }
                if (!probe(ctx, hitbox(nx, _y - up)).solid) {
                    _x = nx;
                    _y -= up;
                    climbed = true;
                    break;
                }
            }
        }
        if (!climbed) {
            _remX = 0;
            return;
        }
    }
}

void Player::moveVertical(GameContext &ctx) {
    if (_velocityY < 0) {
        _remY += _velocityY;
        int dy = (int) _remY;
        _remY -= (float) dy;
        for (int i = 0; i > dy; --i) {
            if (probe(ctx, hitbox(_x, _y - 1)).solid) {
                _velocityY = 0;
                _remY = 0;
                break;
            }
            --_y;
        }
        _velocityY += GRAVITY;
        return;
    }

    bool inCloud;
    if (supported(ctx, _x, _y, inCloud)) {
        _velocityY = 0;
        _remY = 0;
        // clouds hold Kolobok only for a while: he slowly sinks through
        if (inCloud && ctx.millis - _lastSink >= CLOUD_SINK_MS) {
            _lastSink = ctx.millis;
            if (!probe(ctx, hitbox(_x, _y + 1)).solid) {
                ++_y;
            }
        }
        return;
    }

    fall(ctx);
}

void Player::fall(GameContext &ctx) {
    _velocityY = std::min(_velocityY + GRAVITY, MAX_FALL);
    _remY += _velocityY;
    int dy = (int) _remY;
    _remY -= (float) dy;
    bool inCloud;
    for (int i = 0; i < dy; ++i) {
        if (supported(ctx, _x, _y, inCloud)) {
            _velocityY = 0;
            _remY = 0;
            break;
        }
        ++_y;
    }
}

void Player::update(GameContext &ctx) {
    if (_dead) {
        updateDeath(ctx);
        if (_dead) {
            updateAnimation(ctx, true);
        }
        ctx.playerRect = hitbox(_x, _y);
        return;
    }

    const auto &control = ctx.control;
    int input = int(control.moveRight) - int(control.moveLeft);

    bool inCloud;
    bool grounded = _velocityY >= 0 && supported(ctx, _x, _y, inCloud);
    _airTicks = grounded ? 0 : _airTicks + 1;

    if (_rolling) {
        ++_rollTicks;
        if (grounded && _rollTicks >= ROLL_TICKS) {
            _rolling = false;
        }
    }
    if (!_rolling) {
        bool canJump = grounded || (_airTicks <= COYOTE_TICKS && _velocityY >= 0);
        if (control.jump && canJump) {
            // the direction is chosen at take-off and can't be changed in the air
            _velocityY = JUMP_VELOCITY;
            _rolling = true;
            _rollTicks = 0;
            _dir = input;
            _airTicks = COYOTE_TICKS + 1;
            grounded = false;
        } else if (grounded) {
            _dir = input;
        }
    }

    _remX += (float) _dir * WALK_SPEED;
    int dx = (int) _remX;
    _remX -= (float) dx;
    if (_dir == 0) {
        _remX = 0;
    }
    if (dx) {
        moveHorizontal(ctx, dx);
    }

    // follow the ground down small steps instead of falling off them
    if (grounded && !supported(ctx, _x, _y, inCloud)) {
        for (int down = 1; down <= STEP_UP; ++down) {
            if (probe(ctx, hitbox(_x, _y + down)).solid) {
                break;
            }
            if (supported(ctx, _x, _y + down, inCloud)) {
                _y += down;
                break;
            }
        }
    }

    moveVertical(ctx);

    auto touch = probe(ctx, SDL_Rect{_x + HB_X + DAMAGE_INSET, _y + HB_Y, HB_W - 2 * DAMAGE_INSET, HB_H + 1});
    if (_hurtTicks > 0) {
        --_hurtTicks;
    }
    if (touch.damage || _y >= SCREEN_HEIGHT) {
        ctx.energy = 0;
        die(touch.damage ? touch.hazard : HAZARD_NONE);
    } else if (ctx.danger && _hurtTicks == 0) {
        ctx.energy = std::max(0, ctx.energy - ENEMY_DAMAGE);
        if (ctx.energy == 0) {
            die(HAZARD_NONE);
        } else {
            // knocked away from the enemy with a little hop
            _hurtTicks = HURT_TICKS;
            _dir = float(_x) + BODY_X < ctx.dangerX ? -1 : 1;
            _velocityY = KNOCK_VELOCITY;
            _rolling = false;
            _airTicks = COYOTE_TICKS + 1;
        }
    }

    grounded = _velocityY >= 0 && supported(ctx, _x, _y, inCloud);
    updateAnimation(ctx, grounded);
    ctx.playerRect = hitbox(_x, _y);
}

void Player::updateAnimation(GameContext &ctx, bool grounded) {
    if (_dir != 0) {
        _facing = _dir;
    }
    if (ctx.coins > _coinsSeen) {
        _cheerTicks = CHEER_TICKS;
    }
    _coinsSeen = ctx.coins;
    // _airTicks still holds the flight time on the tick Kolobok touches the ground
    if (grounded && !_rolling && _airTicks > HARD_LANDING_TICKS) {
        _landTicks = LAND_TICKS;
    }
    if (ctx.audio && !_dead) {
        auto ground = [&] { return probe(ctx, SDL_Rect{_x + HB_X, _y + HB_Y + HB_H, HB_W, 1}).material; };
        if (grounded && _airTicks > COYOTE_TICKS) {
            ctx.audio->step(ground(), true);
        } else if (grounded && _dir != 0 && !_rolling && _walkTicks % STEP_TICKS == STEP_TICKS / 2 - 1) {
            // a foot comes down twice in a walk cycle
            ctx.audio->step(ground());
        }
    }
    bool idle = !_dead && grounded && !_rolling && _dir == 0;
    _idleTicks = idle ? _idleTicks + 1 : 0;

    size_t frame;
    int t = _deadTicks;
    if (_dead && _death == HAZARD_WATER) {
        // flailing while afloat, then a frozen look of surprise going under
        _anim = t < FLOAT_TICKS ? A_FALL : A_DIE;
        frame = t < FLOAT_TICKS ? t / FALL_FRAME_TICKS : 1;
    } else if (_dead && _death == HAZARD_FIRE) {
        _anim = A_BURN;
        if (t < 40) {
            frame = t / 14;
        } else if (t < 80) {
            // charred, only the eyes blink
            frame = (t >= 52 && t < 58) || (t >= 68 && t < 74) ? 3 : 2;
        } else if (t < 110) {
            frame = t < 95 ? 5 : 6;
        } else {
            frame = 7;
        }
    } else if (_dead && _death == HAZARD_SPIKES) {
        _anim = A_DIE;
        // a jolt, then lying flat twitching for a while
        frame = t < 8 ? 0 : t < 16 ? 5 : t < 70 ? 6 + (t / 8) % 2 : 7;
    } else if (_dead) {
        _anim = A_DIE;
        frame = std::min(_deadTicks / DIE_FRAME_TICKS, 7);
    } else if (_rolling) {
        _anim = A_ROLL;
        // one full turn per jump whatever the number of frames
        int count = (int) _sprites[_anim]->frames();
        frame = (_rollTicks * count / ROLL_TICKS) % count;
    } else if (!grounded && _velocityY > 0 && _airTicks > COYOTE_TICKS) {
        _anim = A_FALL;
        frame = _airTicks / FALL_FRAME_TICKS;
    } else if (_landTicks > 0) {
        --_landTicks;
        _anim = A_LAND;
        frame = 0;
    } else if (_dir != 0) {
        _anim = A_WALK;
        _cheerTicks = 0;
        if (grounded) {
            ++_walkTicks;
        }
        frame = _walkTicks / WALK_FRAME_TICKS;
    } else if (_cheerTicks > 0) {
        _anim = A_CHEER;
        frame = (CHEER_TICKS - _cheerTicks) / CHEER_FRAME_TICKS;
        --_cheerTicks;
    } else if (_idleTicks > BORED_AFTER_TICKS) {
        _anim = A_BORED;
        _walkTicks = 0;
        // the yawn plays once, then a pause, then again
        int phase = (_idleTicks - BORED_AFTER_TICKS) % (16 * BORED_FRAME_TICKS);
        frame = std::min(phase / BORED_FRAME_TICKS, 7);
    } else {
        _anim = A_STAY;
        _walkTicks = 0;
        // play the breathing and blinking cycle once every few seconds
        uint32_t phase = ctx.millis % 4000;
        frame = phase < 1000 ? phase / 125 : 0;
    }
    _sprites[_anim]->setFrame(frame);
    _sprites[_anim]->setFlip(_facing < 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void Player::die(Hazard hazard) {
    _dead = true;
    _deadTicks = 0;
    _death = hazard;
    _rolling = false;
    _dir = 0;
    _velocityY = 0;
    _remX = _remY = 0;

    float cx = (float) _x + BODY_X;
    float feet = (float) (_y + HB_Y + HB_H);
    if (hazard == HAZARD_WATER) {
        _floatY = _y;
        _sinkY = (float) _y;
        emit(18, cx, feet, 6, 1.3f, -3.0f, -1.0f, SDL_Color{215, 238, 255, 230}, 1.3f, 45);
    } else if (hazard == HAZARD_SPIKES) {
        emit(30, cx, feet - 6, 5, 1.7f, -3.4f, -0.6f, SDL_Color{170, 8, 16, 255}, 1.0f, 600);
    } else if (hazard == HAZARD_FIRE) {
        emit(10, cx, feet - 8, 6, 0.8f, -2.2f, -0.8f, SDL_Color{255, 170, 40, 255}, 0.8f, 25);
    }
}

int Player::respawnTicks() const {
    switch (_death) {
        case HAZARD_WATER:
            return DROWN_TICKS;
        case HAZARD_FIRE:
            return BURN_TICKS;
        case HAZARD_SPIKES:
            return BLEED_TICKS;
        default:
            return RESPAWN_TICKS;
    }
}

void Player::updateDeath(GameContext &ctx) {
    int t = ++_deadTicks;
    float cx = (float) _x + BODY_X;

    if (_death == HAZARD_WATER) {
        if (t < FLOAT_TICKS) {
            float settle = std::min(1.0f, (float) t / 12.0f);
            _sinkY = (float) _floatY + settle * FLOAT_DEPTH + 1.5f * std::sin((float) t * 0.16f);
        } else {
            _sinkY += SINK_SPEED;
            // bubbles rise from the mouth and burst at the surface
            if (t % 7 == 0) {
                float y = _sinkY + 7;
                float surface = (float) (_floatY + HB_Y + HB_H - 2);
                int life = std::max(1, int((y - surface) / 0.6f));
                emit(1, cx, y, 3, 0.1f, -0.6f, -0.6f, SDL_Color{225, 245, 255, 210}, 1.3f, life, true);
            }
        }
        _y = (int) std::lround(_sinkY);
    } else {
        bool inCloud;
        if (_y < SCREEN_HEIGHT && !supported(ctx, _x, _y, inCloud)) {
            fall(ctx);
        }
    }

    if (_death == HAZARD_FIRE && t > 20 && t < 150 && t % 3 == 0) {
        emit(1, cx, (float) _y + 6, 4, 0.15f, -0.55f, -0.3f, SDL_Color{70, 66, 64, 170}, 2.0f, 70, true);
        if (t < FLAME_TICKS && t % 6 == 0) {
            emit(1, cx, (float) _y + 10, 6, 0.4f, -1.6f, -0.8f, SDL_Color{255, 150, 30, 255}, 0.7f, 20);
        }
    }
    if (_death == HAZARD_SPIKES && t >= DRIP_FROM && t <= DRIP_UNTIL && t % 5 == 0) {
        emit(1, cx, (float) (_y + HB_Y + HB_H - 4), 7, 0.0f, 0.2f, 0.4f, SDL_Color{150, 6, 14, 255}, 1.0f, 600);
    }

    updateParticles(ctx);
    if (t >= respawnTicks()) {
        respawn();
        ctx.energy = MAX_ENERGY;
    }
}

float Player::random(float lo, float hi) {
    _seed = _seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * float(_seed >> 8) / float(1u << 24);
}

void Player::emit(int count, float x, float y, float spread, float vxMax, float vyLo, float vyHi,
                  SDL_Color color, float size, int life, bool rises) {
    for (int i = 0; i < count; ++i) {
        Particle p{x + random(-spread, spread), y, random(-vxMax, vxMax), random(vyLo, vyHi),
                   color, size * random(0.7f, 1.3f), life, life};
        p.rises = rises;
        _particles.push_back(p);
    }
}

void Player::updateParticles(GameContext &ctx) {
    for (auto &p: _particles) {
        --p.life;
        if (p.stuck) {
            continue;
        }
        if (p.rises) {
            p.x += p.vx;
            p.y += p.vy;
            p.size += 0.03f;
            continue;
        }
        p.vy = std::min(p.vy + PARTICLE_GRAVITY, MAX_FALL);
        float nx = p.x + p.vx;
        float ny = p.y + p.vy;
        // blood stays where it lands
        if (probe(ctx, SDL_Rect{(int) std::floor(nx), (int) std::floor(ny), 1, 1}).solid) {
            p.stuck = true;
            continue;
        }
        p.x = nx;
        p.y = ny;
    }
    _particles.erase(std::remove_if(_particles.begin(), _particles.end(), [](const Particle &p) {
        return p.life <= 0 || p.y > SCREEN_HEIGHT || p.x < -4 || p.x > SCREEN_WIDTH + 4;
    }), _particles.end());
}

void Player::drawParticles(GameContext &ctx) {
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    for (const auto &p: _particles) {
        auto alpha = p.color.a;
        if (p.rises) {
            alpha = Uint8(alpha * std::min(1.0f, 2.0f * (float) p.life / (float) p.maxLife));
        }
        SDL_SetRenderDrawColor(ctx.renderer, p.color.r, p.color.g, p.color.b, alpha);
        SDL_FRect rect{p.x - p.size / 2, p.y - p.size / 2, p.size, p.size};
        SDL_RenderFillRectF(ctx.renderer, &rect);
    }
}

void Player::respawn() {
    _dead = false;
    _death = HAZARD_NONE;
    _particles.clear();
    _x = _spawn.x;
    _y = _spawn.y;
    _velocityY = 0;
    _remX = _remY = 0;
    _rolling = false;
    _dir = 0;
    _airTicks = 0;
    _hurtTicks = 0;
}

void Player::placeAt(int x, int y) {
    _spawn = SDL_Point{x, y};
    respawn();
}

void Player::enterScreen(GameContext &ctx, bool fromLeft) {
    _x = fromLeft ? -HB_X : SCREEN_WIDTH - HB_X - HB_W;
    for (int up = 0; up <= 3 * PLAYER_HEIGHT; ++up) {
        if (!probe(ctx, hitbox(_x, _y - up)).solid) {
            _y -= up;
            break;
        }
    }
    _spawn = SDL_Point{_x, _y};
    ctx.playerRect = hitbox(_x, _y);
}

void Player::draw(GameContext &ctx) {
    int t = _deadTicks;
    int cx = _x + (int) BODY_X;
    int feet = _y + HB_Y + HB_H;
    if (_dead && _death == HAZARD_SPIKES && t > DRIP_FROM) {
        // a puddle spreading under the body
        int w = std::min(PUDDLE_W, (t - DRIP_FROM) / 4);
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ctx.renderer, 120, 4, 12, 230);
        SDL_FRect puddle{(float) (cx - w / 2), (float) feet - 1.4f, (float) w, 1.4f};
        SDL_RenderFillRectF(ctx.renderer, &puddle);
    }

    // the walk is 1.5 px a tick: drawn at whole pixels Kolobok would go in uneven 1 and 2 px steps
    float x = float(_x) + (_dead ? 0.0f : _remX);
    // blinks while the enemy's touch still spares him
    bool hidden = !_dead && _hurtTicks > 0 && (_hurtTicks / 4) % 2 == 1;
    if (!hidden) {
        _sprites[_anim]->draw(ctx, SDL_FRect{x + float(DRAW_RECT.x), float(_y + DRAW_RECT.y),
                                             float(DRAW_RECT.w), float(DRAW_RECT.h)});
    }

    if (_dead && _death == HAZARD_FIRE && t < FLAME_TICKS && ctx.fx) {
        // the flames die down as there is nothing left to burn
        float size = t < FLAME_TICKS - 30 ? 20.0f : 20.0f * float(FLAME_TICKS - t) / 30.0f;
        float big = size * 1.25f;
        float x = float(cx), y = float(feet);
        drawFx(ctx, FX_FLAMES, ctx.millis, FLAME_FRAME_MS, SDL_FRect{x - size + 3, y - size, size, size});
        drawFx(ctx, FX_FLAMES, ctx.millis + 3 * FLAME_FRAME_MS, FLAME_FRAME_MS, SDL_FRect{x - 3, y - size - 2, size, size});
        drawFx(ctx, FX_FLAMES, ctx.millis + 5 * FLAME_FRAME_MS, FLAME_FRAME_MS, SDL_FRect{x - big / 2, y - big - 3, big, big});
    }
    drawParticles(ctx);
}
