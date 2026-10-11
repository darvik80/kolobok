#include "Ambience.h"
#include "GameContext.h"
#include "Texture.h"
#include <cmath>

namespace {
    constexpr float WIDTH = 640.0f;
    constexpr float GROUND = 210.0f;
    constexpr int FX_LEAF = 5;
    constexpr float MIST_FOG = 50.0f;     // motes of mist this big are fog, smaller ones are wisps

    const SDL_Color LEAF_COLORS[]{{235, 140, 50, 255}, {240, 195, 70, 255}, {200, 90, 40, 255}, {160, 190, 70, 255}};
    const SDL_Color PETAL_COLORS[]{{255, 175, 195, 255}, {255, 215, 225, 255}, {240, 140, 170, 255}};

    int countOf(Ambience::Kind kind) {
        switch (kind) {
            case Ambience::LEAVES:
                return 10;
            case Ambience::PETALS:
                return 14;
            case Ambience::FIREFLIES:
                return 18;
            case Ambience::SNOW:
                return 90;
            case Ambience::DUST:
                return 32;
            case Ambience::MIST:
                return 34;
            default:
                return 0;
        }
    }

    Uint8 byte(float v) {
        return Uint8(std::lround(std::fmin(1.0f, std::fmax(0.0f, v)) * 255.0f));
    }
}

void Ambience::setup(std::string_view kind, uint32_t seed) {
    _kind = kind == "leaves" ? LEAVES
          : kind == "petals" ? PETALS
          : kind == "fireflies" ? FIREFLIES
          : kind == "snow" ? SNOW
          : kind == "dust" ? DUST
          : kind == "mist" ? MIST : NONE;
    _seed = seed | 1u;
    _motes.resize(countOf(_kind));
    for (auto &mote: _motes) {
        spawn(mote, true);
    }
}

float Ambience::random(float lo, float hi) {
    _seed = _seed * 1664525u + 1013904223u;
    return lo + (hi - lo) * float(_seed >> 8) / float(1u << 24);
}

void Ambience::spawn(Mote &m, bool anywhere) {
    m.phase = random(0.0f, 6.283f);
    m.x = random(-30.0f, WIDTH);
    m.y = anywhere ? random(0.0f, GROUND) : random(-14.0f, -4.0f);
    switch (_kind) {
        case LEAVES:
        case PETALS:
            m.vx = random(0.15f, 0.45f);
            m.vy = random(0.22f, 0.45f);
            m.size = _kind == LEAVES ? random(5.0f, 7.0f) : random(3.0f, 4.5f);
            m.color = _kind == LEAVES ? LEAF_COLORS[int(random(0, 3.99f))] : PETAL_COLORS[int(random(0, 2.99f))];
            break;
        case FIREFLIES:
            m.x = random(10.0f, WIDTH - 10.0f);
            m.y = random(70.0f, GROUND - 8.0f);
            m.vx = random(0.6f, 1.4f);      // how fast it circles
            m.vy = random(0.9f, 1.8f);      // how fast it blinks
            m.size = random(8.0f, 12.0f);
            m.color = {200, 255, 120, 255};
            break;
        case SNOW:
            // big flakes are near: they fall faster
            m.size = random(0.8f, 2.4f);
            m.vy = 0.15f + m.size * 0.22f;
            m.vx = random(-0.25f, -0.05f);
            m.color = {255, 255, 255, 255};
            break;
        case DUST:
            m.y = random(20.0f, GROUND);
            m.vx = random(-0.06f, 0.06f);
            m.vy = random(-0.04f, 0.04f);
            m.size = random(2.5f, 4.5f);
            m.color = {255, 225, 175, 255};
            break;
        case MIST:
            if (random(0.0f, 1.0f) < 0.7f) {
                // a bank of fog drifting low over the ground
                m.size = random(MIST_FOG, 120.0f);
                m.x = random(-m.size / 2, WIDTH + m.size / 2);
                m.y = random(165.0f, GROUND + 4.0f);
                m.vx = random(0.04f, 0.16f);
                m.vy = 0;
                m.color = {165, 180, 225, 255};
            } else {
                // a will-o'-the-wisp: wanders and blinks like a firefly, cold green
                m.x = random(10.0f, WIDTH - 10.0f);
                m.y = random(70.0f, GROUND - 12.0f);
                m.vx = random(0.5f, 1.1f);
                m.vy = random(0.6f, 1.3f);
                m.size = random(9.0f, 13.0f);
                m.color = {120, 255, 190, 255};
            }
            break;
        default:
            break;
    }
}

void Ambience::update(GameContext &ctx) {
    float t = float(ctx.millis) / 1000.0f;
    for (auto &m: _motes) {
        switch (_kind) {
            case LEAVES:
            case PETALS:
                m.x += m.vx + 0.35f * std::sin(t * 1.7f + m.phase);
                m.y += m.vy + 0.12f * std::sin(t * 2.3f + m.phase);
                if (m.y > GROUND || m.x > WIDTH + 10) {
                    spawn(m, false);
                }
                break;
            case MIST:
                if (m.size >= MIST_FOG) {
                    m.x += m.vx;
                    m.y += 0.04f * std::sin(t * 0.5f + m.phase);
                    if (m.x - m.size / 2 > WIDTH) {
                        m.x = -m.size / 2;
                    }
                    break;
                }
                [[fallthrough]];
            case FIREFLIES:
                // wander around a slowly drifting point
                m.x += 0.25f * std::sin(t * m.vx + m.phase);
                m.y += 0.15f * std::cos(t * m.vx * 1.3f + m.phase);
                if (m.x < -10 || m.x > WIDTH + 10 || m.y < 40 || m.y > GROUND) {
                    spawn(m, true);
                }
                break;
            case SNOW:
                m.x += m.vx + 0.2f * std::sin(t * 1.1f + m.phase);
                m.y += m.vy;
                if (m.y > GROUND + 20) {
                    spawn(m, false);
                }
                if (m.x < -10) {
                    m.x += WIDTH + 20;
                }
                break;
            case DUST:
                m.x += m.vx + 0.04f * std::sin(t * 0.7f + m.phase);
                m.y += m.vy + 0.03f * std::cos(t * 0.9f + m.phase);
                if (m.x < -5 || m.x > WIDTH + 5 || m.y < 5 || m.y > GROUND) {
                    spawn(m, true);
                }
                break;
            default:
                break;
        }
    }
}

void Ambience::draw(GameContext &ctx) {
    if (_kind == NONE) {
        return;
    }
    float t = float(ctx.millis) / 1000.0f;
    if (_kind == LEAVES || _kind == PETALS) {
        if (!ctx.fx) {
            return;
        }
        for (const auto &m: _motes) {
            ctx.fx->setColor(m.color.r, m.color.g, m.color.b);
            // each leaf tumbles at its own pace
            auto frame = int(t * 7.0f + m.phase * 3.0f);
            ctx.fx->draw(ctx, ctx.fxRect(FxRow(FX_LEAF), frame),
                         SDL_FRect{m.x - m.size / 2, m.y - m.size / 2, m.size, m.size});
        }
        ctx.fx->setColor(255, 255, 255);
        return;
    }
    if (!ctx.glow) {
        return;
    }
    auto &glow = *ctx.glow;
    SDL_Rect src{0, 0, glow.getWidth(), glow.getHeight()};
    for (const auto &m: _motes) {
        float alpha, size = m.size;
        if (_kind == MIST && m.size >= MIST_FOG) {
            // fog is a flat, faint veil that breathes slowly
            glow.setBlendMode(SDL_BLENDMODE_BLEND);
            glow.setColor(m.color.r, m.color.g, m.color.b);
            glow.setAlpha(byte(0.2f + 0.07f * std::sin(t * 0.7f + m.phase)));
            glow.draw(ctx, src, SDL_FRect{m.x - size / 2, m.y - size * 0.2f, size, size * 0.4f});
            glow.setBlendMode(SDL_BLENDMODE_ADD);
            continue;
        }
        switch (_kind) {
            case MIST:
            case FIREFLIES: {
                float b = std::sin(t * m.vy + m.phase);
                alpha = b > 0 ? b * b : 0.0f;
                break;
            }
            case SNOW:
                glow.setBlendMode(SDL_BLENDMODE_BLEND);
                alpha = 1.0f;
                size = m.size * 2.6f;
                break;
            default:
                alpha = 0.45f + 0.3f * std::sin(t * 2.0f + m.phase);
                break;
        }
        glow.setColor(m.color.r, m.color.g, m.color.b);
        glow.setAlpha(byte(alpha));
        glow.draw(ctx, src, SDL_FRect{m.x - size / 2, m.y - size / 2, size, size});
        if (((_kind == FIREFLIES || _kind == MIST) && alpha > 0.05f) || _kind == SNOW) {
            // the bright body inside the halo
            float core = _kind == SNOW ? m.size * 1.2f : 2.4f;
            glow.setColor(_kind == SNOW ? 255 : 250, 255, _kind == SNOW ? 255 : 210);
            glow.draw(ctx, src, SDL_FRect{m.x - core / 2, m.y - core / 2, core, core});
        }
        glow.setBlendMode(SDL_BLENDMODE_ADD);
    }
    glow.setColor(255, 255, 255);
    glow.setAlpha(255);
}
