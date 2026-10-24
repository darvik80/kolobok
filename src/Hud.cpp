#include "Hud.h"
#include "GameContext.h"
#include "Font.h"
#include "Lang.h"
#include "Texture.h"
#include "Audio.h"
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

    void panel(SDL_Renderer *renderer, SDL_FRect rect, bool goldTop) {
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
        SDL_FRect line{rect.x, goldTop ? rect.y : rect.y + rect.h - 2, rect.w, 2};
        SDL_RenderFillRect(renderer, &line);
    }

    void triangle(SDL_Renderer *renderer, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_Color color) {
        SDL_Vertex v[3];
        SDL_FColor fcolor = {color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f};
        v[0].position = a; v[0].color = fcolor; v[0].tex_coord = {0.0f, 0.0f};
        v[1].position = b; v[1].color = fcolor; v[1].tex_coord = {0.0f, 0.0f};
        v[2].position = c; v[2].color = fcolor; v[2].tex_coord = {0.0f, 0.0f};
        SDL_RenderGeometry(renderer, nullptr, v, 3, nullptr, 0);
    }

    void key(GameContext &ctx, const SDL_FRect &rect, TouchKey which, bool overWorld) {
        auto *renderer = ctx.renderer;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, overWorld ? 0x70 : 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, overWorld ? 0xa0 : 0xff);
        SDL_RenderRect(renderer, &rect);
        SDL_Color mark{0xf0, 0xe0, 0xb0, Uint8(overWorld ? 0xc0 : 0xff)};
        float cx = rect.x + rect.w / 2, cy = rect.y + rect.h / 2;
        float s = std::min(rect.w, rect.h) * 0.22f;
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
                if (ctx.dropHoldTicks > 0) {
                    float t = std::min(1.0f, float(ctx.dropHoldTicks) / float(GameContext::DROP_HOLD_TICKS));
                    SDL_FRect fill{rect.x + 2, rect.y + rect.h - 2 - (rect.h - 4) * t, rect.w - 4, (rect.h - 4) * t};
                    SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, overWorld ? 0x90 : 0xd0);
                    SDL_RenderFillRect(renderer, &fill);
                }
                auto label = tr("ENTER");
                int size = ctx.font->width(label, 8) <= int(rect.w) - 6 ? 8 : 6;
                ctx.font->draw(ctx, label, int(rect.x + (rect.w - float(ctx.font->width(label, size))) / 2),
                               int(rect.y + (rect.h - float(size)) / 2), size);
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
    l.lang = SDL_FRect{84.0f, float((WORLD_Y - 16) / 2), 24.0f, 16.0f};
    l.music = SDL_FRect{116.0f, float((WORLD_Y - 16) / 2), 24.0f, 16.0f};
    l.menu = SDL_FRect{148.0f, float((WORLD_Y - 16) / 2), 40.0f, 16.0f};
    if (l.compact) {
        constexpr int SLOT = 28;
        constexpr int GAP = 4;
        int x0 = (VIEW_W - (BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP)) / 2;
        for (int i = 0; i < BAG_SLOTS; ++i) {
            l.slots[i] = SDL_FRect{float(x0 + i * (SLOT + GAP)), float((WORLD_Y - SLOT) / 2), float(SLOT), float(SLOT)};
        }
        // thumbs: walk left, action then jump on the right (jump outermost)
        constexpr int W = 64;
        constexpr int H = 52;
        int y = VIEW_H - H - 6;
        l.keys[TOUCH_LEFT] = SDL_FRect{float(8), float(y), float(W), float(H)};
        l.keys[TOUCH_RIGHT] = SDL_FRect{float(8 + W + 6), float(y), float(W), float(H)};
        l.keys[TOUCH_ENTER] = SDL_FRect{float(VIEW_W - 2 * W - 14), float(y), float(W), float(H)};
        l.keys[TOUCH_JUMP] = SDL_FRect{float(VIEW_W - W - 8), float(y), float(W), float(H)};
    } else {
        constexpr int SLOT = 36;
        constexpr int GAP = 8;
        int top = WORLD_Y + WORLD_H;
        int x0 = (VIEW_W - (BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP)) / 2;
        for (int i = 0; i < BAG_SLOTS; ++i) {
            l.slots[i] = SDL_FRect{float(x0 + i * (SLOT + GAP)), float(top + 20), float(SLOT), float(SLOT)};
        }
        l.keys[TOUCH_LEFT] = SDL_FRect{12.0f, float(top + 10), 80.0f, float(bottom - 18)};
        l.keys[TOUCH_RIGHT] = SDL_FRect{100.0f, float(top + 10), 80.0f, float(bottom - 18)};
        l.keys[TOUCH_ENTER] = SDL_FRect{float(VIEW_W - 180), float(top + 10), 80.0f, float(bottom - 18)};
        l.keys[TOUCH_JUMP] = SDL_FRect{float(VIEW_W - 92), float(top + 10), 80.0f, float(bottom - 18)};
    }
    return l;
}

void Hud::banner(GameContext &ctx, const std::string &text, uint32_t since, int y) {
    if (text.empty() || since >= BANNER_MS) {
        return;
    }
    float fade = since + FADE_MS > BANNER_MS ? float(BANNER_MS - since) / float(FADE_MS) : 1.0f;
    int w = ctx.font->width(text, 8);
    SDL_FRect back{float((VIEW_W - w) / 2 - 8), float(y), float(w + 16), 16.0f};
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ctx.renderer, 0x1b, 0x14, 0x24, Uint8(200 * fade));
    SDL_RenderFillRect(ctx.renderer, &back);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    if (fade > 0.3f) {
        ctx.font->draw(ctx, text, int(back.x) + 8, y + 4, 8);
    }
}

void Hud::draw(GameContext &ctx) {
    auto *renderer = ctx.renderer;
    auto l = layout();
    int bottom = VIEW_H - WORLD_Y - WORLD_H;
    panel(renderer, SDL_FRect{0.0f, 0.0f, float(VIEW_W), float(WORLD_Y)}, false);
    panel(renderer, SDL_FRect{0.0f, float(WORLD_Y + WORLD_H), float(VIEW_W), float(bottom)}, true);

    drawCoin(ctx, SDL_FRect{12, (WORLD_Y - ICON) / 2.0f, ICON, ICON}, float(ctx.millis) / 2000.0f);
    if (!ctx.font) {
        return;
    }
    ctx.font->draw(ctx, std::to_string(ctx.coins), 12 + ICON + 6, (WORLD_Y - TEXT) / 2, TEXT);

    SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
    SDL_RenderRect(renderer, &l.lang);
    ctx.font->draw(ctx, lang::code(), int(l.lang.x + (l.lang.w - 16.0f) / 2), int(l.lang.y) + 4, 8);

    SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
    SDL_RenderRect(renderer, &l.music);
    auto musicLabel = ctx.audio->isMusicEnabled() ? tr("МУЗ") : tr("ТИШ");
    ctx.font->draw(ctx, musicLabel, int(l.music.x + (l.music.w - float(ctx.font->width(musicLabel, 8))) / 2),
                   int(l.music.y) + 4, 8);

    if (ctx.touch) {
        SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
        SDL_RenderRect(renderer, &l.menu);
        auto menuLabel = tr("МЕНЮ");
        ctx.font->draw(ctx, menuLabel,
                       int(l.menu.x + (l.menu.w - float(ctx.font->width(menuLabel, 8))) / 2),
                       int(l.menu.y) + 4, 8);
    }

    auto title = ctx.title.empty() ? std::string{} : tr(ctx.title);
    if (title != _title) {
        _title = title;
        _titleAt = ctx.millis;
    }
    if (!l.compact && !title.empty()) {
        int tw = ctx.font->width(title, TEXT);
        int tx = (VIEW_W - tw) / 2;
        int ty = (WORLD_Y - TEXT) / 2;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
        SDL_FRect tbg{float(tx - 4), float(ty - 2), float(tw + 8), float(TEXT + 4)};
        SDL_RenderFillRect(renderer, &tbg);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        ctx.font->draw(ctx, title, tx, ty, TEXT);
    }

    // strength: green while healthy, yellow, red when one more touch may finish him
    auto strength = tr("СИЛА");
    int barX = VIEW_W - 12 - BAR_W;
    int barY = (WORLD_Y - BAR_H) / 2;
    ctx.font->draw(ctx, strength, barX - ctx.font->width(strength, 8) - 6, (WORLD_Y - 8) / 2, 8);
    SDL_FRect frame{float(barX - 2), float(barY - 2), float(BAR_W + 4), float(BAR_H + 4)};
    SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
    SDL_RenderRect(renderer, &frame);
    SDL_FRect back{float(barX), float(barY), float(BAR_W), float(BAR_H)};
    SDL_SetRenderDrawColor(renderer, 0x2c, 0x22, 0x38, 0xff);
    SDL_RenderFillRect(renderer, &back);
    int energy = std::clamp(ctx.energy, 0, 100);
    SDL_FRect fill{float(barX), float(barY), float(BAR_W * energy / 100), float(BAR_H)};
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
        SDL_FRect glow{frame.x - 1, frame.y - 1, frame.w + 2, frame.h + 2};
        SDL_RenderRect(renderer, &glow);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    // the bag: the chosen thing is framed in gold and named
    if (ctx.font) {
        ctx.font->setColor(255, 255, 255);
    }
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
        SDL_RenderRect(renderer, &l.slots[i]);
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
        if (ctx.touch) {
            auto help = tr("МЕНЮ - ПАУЗА И СКАЗКА");
            ctx.font->draw(ctx, help, (VIEW_W - ctx.font->width(help, 6)) / 2, VIEW_H - 12, 6);
        } else {
            auto help = tr("СТРЕЛКИ - ИДТИ  ПРОБЕЛ - ПРЫЖОК  ENTER - ГОВОРИТЬ  ДЕРЖАТЬ ENTER - ПОЛОЖИТЬ  1-6, Q, E - КОТОМКА  M - МУЗЫКА  F3 - ЯЗЫК  F11 - ЭКРАН");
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
