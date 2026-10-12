#include "Critter.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float DT = 1.0f / 60.0f;
    // a cell of the sheet covers this much of the world, the animal stands at the middle of its bottom
    constexpr float CELL_W = 32.0f;
    constexpr float CELL_H = 24.0f;
    constexpr float HOP_TIME = 0.42f;
    constexpr float HOP_HEIGHT = 8.0f;
    // how close Kolobok may come before an animal reacts, and how far it wants him to be
    constexpr float SHY_X = 44.0f;
    constexpr float SHY_Y = 30.0f;
    constexpr float SAFE_X = 90.0f;
    constexpr float WATCH_X = 170.0f;
    constexpr float FLEE_SPEED = 3.0f;
    constexpr float TURN_PAUSE = 0.5f;
    constexpr float LEAP = 1.6f;    // the leap is this much longer and its height grows by the square
}

Critter::Mode Critter::parseMode(std::string_view mode) {
    return mode == "walk" ? WALK : mode == "hop" ? HOP : mode == "fly" ? FLY : IDLE;
}

Critter::React Critter::parseReact(std::string_view react) {
    return react == "flee" ? FLEE : react == "hide" ? HIDE : react == "watch" ? WATCH : CALM;
}

Critter::Critter(const Spec &spec)
        : _spec(spec), _x(spec.minX), _dir(spec.faceLeft ? -1 : 1),
          _seed(uint32_t(spec.minX * 131.0f + spec.y * 17.0f + float(spec.row) * 7919.0f) | 1u) {
    if (_spec.mode == WALK || _spec.mode == HOP) {
        _x = random(_spec.minX, std::max(_spec.minX, _spec.maxX));
    }
    _clock = random(0.0f, 10.0f);
    rest(0.5f, 3.0f);
}

float Critter::random(float lo, float hi) {
    _seed = _seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * float(_seed >> 8) / float(1u << 24);
}

void Critter::rest(float lo, float hi) {
    _state = REST;
    _timer = random(lo, hi);
}

void Critter::react(GameContext &ctx) {
    const SDL_Rect &p = ctx.playerRect;
    float dx = float(p.x + p.w / 2) - _x;
    float dy = float(p.y + p.h / 2) - (_spec.y - 6.0f);
    bool near = std::fabs(dx) < SHY_X && std::fabs(dy) < SHY_Y;
    switch (_spec.react) {
        case WATCH:
            if (_state == REST && std::fabs(dx) < WATCH_X && std::fabs(dx) > 4.0f) {
                _dir = dx < 0 ? -1 : 1;
            }
            break;
        case HIDE:
            if (near) {
                _calm = random(1.2f, 2.0f);
                if (_state != AIR) {
                    _state = HIDDEN;
                }
            } else if (_state == HIDDEN && (_calm -= DT) <= 0) {
                // peeks out and waits a moment before going on
                rest(0.8f, 1.6f);
            }
            break;
        case FLEE:
            if (near && !_fleeing) {
                _fleeing = true;
                _hops = 0;
                if (_state != AIR) {
                    _dir = dx > 0 ? -1 : 1;
                    if (_spec.mode == WALK) {
                        _state = MOVE;
                        _timer = 10.0f;
                    } else {
                        rest(0.05f, 0.15f);
                    }
                }
            } else if (_fleeing && std::fabs(dx) > SAFE_X) {
                _fleeing = false;
                if (_state == MOVE) {
                    rest(1.0f, 2.5f);
                }
            }
            break;
        default:
            break;
    }
}

void Critter::walk() {
    if (_state == MOVE) {
        _x += float(_dir) * _spec.speed * (_fleeing ? FLEE_SPEED : 1.0f) * DT;
        if (_x <= _spec.minX || _x >= _spec.maxX) {
            _x = std::clamp(_x, _spec.minX, _spec.maxX);
            if (_fleeing) {
                // cornered: dashes back past Kolobok
                _dir = -_dir;
                return;
            }
            _dir = -_dir;
            rest(TURN_PAUSE, TURN_PAUSE * 2);
            return;
        }
        if ((_timer -= DT) <= 0) {
            rest(1.0f, 3.5f);
        }
    } else if (_state == REST && (_timer -= DT) <= 0) {
        if (random(0, 1) < 0.3f) {
            // looks the other way first, then goes there
            _dir = -_dir;
            rest(TURN_PAUSE, TURN_PAUSE * 2);
        } else {
            _state = MOVE;
            _timer = random(2.0f, 6.0f);
        }
    }
}

void Critter::hop() {
    if (_state == AIR) {
        float time = _leap ? HOP_TIME * LEAP : HOP_TIME;
        _phase += DT / time;
        _x += float(_dir) * _spec.speed * (_leap ? LEAP * 1.5f : 1.0f) * DT / time;
        float p = std::min(_phase, 1.0f);
        _lift = 4.0f * HOP_HEIGHT * (_leap ? LEAP * LEAP : 1.0f) * p * (1.0f - p);
        if (_phase >= 1.0f) {
            _lift = 0;
            _leap = false;
            _x = std::clamp(_x, _spec.minX, _spec.maxX);
            if (_hops > 0 || _fleeing) {
                --_hops;
                rest(0.08f, 0.2f);
            } else {
                rest(1.5f, 4.5f);
            }
        }
        return;
    }
    if (_state != REST || (_timer -= DT) > 0) {
        return;
    }
    float next = _x + float(_dir) * _spec.speed;
    if (next < _spec.minX || next > _spec.maxX) {
        if (_fleeing) {
            // cornered: one big leap back over Kolobok
            _dir = -_dir;
            _leap = true;
            _state = AIR;
            _phase = 0;
            return;
        }
        // turns around on the spot and sits a little before jumping the other way
        _dir = -_dir;
        rest(TURN_PAUSE, TURN_PAUSE * 2);
        return;
    }
    if (!_fleeing && _hops <= 0) {
        _hops = int(random(0.0f, float(_spec.burst) - 0.01f));
        if (random(0, 1) < 0.15f) {
            _dir = -_dir;
            rest(TURN_PAUSE, TURN_PAUSE * 2);
            return;
        }
    }
    _state = AIR;
    _phase = 0;
}

void Critter::update(GameContext &ctx) {
    _clock += DT;
    react(ctx);
    if (_state == HIDDEN) {
        return;
    }
    switch (_spec.mode) {
        case WALK:
            walk();
            break;
        case HOP:
            hop();
            break;
        case FLY: {
            float half = (_spec.maxX - _spec.minX) / 2;
            float w = _spec.speed / std::max(half, 1.0f);
            float a = _clock * w;
            _x = _spec.minX + half + half * std::sin(a);
            _lift = 10.0f * std::sin(a * 2.0f) + 3.0f * std::sin(a * 5.3f);
            _dir = std::cos(a) >= 0 ? 1 : -1;
            _state = MOVE;
            break;
        }
        default:
            break;
    }
}

void Critter::draw(GameContext &ctx, Texture &sheet) const {
    int frames = std::max(1, _spec.frames);
    int moving = std::clamp(_spec.moving, 0, frames);
    auto cycle = [&](int first, int count, float speed) {
        return first + int(_clock * 1000.0f * speed / float(_spec.frameMs)) % std::max(1, count);
    };
    int frame;
    if (_state == HIDDEN && _spec.hideFrame >= 0) {
        frame = _spec.hideFrame;
    } else if (_spec.mode == IDLE || moving == 0) {
        frame = cycle(0, frames, 1.0f);
    } else if (_state == AIR) {
        frame = std::min(moving - 1, int(_phase * float(moving)));
    } else if (_state == MOVE) {
        frame = cycle(0, moving, _fleeing ? 2.0f : 1.0f);
    } else {
        frame = moving < frames ? cycle(moving, frames - moving, 1.0f) : 0;
    }

    int cw = sheet.getWidth() / 16;
    int ch = int(std::lround(float(cw) * CELL_H / CELL_W));
    SDL_Rect src{frame * cw, _spec.row * ch, cw, ch};
    // on whole texels: between them the smooth filter would blur the picture
    auto snap = [](float v) { return std::round(v * float(SCENE_SCALE)) / float(SCENE_SCALE); };
    SDL_FRect dst{snap(_x - CELL_W / 2), snap(_spec.y - _lift - CELL_H), CELL_W, CELL_H};
    if (_spec.perchFrame >= 0) {
        SDL_Rect perch{_spec.perchFrame * cw, _spec.row * ch, cw, ch};
        sheet.draw(ctx, perch, dst, SDL_FLIP_NONE);
    }
    sheet.draw(ctx, src, dst, _dir < 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}
