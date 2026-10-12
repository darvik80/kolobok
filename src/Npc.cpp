#include "Npc.h"
#include "Font.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float DT = 1.0f / 60.0f;
    // a cell of the sheet covers this much of the world, the character stands at the middle of its bottom
    constexpr float CELL_W = 64.0f;
    constexpr float CELL_H = 48.0f;
    constexpr int Z_SIZE = 6;
    constexpr float TALK_X = 30.0f;
    constexpr float TALK_Y = 28.0f;
    constexpr float FADE = 0.4f;
    constexpr float FLY_DIP = 14.0f;
    // Baba bakes one more pie only after a while
    constexpr float FEED_PAUSE = 20.0f;
    constexpr int SCREEN_WIDTH = 640;
}

Npc::Mode Npc::parseMode(std::string_view mode) {
    return mode == "sleep" ? SLEEP : mode == "patrol" ? PATROL : mode == "fly" ? FLY
                                   : mode == "teleport" ? TELEPORT : STAND;
}

Npc::Npc(Spec spec)
        : _spec(std::move(spec)), _x(_spec.minX), _y(_spec.y), _dir(_spec.facing),
          _seed(uint32_t(_spec.minX * 131.0f + float(_spec.row) * 7919.0f) | 1u) {
    _clock = random(0.0f, 10.0f);
    if (_spec.mode == PATROL) {
        _state = PAUSED;
        _timer = random(0.5f, 1.5f);
    } else if (_spec.mode == TELEPORT) {
        if (_spec.spots.empty()) {
            _spec.spots.push_back(SDL_FPoint{_spec.minX, _spec.y});
        }
        _x = _spec.spots[0].x;
        _y = _spec.spots[0].y;
        _timer = random(3.0f, 4.5f);
    }
}

float Npc::random(float lo, float hi) {
    _seed = _seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * float(_seed >> 8) / float(1u << 24);
}

float Npc::visibility() const {
    switch (_state) {
        case HIDDEN:
        case GONE:
            return 0.0f;
        case FADE_OUT:
            return std::clamp(_timer / FADE, 0.0f, 1.0f);
        case FADE_IN:
            return std::clamp(1.0f - _timer / FADE, 0.0f, 1.0f);
        default:
            return 1.0f;
    }
}

SDL_FRect Npc::body() const {
    float feet = _y - _lift;
    return SDL_FRect{_x - _spec.bodyW / 2, feet - _spec.bodyH, _spec.bodyW, _spec.bodyH};
}

void Npc::patrol() {
    switch (_state) {
        case WALKING: {
            _x += float(_dir) * _spec.speed * DT;
            if (_x <= _spec.minX || _x >= _spec.maxX) {
                _x = std::clamp(_x, _spec.minX, _spec.maxX);
                if (_spec.hide && _x >= _spec.maxX) {
                    // goes into its tent and sleeps a while
                    _state = HIDDEN;
                    _timer = random(3.5f, 5.5f);
                } else {
                    _state = PAUSED;
                    _timer = random(0.8f, 1.8f);
                }
                _dir = -_dir;
            }
            break;
        }
        case PAUSED:
        case HIDDEN:
            if ((_timer -= DT) <= 0) {
                _state = WALKING;
            }
            break;
        default:
            _state = WALKING;
            break;
    }
}

void Npc::teleport() {
    if ((_timer -= DT) > 0) {
        return;
    }
    switch (_state) {
        case SHOWN:
            _state = FADE_OUT;
            _timer = FADE;
            break;
        case FADE_OUT:
            _state = GONE;
            _timer = random(1.2f, 2.0f);
            break;
        case GONE:
            if (_spec.spots.size() > 1) {
                _spot = (_spot + 1 + size_t(random(0.0f, float(_spec.spots.size() - 1) - 0.01f))) % _spec.spots.size();
            }
            _x = _spec.spots[_spot].x;
            _y = _spec.spots[_spot].y;
            _state = FADE_IN;
            _timer = FADE;
            break;
        default:
            _state = SHOWN;
            _timer = random(3.0f, 4.5f);
            break;
    }
}

void Npc::update(GameContext &ctx) {
    _clock += DT;
    _shown = ctx.quest.check(_spec.showIf);
    _angry = _spec.hostile && (_spec.peaceIf.empty() || !ctx.quest.check(_spec.peaceIf));
    _alt = !_spec.text2If.empty() && ctx.quest.check(_spec.text2If);
    if (!_shown) {
        _near = _talked = false;
        return;
    }
    switch (_spec.mode) {
        case PATROL:
            patrol();
            break;
        case FLY: {
            float half = (_spec.maxX - _spec.minX) / 2;
            float a = _clock * _spec.speed / std::max(half, 1.0f);
            _x = _spec.minX + half + half * std::sin(a);
            // dips low in the middle of every pass
            _lift = -FLY_DIP * std::cos(a * 2.0f) + 3.0f * std::sin(a * 5.3f);
            _dir = std::cos(a) >= 0 ? 1 : -1;
            break;
        }
        case TELEPORT:
            teleport();
            break;
        default:
            break;
    }

    const SDL_Rect &p = ctx.playerRect;
    float px = float(p.x + p.w / 2), py = float(p.y + p.h / 2);
    SDL_FRect b = body();
    float dx = px - _x;
    float dy = py - (b.y + b.h / 2);
    _near = std::fabs(dx) < TALK_X + _spec.bodyW / 2 && std::fabs(dy) < TALK_Y;
    if (!_near) {
        _talked = false;
    }
    _feedPause = std::max(0.0f, _feedPause - DT);
    if ((_spec.mode == STAND || _spec.mode == TELEPORT) && std::fabs(dx) < 140.0f && std::fabs(dx) > 3.0f) {
        _dir = dx < 0 ? -1 : 1;
    }

    if (_angry && (_state == SHOWN || _state == WALKING || _state == PAUSED)) {
        // a body a little smaller than the picture: only a real touch kills
        SDL_Rect hit{int(b.x) + 1, int(b.y) + 1, int(b.w) - 2, int(b.h) - 2};
        if (SDL_HasIntersection(&hit, &p)) {
            ctx.danger = true;
            ctx.dangerX = _x;
        }
    }
}

void Npc::draw(GameContext &ctx, Texture &sheet) const {
    float alpha = visibility();
    if (alpha <= 0.0f || !_shown) {
        return;
    }
    auto cycle = [&](int first, int count) {
        return first + int(_clock * 1000.0f / float(_spec.frameMs)) % std::max(1, count);
    };
    int frame;
    bool acting = _spec.action > 0 && (
            (_spec.mode == STAND && _near) ||
            (_spec.mode == PATROL && _state == WALKING) ||
            (_spec.mode == TELEPORT && (_state != SHOWN || _timer < 0.8f)));
    frame = acting ? cycle(_spec.idle, _spec.action) : cycle(0, _spec.idle);

    int cw = sheet.getWidth() / 16;
    int ch = int(std::lround(float(cw) * CELL_H / CELL_W));
    SDL_Rect src{frame * cw, _spec.row * ch, cw, ch};
    auto snap = [](float v) { return std::round(v * float(SCENE_SCALE)) / float(SCENE_SCALE); };
    SDL_FRect dst{snap(_x - CELL_W / 2), snap(_y - _lift - CELL_H), CELL_W, CELL_H};
    // friends are drawn facing us and never turn
    bool flip = _spec.mode != STAND && _spec.mode != SLEEP && _dir != _spec.facing;
    sheet.setAlpha(Uint8(std::lround(255.0f * alpha)));
    sheet.draw(ctx, src, dst, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    sheet.setAlpha(255);

    if (_spec.glow && ctx.glow) {
        // a magic crystal or fiery feathers glow, brighter while acting
        auto &glow = *ctx.glow;
        float gx = _x + (flip ? -_spec.glowX : _spec.glowX);
        float gy = _y - _lift - _spec.glowY;
        float k = (acting ? 0.9f : 0.55f) + 0.15f * std::sin(_clock * 6.0f);
        float r = _spec.glowR * (acting ? 1.35f : 1.0f);
        glow.setColor(_spec.glowColor.r, _spec.glowColor.g, _spec.glowColor.b);
        glow.setAlpha(Uint8(std::lround(255.0f * std::clamp(k * alpha, 0.0f, 1.0f))));
        glow.draw(ctx, SDL_Rect{0, 0, glow.getWidth(), glow.getHeight()}, SDL_FRect{gx - r, gy - r, 2 * r, 2 * r});
        glow.setColor(255, 255, 255);
        glow.setAlpha(255);
    }

    if ((_state == FADE_OUT || _state == FADE_IN) && ctx.fx) {
        // sparks swirl where it vanishes or appears
        SDL_FRect b = body();
        int f = std::clamp(int((1.0f - _timer / FADE) * 8.0f), 0, 7);
        for (int i = 0; i < 3; ++i) {
            float ox = (float(i) - 1.0f) * b.w * 0.45f, oy = b.h * (0.15f + 0.3f * float(i % 2));
            ctx.fx->draw(ctx, ctx.fxRect(FX_SPARKLE, (f + i * 2) % 8),
                         SDL_FRect{b.x + b.w / 2 + ox - 10, b.y + oy - 4, 20, 20});
        }
    }
}

void Npc::drawOverlay(GameContext &ctx) const {
    if (!ctx.font || visibility() <= 0.5f || !_shown) {
        return;
    }
    if (_spec.mode == SLEEP && !_near) {
        // Z letters float up from the nightcap and fade
        SDL_FRect b = body();
        for (int i = 0; i < 3; ++i) {
            float t = std::fmod(_clock * 0.45f + float(i) / 3.0f, 1.0f);
            int size = Z_SIZE - 2 + int(t * 4.0f);
            float x = b.x + b.w * 0.7f + t * 10.0f + std::sin(t * 6.0f + float(i)) * 2.0f;
            float y = b.y - 4.0f - t * 22.0f;
            ctx.font->draw(ctx, "Z", int(x), int(y), size);
        }
    }
    if (!canTalk() || ctx.quest.dialogOpen()) {
        return;
    }
    // a little speech cloud with three dots rippling: ENTER to talk
    SDL_FRect b = body();
    SDL_Rect cloud{int(_x) - 8, int(b.y) - 16, 16, 9};
    cloud.x = std::clamp(cloud.x, 2, SCREEN_WIDTH - cloud.w - 2);
    SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 255);
    SDL_RenderFillRect(ctx.renderer, &cloud);
    if (_angry) {
        SDL_SetRenderDrawColor(ctx.renderer, 0x40, 0xc0, 0x40, 255);
    } else {
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xf0, 0xf0, 255);
    }
    SDL_RenderDrawRect(ctx.renderer, &cloud);
    SDL_Rect tail{cloud.x + 5, cloud.y + cloud.h, 2, 2};
    SDL_RenderFillRect(ctx.renderer, &tail);
    for (int i = 0; i < 3; ++i) {
        float wave = std::sin(_clock * 6.0f - float(i) * 1.1f);
        SDL_Rect dot{cloud.x + 3 + i * 4, cloud.y + 4 - (wave > 0.3f ? 1 : 0), 2, 2};
        auto shade = Uint8(wave > 0.3f ? 255 : 150);
        SDL_SetRenderDrawColor(ctx.renderer, shade, shade, shade, 255);
        SDL_RenderFillRect(ctx.renderer, &dot);
    }
}

bool Npc::canTalk() const {
    return _shown && _near && visibility() > 0.5f && (!lines().empty() || (!_spec.heal.empty() && !_angry));
}

float Npc::distance(const SDL_Rect &player) const {
    return std::fabs(float(player.x + player.w / 2) - _x);
}

bool Npc::healDue(const GameContext &ctx) const {
    return !_spec.heal.empty() && !_angry && _feedPause <= 0 && ctx.energy < GameContext::MAX_ENERGY;
}

void Npc::talk(GameContext &ctx) {
    _talked = true;
    SDL_FPoint head{_x, body().y};
    if (healDue(ctx)) {
        _feedPause = FEED_PAUSE;
        ctx.energy = GameContext::MAX_ENERGY;
        ctx.healedAt = ctx.millis;
        ctx.quest.say(ctx, _spec.name, _spec.heal, head);
        return;
    }
    std::string text;
    for (const auto &line: lines()) {
        text += (text.empty() ? "" : "|") + line;
    }
    ctx.quest.say(ctx, _spec.name, text, head, _angry);
}
