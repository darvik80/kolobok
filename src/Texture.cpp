//
// Created by Ivan Kishchenko on 25.09.2021.
//

#include "Texture.h"
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>

std::error_code Texture::load(GameContext& ctx, std::string_view path, std::optional<SDL_Color> colorKey) {
    SDL_Surface *surface = IMG_Load(path.data());
    if (!surface) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to load image %s! SDL_image Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }

    if (colorKey) {
        SDL_SetSurfaceColorKey(surface, true, SDL_MapSurfaceRGB(surface, colorKey->r, colorKey->g, colorKey->b));
    }
    _texture = SDL_CreateTextureFromSurface(ctx.renderer, surface);
    SDL_DestroySurface(surface);
    if (!_texture) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to create texture from %s! SDL Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }
    float w, h;
    if (!SDL_GetTextureSize(_texture, &w, &h)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Failed to record metadata for a newly loaded image file %s! SDL Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }
    _width = int(w);
    _height = int(h);

    return {};
}

void Texture::draw(GameContext& ctx, SDL_Rect src, SDL_FRect dst, SDL_FlipMode flip) {
    SDL_FRect fsrc = toFRect(src);
    if (flip == SDL_FLIP_NONE) {
        if (!SDL_RenderTexture(ctx.renderer, _texture, &fsrc, &dst)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to render image: %s", SDL_GetError());
        }
    } else {
        if (!SDL_RenderTextureRotated(ctx.renderer, _texture, &fsrc, &dst, 0.0, nullptr, flip)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to render image: %s", SDL_GetError());
        }
    }
}

std::error_code Texture::createGlow(GameContext& ctx, int size) {
    SDL_Surface *surface = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_RGBA32);
    if (!surface) {
        return std::make_error_code(std::errc::not_enough_memory);
    }
    auto *pixels = static_cast<Uint32 *>(surface->pixels);
    float r = (float) size / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float d = std::hypot((float) x + 0.5f - r, (float) y + 0.5f - r) / r;
            float a = d < 1.0f ? (1.0f - d) * (1.0f - d) : 0.0f;
            auto v = Uint8(std::lround(255.0f * a));
            pixels[y * surface->pitch / 4 + x] = SDL_MapSurfaceRGBA(surface, 255, 255, 255, v);
        }
    }
    _texture = SDL_CreateTextureFromSurface(ctx.renderer, surface);
    SDL_DestroySurface(surface);
    if (!_texture) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    _width = _height = size;
    SDL_SetTextureBlendMode(_texture, SDL_BLENDMODE_ADD);
    setSmooth();
    return {};
}

std::error_code Texture::createFlame(GameContext& ctx, int width, int height) {
    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    if (!surface) {
        return std::make_error_code(std::errc::not_enough_memory);
    }
    auto *pixels = static_cast<Uint32 *>(surface->pixels);
    constexpr float BELLY = 0.28f;  // the widest place, from the bottom
    for (int y = 0; y < height; ++y) {
        // v: 0 at the bottom, 1 at the tip
        float v = 1.0f - ((float) y + 0.5f) / (float) height;
        float half = v < BELLY ? std::sqrt(std::max(0.0f, 1.0f - std::pow((BELLY - v) / BELLY, 2.0f)))
                               : std::pow(1.0f - (v - BELLY) / (1.0f - BELLY), 1.4f);
        for (int x = 0; x < width; ++x) {
            float u = std::fabs(((float) x + 0.5f) / (float) width * 2.0f - 1.0f);
            float a = half > 0.0f ? std::max(0.0f, 1.0f - u / half) : 0.0f;
            a = std::pow(a, 0.7f) * std::min(1.0f, v / 0.08f);
            pixels[y * surface->pitch / 4 + x] = SDL_MapSurfaceRGBA(surface, 255, 255, 255, Uint8(std::lround(255.0f * a)));
        }
    }
    _texture = SDL_CreateTextureFromSurface(ctx.renderer, surface);
    SDL_DestroySurface(surface);
    if (!_texture) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    _width = width;
    _height = height;
    SDL_SetTextureBlendMode(_texture, SDL_BLENDMODE_ADD);
    setSmooth();
    return {};
}

void Texture::draw(GameContext& ctx, SDL_Rect src, SDL_FRect dst, double angle, SDL_FPoint center) {
    SDL_FRect fsrc = toFRect(src);
    if (!SDL_RenderTextureRotated(ctx.renderer, _texture, &fsrc, &dst, angle, &center, SDL_FLIP_NONE)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to render image, %s", SDL_GetError());
    }
}

void Texture::setBlendMode(SDL_BlendMode mode) {
    SDL_SetTextureBlendMode(_texture, mode);
}

void Texture::setAlpha(Uint8 alpha) {
    SDL_SetTextureAlphaMod(_texture, alpha);
}

void Texture::setColor(Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetTextureColorMod(_texture, r, g, b);
}

void Texture::setSmooth() {
    SDL_SetTextureScaleMode(_texture, SDL_SCALEMODE_LINEAR);
}

Texture::~Texture() {
    if (_texture) {
        SDL_DestroyTexture(_texture);
    }
}
