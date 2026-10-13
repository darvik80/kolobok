//
// Created by Ivan Kishchenko on 26.09.2021.
//

#pragma once

#include "Texture.h"
#include <vector>

class AnimationSprite {
    Texture::Ptr _refTexture;
protected:
    std::vector<SDL_Rect> _frames;
    uint64_t _delay;
    size_t _curFrame;
    SDL_FlipMode _flip{SDL_FLIP_NONE};
public:
    AnimationSprite(Texture::Ptr refTexture, std::vector<SDL_Rect> &frames, uint64_t delay);

    size_t frames() {
        return _frames.size();
    }

    bool isEnd() {
        return _curFrame == (_frames.size() - 1);
    }

    bool isStart() {
        return !_curFrame;
    }

    void setFrame(size_t frame) {
        _curFrame = frame % _frames.size();
    }

    void setFlip(SDL_FlipMode flip) {
        _flip = flip;
    }

    void draw(GameContext &ctx, const SDL_FRect &rect);
};

class RepeatableAnimationSprite : public AnimationSprite {
public:
    RepeatableAnimationSprite(const Texture::Ptr &refTexture, std::vector<SDL_Rect> &frames, uint64_t delay)
            : AnimationSprite(refTexture, frames, delay) {}

    void update(GameContext &ctx) {
        _curFrame = ctx.strategyRepeat.nextFrame(ctx, _delay, _frames.size());
    }
};

class SingleAnimationSprite : public AnimationSprite {
public:
    SingleAnimationSprite(const Texture::Ptr &refTexture, std::vector<SDL_Rect> &frames, uint64_t delay)
            : AnimationSprite(refTexture, frames, delay) {}

    void update(GameContext &ctx) {
        _curFrame = ctx.strategySingle.nextFrame(ctx, _delay, _frames.size());
    }
};
