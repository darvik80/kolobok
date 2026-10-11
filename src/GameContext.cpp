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
