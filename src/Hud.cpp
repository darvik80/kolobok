#include "Hud.h"
#include "GameContext.h"
#include "Font.h"
#include "Lang.h"
#include "Texture.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace {
    constexpr int TEXT = 12;
    constexpr int ICON = 20;
    constexpr int BAR_W = 110;
    constexpr int BAR_H = 10;
    // how long the compact layout shows the screen name and the chosen thing
    constexpr uint32_t BANNER_MS = 2500;
    constexpr uint32_t FADE_MS = 400;

    void panel(SDL_Renderer *renderer, SDL_Rect rect, bool goldTop) {
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
        SDL_Rect line{rect.x, goldTop ? rect.y : rect.y + rect.h - 2, rect.w, 2};
        SDL_RenderFillRect(renderer, &line);
    }

    void triangle(SDL_Renderer *renderer, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_Color color) {
        SDL_Vertex v[3] = {{a, color, {}}, {b, color, {}}, {c, color, {}}};
        SDL_RenderGeometry(renderer, nullptr, v, 3, nullptr, 0);
    }

    void key(GameContext &ctx, SDL_Rect rect, TouchKey which, bool overWorld) {
        auto *renderer = ctx.renderer;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, overWorld ? 0x70 : 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, overWorld ? 0xa0 : 0xff);
        SDL_RenderDrawRect(renderer, &rect);
        SDL_Color mark{0xf0, 0xe0, 0xb0, Uint8(overWorld ? 0xc0 : 0xff)};
        float cx = float(rect.x) + float(rect.w) / 2, cy = float(rect.y) + float(rect.h) / 2;
        float s = float(std::min(rect.w, rect.h)) * 0.22f;
        switch (which) {
            case TOUCH_LEFT:
                triangle(renderer, {cx - s, cy}, {cx + s, cy - s}, {cx + s, cy + s}, mark);
                break;
            case TOUCH_RIGHT:
                triangle(renderer, {cx + s, cy}, {cx - s, cy - s}, {cx - s, cy + s}, mark);
                break;
            case TOUCH_JUMP:
                triangle(renderer, {cx, cy - s}, {cx - s, cy + s}, {cx + s, cy + s}, mark);
                break;
            default: {
                auto label = tr("ДЕЙСТВИЕ");
                int size = ctx.font->width(label, 8) <= rect.w - 6 ? 8 : 6;
                ctx.font->draw(ctx, label, rect.x + (rect.w - ctx.font->width(label, size)) / 2,
                               rect.y + (rect.h - size) / 2, size);
                break;
            }
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
}

Hud::Layout Hud::layout() {
    Layout l;
    int bottom = VIEW_H - WORLD_Y - WORLD_H;
    l.compact = bottom < 60;
    l.lang = SDL_Rect{84, (WORLD_Y - 16) / 2, 24, 16};
    if (l.compact) {
        constexpr int SLOT = 28;
        constexpr int GAP = 4;
        int x0 = (VIEW_W - (BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP)) / 2;
        for (int i = 0; i < BAG_SLOTS; ++i) {
            l.slots[i] = SDL_Rect{x0 + i * (SLOT + GAP), (WORLD_Y - SLOT) / 2, SLOT, SLOT};
        }
        // over the bottom corners of the world, where the thumbs rest
        constexpr int W = 64;
        constexpr int H = 52;
        int y = VIEW_H - H - 6;
        l.keys[TOUCH_LEFT] = SDL_Rect{8, y, W, H};
        l.keys[TOUCH_RIGHT] = SDL_Rect{8 + W + 6, y, W, H};
        l.keys[TOUCH_ENTER] = SDL_Rect{VIEW_W - 2 * W - 14, y, W, H};
        l.keys[TOUCH_JUMP] = SDL_Rect{VIEW_W - W - 8, y, W, H};
    } else {
        constexpr int SLOT = 36;
        constexpr int GAP = 8;
        int top = WORLD_Y + WORLD_H;
        int x0 = (VIEW_W - (BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP)) / 2;
        for (int i = 0; i < BAG_SLOTS; ++i) {
            l.slots[i] = SDL_Rect{x0 + i * (SLOT + GAP), top + 20, SLOT, SLOT};
        }
        l.keys[TOUCH_LEFT] = SDL_Rect{12, top + 10, 80, bottom - 18};
        l.keys[TOUCH_RIGHT] = SDL_Rect{100, top + 10, 80, bottom - 18};
        l.keys[TOUCH_ENTER] = SDL_Rect{VIEW_W - 180, top + 10, 80, bottom - 18};
        l.keys[TOUCH_JUMP] = SDL_Rect{VIEW_W - 92, top + 10, 80, bottom - 18};
    }
    return l;
}

void Hud::banner(GameContext &ctx, const std::string &text, uint32_t since, int y) {
    if (text.empty() || since >= BANNER_MS) {
        return;
    }
    float fade = since + FADE_MS > BANNER_MS ? float(BANNER_MS - since) / float(FADE_MS) : 1.0f;
    int w = ctx.font->width(text, 8);
    SDL_Rect back{(VIEW_W - w) / 2 - 8, y, w + 16, 16};
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ctx.renderer, 0x1b, 0x14, 0x24, Uint8(200 * fade));
    SDL_RenderFillRect(ctx.renderer, &back);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    if (fade > 0.3f) {
        ctx.font->draw(ctx, text, back.x + 8, y + 4, 8);
    }
}

void Hud::draw(GameContext &ctx) {
    auto *renderer = ctx.renderer;
    auto l = layout();
    int bottom = VIEW_H - WORLD_Y - WORLD_H;
    panel(renderer, SDL_Rect{0, 0, VIEW_W, WORLD_Y}, false);
    panel(renderer, SDL_Rect{0, WORLD_Y + WORLD_H, VIEW_W, bottom}, true);

    drawCoin(ctx, SDL_FRect{12, (WORLD_Y - ICON) / 2.0f, ICON, ICON}, float(ctx.millis) / 2000.0f);
    if (!ctx.font) {
        return;
    }
    ctx.font->draw(ctx, std::to_string(ctx.coins), 12 + ICON + 6, (WORLD_Y - TEXT) / 2, TEXT);

    SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
    SDL_RenderDrawRect(renderer, &l.lang);
    ctx.font->draw(ctx, lang::code(), l.lang.x + (l.lang.w - 16) / 2, l.lang.y + 4, 8);

    auto title = tr(ctx.title);
    if (title != _title) {
        _title = title;
        _titleAt = ctx.millis;
    }
    if (!l.compact) {
        ctx.font->draw(ctx, title, (VIEW_W - ctx.font->width(title, TEXT)) / 2, (WORLD_Y - TEXT) / 2, TEXT);
    }

    // strength: green while healthy, yellow, red when one more touch may finish him
    auto strength = tr("СИЛА");
    int barX = VIEW_W - 12 - BAR_W;
    int barY = (WORLD_Y - BAR_H) / 2;
    ctx.font->draw(ctx, strength, barX - ctx.font->width(strength, 8) - 6, (WORLD_Y - 8) / 2, 8);
    SDL_Rect frame{barX - 2, barY - 2, BAR_W + 4, BAR_H + 4};
    SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
    SDL_RenderDrawRect(renderer, &frame);
    SDL_Rect back{barX, barY, BAR_W, BAR_H};
    SDL_SetRenderDrawColor(renderer, 0x2c, 0x22, 0x38, 0xff);
    SDL_RenderFillRect(renderer, &back);
    int energy = std::clamp(ctx.energy, 0, 100);
    SDL_Rect fill{barX, barY, BAR_W * energy / 100, BAR_H};
    if (energy > 50) {
        SDL_SetRenderDrawColor(renderer, 0x5c, 0xc8, 0x4a, 0xff);
    } else if (energy > 25) {
        SDL_SetRenderDrawColor(renderer, 0xe8, 0xc0, 0x30, 0xff);
    } else {
        SDL_SetRenderDrawColor(renderer, 0xd8, 0x3a, 0x2a, 0xff);
    }
    SDL_RenderFillRect(renderer, &fill);
    // just got strength back: the bar flashes white a few times and fades
    constexpr uint32_t FLASH_MS = 1000;
    uint32_t since = ctx.millis - ctx.healedAt;
    if (ctx.healedAt != 0 && since < FLASH_MS) {
        float pulse = 0.5f + 0.5f * std::cos(float(since) / 1000.0f * 6.0f * 3.14159f);
        auto alpha = Uint8(200.0f * pulse * (1.0f - float(since) / float(FLASH_MS)));
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0xff, 0xff, 0xe0, alpha);
        SDL_RenderFillRect(renderer, &fill);
        SDL_Rect glow{frame.x - 1, frame.y - 1, frame.w + 2, frame.h + 2};
        SDL_RenderDrawRect(renderer, &glow);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    // the bag: the chosen thing is framed in gold and named
    const auto &quest = ctx.quest;
    std::string chosen = quest.selected < (int) quest.bag.size() ? quest.nameOf(quest.bag[quest.selected]) : "";
    if (quest.selected != _selected || quest.bag.size() != _bagSize) {
        _selected = quest.selected;
        _bagSize = quest.bag.size();
        _selectedAt = ctx.millis;
    }
    for (int i = 0; i < BAG_SLOTS; ++i) {
        SDL_SetRenderDrawColor(renderer, 0x2c, 0x22, 0x38, 0xff);
        SDL_RenderFillRect(renderer, &l.slots[i]);
        SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
        SDL_RenderDrawRect(renderer, &l.slots[i]);
        quest.drawSlot(ctx, i, l.slots[i]);
    }
    if (l.compact) {
        banner(ctx, title, ctx.millis - _titleAt, WORLD_Y + 4);
        if (!chosen.empty() && _selectedAt != _titleAt) {
            banner(ctx, chosen, ctx.millis - _selectedAt, WORLD_Y + 22);
        }
    } else {
        auto label = tr("КОТОМКА") + (chosen.empty() ? "" : ": " + chosen);
        ctx.font->draw(ctx, label, (VIEW_W - ctx.font->width(label, 8)) / 2, WORLD_Y + WORLD_H + 8, 8);
        if (!ctx.touch) {
            auto help = tr("СТРЕЛКИ - ИДТИ  ПРОБЕЛ - ПРЫЖОК  ENTER - ДЕЙСТВИЕ  1-6, Q, E - КОТОМКА  F3 - ЯЗЫК  F11 - ЭКРАН");
            ctx.font->draw(ctx, help, (VIEW_W - ctx.font->width(help, 6)) / 2, VIEW_H - 12, 6);
        }
    }

    if (ctx.touch) {
        for (int k = 0; k < TOUCH_KEYS; ++k) {
            key(ctx, l.keys[k], TouchKey(k), l.compact);
        }
    }

    quest.drawFinale(ctx);
    quest.drawMenu(ctx);
}
