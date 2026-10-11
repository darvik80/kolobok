#include "Npc.h"
#include "Font.h"
#include <algorithm>

namespace {
    constexpr int LABEL_SIZE = 6;
    constexpr int TEXT_SIZE = 8;
    constexpr int LINE_HEIGHT = 10;
    constexpr int TALK_DISTANCE_X = 40;
    constexpr int TALK_DISTANCE_Y = 28;
    constexpr int SCREEN_WIDTH = 640;
}

Npc::Npc(Texture::Ptr texture, std::string name, const std::string &text, int sprite, int x, int y)
        : _texture(std::move(texture)), _name(std::move(name)), _sprite(sprite), _x(x), _y(y) {
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('|', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        _lines.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
}

void Npc::update(GameContext &ctx) {
    const SDL_Rect &p = ctx.playerRect;
    int dx = std::abs((p.x + p.w / 2) - (_x + WIDTH / 2));
    int dy = std::abs((p.y + p.h / 2) - (_y + HEIGHT / 2));
    _near = dx < TALK_DISTANCE_X && dy < TALK_DISTANCE_Y;

    if (_near) {
        _frame = (ctx.millis / 300) % 2;
    } else {
        // wave once in a while, every member at its own moment
        _frame = ((ctx.millis + _x * 37) % 4000) < 250 ? 1 : 0;
    }
}

void Npc::draw(GameContext &ctx) const {
    SDL_Rect src{int(_sprite * 2 + _frame) * WIDTH, 0, WIDTH, HEIGHT};
    _texture->draw(ctx, src, SDL_Rect{_x, _y, WIDTH, HEIGHT});
}

void Npc::drawOverlay(GameContext &ctx) const {
    if (!ctx.font) {
        return;
    }
    if (_near) {
        drawDialog(ctx);
    } else {
        drawLabel(ctx);
    }
}

void Npc::drawLabel(GameContext &ctx) const {
    int w = ctx.font->width(_name, LABEL_SIZE);
    int x = std::clamp(_x + WIDTH / 2 - w / 2, 1, SCREEN_WIDTH - w - 1);
    int y = std::max(_y - LABEL_SIZE - 3, 0);

    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 140);
    SDL_Rect bg{x - 1, y - 1, w + 2, LABEL_SIZE + 2};
    SDL_RenderFillRect(ctx.renderer, &bg);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    ctx.font->draw(ctx, _name, x, y, LABEL_SIZE);
}

void Npc::drawDialog(GameContext &ctx) const {
    int w = ctx.font->width(_name, TEXT_SIZE);
    for (auto &line: _lines) {
        w = std::max(w, ctx.font->width(line, TEXT_SIZE));
    }
    int h = int(_lines.size() + 1) * LINE_HEIGHT + 2;
    SDL_Rect box{_x + WIDTH / 2 - w / 2 - 6, _y - h - 14, w + 12, h + 8};
    box.x = std::clamp(box.x, 2, SCREEN_WIDTH - box.w - 2);
    if (box.y < 2) {
        box.y = 2;
    }

    SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 255);
    SDL_RenderFillRect(ctx.renderer, &box);
    SDL_SetRenderDrawColor(ctx.renderer, 0xd0, 0x20, 0x20, 255);
    SDL_RenderDrawRect(ctx.renderer, &box);
    SDL_Rect inner{box.x + 2, box.y + 2, box.w - 4, box.h - 4};
    SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xf0, 0xf0, 255);
    SDL_RenderDrawRect(ctx.renderer, &inner);

    int y = box.y + 5;
    ctx.font->draw(ctx, _name, box.x + box.w / 2 - ctx.font->width(_name, TEXT_SIZE) / 2, y, TEXT_SIZE);
    for (auto &line: _lines) {
        y += LINE_HEIGHT;
        ctx.font->draw(ctx, line, box.x + 6, y + 2, TEXT_SIZE);
    }
}
