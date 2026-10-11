//
// Created by Ivan Kishchenko on 25.09.2021.
//

#pragma once

#include <optional>
#include <system_error>
#include <string_view>

#include "GameContext.h"

class Texture {
    SDL_Texture* _texture{};
    int _width{};
    int _height{};
public:
    typedef std::shared_ptr<Texture> Ptr;
public:

    // Without a color key the image's own alpha channel is used
    std::error_code load(GameContext& ctx, std::string_view path, std::optional<SDL_Color> colorKey = std::nullopt);

    // A soft white spot fading out to the edges, added onto what is under it (or blended with
    // setBlendMode); tinted with setColor
    std::error_code createGlow(GameContext& ctx, int size);

    // A white teardrop flame, wide at the bottom and tapering to a tip; added like the glow
    std::error_code createFlame(GameContext& ctx, int width, int height);

    void draw(GameContext& ctx, SDL_Rect src, SDL_Rect dst, SDL_RendererFlip flip = SDL_FLIP_NONE);

    // turned by angle degrees around center (relative to dst)
    void draw(GameContext& ctx, SDL_Rect src, SDL_FRect dst, double angle, SDL_FPoint center);

    // sub-pixel placement: the scene is rendered several texels per world pixel
    void draw(GameContext& ctx, SDL_Rect src, SDL_FRect dst, SDL_RendererFlip flip = SDL_FLIP_NONE);

    void setAlpha(Uint8 alpha);

    void setBlendMode(SDL_BlendMode mode);

    void setColor(Uint8 r, Uint8 g, Uint8 b);

    // Linear filtering for sprites shown at a non-integer scale; not for tile atlases, neighbours would bleed in
    void setSmooth();

    [[nodiscard]] int getWidth() const {
        return _width;
    }
    [[nodiscard]] int getHeight() const {
        return _height;
    }

    ~Texture();
};
