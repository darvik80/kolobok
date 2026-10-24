#pragma once

#include "Texture.h"
#include <string_view>

// Bitmap font made of 16x16 glyph tiles from the tileset (Cyrillic, Latin, digits, punctuation)
class Font {
    Texture::Ptr _texture;
    int _columns{44};
    int _margin{1};
    int _spacing{2};

    [[nodiscard]] static int glyph(uint32_t codepoint);

    static uint32_t decode(std::string_view text, size_t &pos);

public:
    static constexpr int TILE = 16;

    std::error_code load(GameContext &ctx, std::string_view path);

    // size: glyph height on screen in logical pixels
    void draw(GameContext &ctx, std::string_view utf8, int x, int y, int size) const;

    // tint glyphs (white atlas → multiply); restore to 255,255,255 after special draws
    void setColor(Uint8 r, Uint8 g, Uint8 b) const;

    [[nodiscard]] int width(std::string_view utf8, int size) const;
};
