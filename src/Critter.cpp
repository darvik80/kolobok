#include "Critter.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float DT = 1.0f / 60.0f;
    // a cell of the sheet covers this much of the world, the animal stands at the middle of its bottom
    constexpr float CELL_W = 32.0f;
    constexpr float CELL_H = 24.0f;
    constexpr float HOP_TIME = 0.45f;
    constexpr float HOP_HEIGHT = 9.0f;
}

Critter::Mode Critter::parseMode(std::string_view mode) {
    return mode == "walk" ? WALK : mode == "hop" ? HOP : mode == "fly" ? FLY : IDLE;
}

Critter::Critter(const Spec &spec)
        : _spec(spec), _x(spec.minX), _dir(spec.faceLeft ? -1 : 1),
          _seed(uint32_t(spec.minX * 131.0f + spec.y * 17.0f + float(spec.row) * 7919.0f) | 1u) {
    if (_spec.mode == WALK || _spec.mode == HOP) {
        _x = random(_spec.minX, std::max(_spec.minX, _spec.maxX));
    }
    _clock = random(0.0f, 10.0f);
    rest();
}

float Critter::random(float lo, float hi) {
    _seed = _seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * float(_seed >> 8) / float(1u << 24);
}

void Critter::rest() {
    _moving = false;
    _phase = random(1.2f, 4.0f);
}

void Critter::update(GameContext &) {
    _clock += DT;
    switch (_spec.mode) {
        case WALK:
            if (_moving) {
                _x += float(_dir) * _spec.speed * DT;
                if (_x <= _spec.minX || _x >= _spec.maxX) {
                    _x = std::clamp(_x, _spec.minX, _spec.maxX);
                    _dir = -_dir;
                }
            }
            if ((_phase -= DT) <= 0) {
                if (_moving) {
                    rest();
                } else {
                    _moving = true;
                    _phase = random(2.0f, 6.0f);
                    if (random(0, 1) < 0.3f) {
                        _dir = -_dir;
                    }
                }
            }
            break;
        case HOP:
            if (_moving) {
                _phase += DT / HOP_TIME;
                _x += float(_dir) * _spec.speed * DT / HOP_TIME;
                float p = std::min(_phase, 1.0f);
                _lift = 4.0f * HOP_HEIGHT * p * (1.0f - p);
                if (_phase >= 1.0f) {
                    _lift = 0;
                    rest();
                }
            } else if ((_phase -= DT) <= 0) {
                // turn back when the next jump would leave the range
                float next = _x + float(_dir) * _spec.speed;
                if (next < _spec.minX || next > _spec.maxX || random(0, 1) < 0.2f) {
                    _dir = -_dir;
                }
                _moving = true;
                _phase = 0;
            }
            break;
        case FLY: {
            float half = (_spec.maxX - _spec.minX) / 2;
            float w = _spec.speed / std::max(half, 1.0f);
            float a = _clock * w;
            _x = _spec.minX + half + half * std::sin(a);
            _lift = 10.0f * std::sin(a * 2.0f) + 3.0f * std::sin(a * 5.3f);
            _dir = std::cos(a) >= 0 ? 1 : -1;
            _moving = true;
            break;
        }
        default:
            break;
    }
}

void Critter::draw(GameContext &ctx, Texture &sheet) const {
    int frames = std::max(1, _spec.frames);
    int moving = std::clamp(_spec.moving, 0, frames);
    auto cycle = [&](int first, int count) {
        return first + int(_clock * 1000.0f / float(_spec.frameMs)) % std::max(1, count);
    };
    int frame;
    if (_spec.mode == IDLE || moving == 0) {
        frame = cycle(0, frames);
    } else if (_moving && _spec.mode == HOP) {
        frame = std::min(moving - 1, int(_phase * float(moving)));
    } else if (_moving) {
        frame = cycle(0, moving);
    } else {
        frame = moving < frames ? cycle(moving, frames - moving) : 0;
    }

    int cw = sheet.getWidth() / 16;
    int ch = int(std::lround(float(cw) * CELL_H / CELL_W));
    SDL_Rect src{frame * cw, _spec.row * ch, cw, ch};
    SDL_FRect dst{_x - CELL_W / 2, _spec.y - _lift - CELL_H, CELL_W, CELL_H};
    sheet.draw(ctx, src, dst, _dir < 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}
