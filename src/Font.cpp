#include "Font.h"

namespace {
    constexpr int CYRILLIC_A = 2068;   // А..Е, Ё, Ж..Я
    constexpr int DIGIT_0 = 2101;
    constexpr int LATIN_A = 2121;
}

std::error_code Font::load(GameContext &ctx, std::string_view path) {
    _texture = std::make_shared<Texture>();
    return _texture->load(ctx, path, SDL_Color{0x51, 0xa2, 0xf3});
}

uint32_t Font::decode(std::string_view text, size_t &pos) {
    auto c = (unsigned char) text[pos++];
    if (c < 0x80) {
        return c;
    }
    int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : 3;
    uint32_t cp = c & (0x3F >> extra);
    for (int i = 0; i < extra && pos < text.size(); ++i) {
        cp = (cp << 6) | ((unsigned char) text[pos++] & 0x3F);
    }
    return cp;
}

int Font::glyph(uint32_t cp) {
    if (cp >= 0x430 && cp <= 0x44F) {
        cp -= 0x20;
    } else if (cp == 0x451) {
        cp = 0x401;
    } else if (cp >= 'a' && cp <= 'z') {
        cp -= 'a' - 'A';
    }

    if (cp >= 0x410 && cp <= 0x415) {
        return CYRILLIC_A + int(cp - 0x410);
    }
    if (cp == 0x401) {
        return CYRILLIC_A + 6;
    }
    if (cp >= 0x416 && cp <= 0x42F) {
        return CYRILLIC_A + 7 + int(cp - 0x416);
    }
    if (cp >= '0' && cp <= '9') {
        return DIGIT_0 + int(cp - '0');
    }
    if (cp >= 'A' && cp <= 'Z') {
        return LATIN_A + int(cp - 'A');
    }
    switch (cp) {
        case ':': return 2111;
        case ';': return 2112;
        case '!': return 2113;
        case '"': return 2114;
        case '?': return 2115;
        case '(': return 2116;
        case ')': return 2117;
        case '=': return 2118;
        case '.': return 2120;
        case ',': return 2151;
        case '\'': return 2152;
        case '-': return 2153;
        case '+': return 2154;
        default: return -1;
    }
}

void Font::draw(GameContext &ctx, std::string_view utf8, int x, int y, int size) const {
    if (!_texture) {
        return;
    }
    size_t pos = 0;
    while (pos < utf8.size()) {
        int id = glyph(decode(utf8, pos));
        if (id >= 0) {
            SDL_Rect src{
                    _margin + (id % _columns) * (TILE + _spacing),
                    _margin + (id / _columns) * (TILE + _spacing),
                    TILE, TILE
            };
            SDL_FRect dst{float(x), float(y), float(size), float(size)};
            _texture->draw(ctx, src, dst);
        }
        x += size;
    }
}

void Font::setColor(Uint8 r, Uint8 g, Uint8 b) const {
    if (_texture) {
        _texture->setColor(r, g, b);
    }
}

int Font::width(std::string_view utf8, int size) const {
    int count = 0;
    size_t pos = 0;
    while (pos < utf8.size()) {
        decode(utf8, pos);
        ++count;
    }
    return count * size;
}
