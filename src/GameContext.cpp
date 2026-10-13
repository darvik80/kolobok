#define _USE_MATH_DEFINES
//
// Created by Ivan Kishchenko on 26.09.2021.
//

#include "GameContext.h"
#include "Texture.h"
#include <algorithm>
#include <cmath>
#include <iostream>

void drawFx(GameContext &ctx, FxRow row, uint32_t millis, uint32_t frameMs, SDL_FRect dst) {
    if (!ctx.fx) {
        return;
    }
    int frame = int(millis / frameMs);
    float progress = float(millis % frameMs) / float(frameMs);
    ctx.fx->draw(ctx, ctx.fxRect(row, frame), dst);
    ctx.fx->setAlpha(Uint8(std::lround(255.0f * progress)));
    ctx.fx->draw(ctx, ctx.fxRect(row, frame + 1), dst);
    ctx.fx->setAlpha(255);
}

void drawCoin(GameContext &ctx, SDL_FRect dst, float turns) {
    if (!ctx.fx) {
        return;
    }
    // the face picture squeezed by the cosine of the angle; edge-on it keeps the thickness of the rim
    float c = std::cos(turns * 2.0f * float(M_PI));
    float w = std::max(0.14f, std::fabs(c)) * dst.w;
    // the face catches the light when it looks at us, the back side is a little darker
    float light = (c < 0 ? 0.78f : 0.9f) + 0.1f * std::fabs(c);
    auto shade = Uint8(std::lround(255.0f * light));
    ctx.fx->setColor(shade, shade, Uint8(shade * 0.95f));
    ctx.fx->draw(ctx, ctx.fxRect(FX_COIN, 0), SDL_FRect{dst.x + (dst.w - w) / 2, dst.y, w, dst.h},
                 c < 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    ctx.fx->setColor(255, 255, 255);
}

void drawFlame(GameContext &ctx, SDL_FPoint base, float height, float seed) {
    if (!ctx.flame) {
        return;
    }
    auto &flame = *ctx.flame;
    SDL_Rect src{0, 0, flame.getWidth(), flame.getHeight()};
    float t = float(ctx.millis) / 1000.0f + seed;
    auto fract = [](float v) { return v - std::floor(v); };

    // a tongue tears off the tip and fades rising
    float p = fract(t / 0.62f);
    float th = height * 0.34f * (1.0f - p);
    flame.setBlendMode(SDL_BLENDMODE_ADD);
    flame.setColor(255, 120, 30);
    flame.setAlpha(Uint8(std::lround(200.0f * (1.0f - p))));
    flame.draw(ctx, src, SDL_FRect{base.x - th * 0.25f + std::sin(t * 5.0f) * height * 0.08f,
                                   base.y - height * (0.62f + 0.55f * p) - th, th * 0.5f, th});

    struct Layer {
        float size, rise, speed;
        SDL_Color color;
        float alpha;
        SDL_BlendMode blend;
    };
    // outside in: a dark red-orange body, a bright orange flame, a pale yellow core low in it
    const Layer layers[]{
            {1.0f, 0.0f, 1.0f, {235, 70, 15, 255}, 0.85f, SDL_BLENDMODE_BLEND},
            {0.78f, 0.03f, 1.3f, {255, 150, 35, 255}, 0.9f, SDL_BLENDMODE_ADD},
            {0.46f, 0.06f, 1.7f, {255, 235, 170, 255}, 1.0f, SDL_BLENDMODE_ADD},
    };
    int i = 0;
    for (const auto &l: layers) {
        float s = seed * 3.1f + float(i++) * 1.7f;
        float hs = 1.0f + 0.13f * std::sin(t * 9.1f * l.speed + s) + 0.07f * std::sin(t * 23.7f + 2.0f * s);
        float ws = 1.0f + 0.07f * std::sin(t * 13.3f * l.speed + s * 0.7f);
        float h = height * l.size * hs;
        float w = height * 0.5f * l.size * ws;
        float bottom = base.y - height * l.rise;
        double angle = 7.0 * std::sin(t * 3.1f * l.speed + s) + 3.0 * std::sin(t * 8.3f + s * 1.3f);
        flame.setBlendMode(l.blend);
        flame.setColor(l.color.r, l.color.g, l.color.b);
        flame.setAlpha(Uint8(std::lround(255.0f * l.alpha)));
        flame.draw(ctx, src, SDL_FRect{base.x - w / 2, bottom - h, w, h}, angle, SDL_FPoint{w / 2, h * 0.85f});
    }
    flame.setBlendMode(SDL_BLENDMODE_ADD);
    flame.setColor(255, 255, 255);
    flame.setAlpha(255);

    // sparks drift up out of it
    if (!ctx.glow) {
        return;
    }
    auto &glow = *ctx.glow;
    SDL_Rect gsrc{0, 0, glow.getWidth(), glow.getHeight()};
    glow.setColor(255, 190, 80);
    for (int k = 0; k < 3; ++k) {
        float q = fract(t / 1.15f + float(k) * 0.37f + seed * 0.13f);
        float x = base.x + std::sin(q * 7.0f + float(k) * 2.0f + seed) * height * 0.28f * q;
        float y = base.y - height * (0.5f + 1.5f * q);
        float size = 2.2f * (1.0f - q * 0.5f);
        glow.setAlpha(Uint8(std::lround(255.0f * (1.0f - q))));
        glow.draw(ctx, gsrc, SDL_FRect{x - size / 2, y - size / 2, size, size});
    }
    glow.setColor(255, 255, 255);
    glow.setAlpha(255);
}

size_t AnimationStrategyRepeat::nextFrame(GameContext &ctx, uint64_t delay, size_t size) {
    return ctx.millis / delay % size;
}

size_t AnimationStrategySingle::nextFrame(GameContext &ctx, uint64_t delay, size_t size) {
    if (_nextFrame == UINT64_MAX) {
        millis = ctx.millis;
        _nextFrame = 0;
    }

    _nextFrame = (ctx.millis - millis) / delay;
    if (_nextFrame >= size) {
        _nextFrame = size - 1;
    }

    return _nextFrame;
}
