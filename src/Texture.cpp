//
// Created by Ivan Kishchenko on 25.09.2021.
//

#include "Texture.h"
#include <SDL2/SDL_image.h>
#include <cmath>

std::error_code Texture::load(GameContext& ctx, std::string_view path, std::optional<SDL_Color> colorKey) {
    SDL_Surface *surface = IMG_Load(path.data());
    if (!surface) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to load image %s! SDL_image Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }

    if (colorKey) {
        SDL_SetColorKey(surface, SDL_TRUE, SDL_MapRGB(surface->format, colorKey->r, colorKey->g, colorKey->b));
    }
    _texture = SDL_CreateTextureFromSurface(ctx.renderer, surface);
    SDL_FreeSurface(surface);
    if (!_texture) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to create texture from %s! SDL Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }
    if (SDL_QueryTexture(_texture, nullptr, nullptr, &_width, &_height)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Failed to record metadata for a newly loaded image file %s! SDL Error: %s", path.data(), SDL_GetError());
        return std::make_error_code(std::errc::invalid_argument);
    }

    return {};
}

void Texture::draw(GameContext& ctx, SDL_Rect src, SDL_Rect dst, SDL_RendererFlip flip) {
    if (SDL_RenderCopyEx(ctx.renderer, _texture, &src, &dst, 0.0, nullptr, flip)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to render image, %s", SDL_GetError());
    }
}

std::error_code Texture::createGlow(GameContext& ctx, int size) {
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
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
            pixels[y * surface->pitch / 4 + x] = SDL_MapRGBA(surface->format, v, v, v, 255);
        }
    }
    _texture = SDL_CreateTextureFromSurface(ctx.renderer, surface);
    SDL_FreeSurface(surface);
    if (!_texture) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    _width = _height = size;
    SDL_SetTextureBlendMode(_texture, SDL_BLENDMODE_ADD);
    setSmooth();
    return {};
}

void Texture::draw(GameContext& ctx, SDL_Rect src, SDL_FRect dst, SDL_RendererFlip flip) {
    if (SDL_RenderCopyExF(ctx.renderer, _texture, &src, &dst, 0.0, nullptr, flip)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unable to render image, %s", SDL_GetError());
    }
}

void Texture::setAlpha(Uint8 alpha) {
    SDL_SetTextureAlphaMod(_texture, alpha);
}

void Texture::setColor(Uint8 r, Uint8 g, Uint8 b) {
    SDL_SetTextureColorMod(_texture, r, g, b);
}

void Texture::setSmooth() {
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(_texture, SDL_ScaleModeLinear);
#endif
}

Texture::~Texture() {
    if (_texture) {
        SDL_DestroyTexture(_texture);
    }
}
