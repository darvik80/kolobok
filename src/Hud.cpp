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

    void drawFitted(GameContext &ctx, const std::string &text, int y, int size) {
        if (!ctx.font || text.empty()) {
            return;
        }
        int maxW = VIEW_W - 8;
        while (size > 4 && ctx.font->width(text, size) > maxW) {
            --size;
        }
        int w = ctx.font->width(text, size);
        ctx.font->draw(ctx, text, (VIEW_W - w) / 2, y, size);
    }

    void panel(SDL_Renderer *renderer, SDL_FRect rect, bool goldTop) {
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
        SDL_FRect line{rect.x, goldTop ? rect.y : rect.y + rect.h - 2, rect.w, 2};
        SDL_RenderFillRect(renderer, &line);
    }

    TouchGfx gfxOf(TouchKey which) {
        switch (which) {
            case TOUCH_LEFT:
                return TOUCH_GFX_LEFT;
            case TOUCH_RIGHT:
                return TOUCH_GFX_RIGHT;
            case TOUCH_JUMP:
                return TOUCH_GFX_UP;
            case TOUCH_JUMP_LEFT:
                return TOUCH_GFX_JUMP_LEFT;
            case TOUCH_JUMP_RIGHT:
                return TOUCH_GFX_JUMP_RIGHT;
            default:
                return TOUCH_GFX_CIRCLE;
        }
    }
}

void Hud::drawPad(GameContext &ctx, SDL_FRect rect, TouchGfx gfx, bool overWorld, const std::string &label,
                  bool holdFill) {
    if (!ctx.renderer || rect.w < 2 || rect.h < 2) {
        return;
    }
    // over the world: smaller picture, hitbox stays the whole rect so thumbs still land
    float side = std::min(rect.w, rect.h) * (overWorld ? 0.9f : 1.0f);
    float ax = rect.x < float(VIEW_W) * 0.5f ? rect.x : rect.x + rect.w - side;
    float ay = rect.y + rect.h - side;
    SDL_FRect art{ax, ay, side, side};
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    if (ctx.pad) {
        int cell = ctx.pad->getWidth() / 4;
        int col = int(gfx) % 4, row = int(gfx) / 4;
        // see the hero and the map through the wood; menus stay solid
        ctx.pad->setAlpha(overWorld ? 140 : 255);
        ctx.pad->draw(ctx, SDL_Rect{col * cell, row * cell, cell, cell}, art);
        ctx.pad->setAlpha(255);
    } else {
        SDL_SetRenderDrawColor(ctx.renderer, 0x1b, 0x14, 0x24, overWorld ? 0x55 : 0xff);
        SDL_RenderFillRect(ctx.renderer, &art);
        SDL_SetRenderDrawColor(ctx.renderer, 0xc8, 0x9b, 0x3c, overWorld ? 0x80 : 0xff);
        SDL_RenderRect(ctx.renderer, &art);
    }
    if (holdFill && ctx.dropHoldTicks > 0) {
        float t = std::min(1.0f, float(ctx.dropHoldTicks) / float(GameContext::DROP_HOLD_TICKS));
        SDL_FRect fill{art.x + 10, art.y + art.h - 10 - (art.h - 20) * t, art.w - 20, (art.h - 20) * t};
        SDL_SetRenderDrawColor(ctx.renderer, 0xc8, 0x9b, 0x3c, overWorld ? 0x70 : 0xa0);
        SDL_RenderFillRect(ctx.renderer, &fill);
    }
    if (!label.empty() && ctx.font) {
        ctx.font->setColor(0xf0, 0xe0, 0xb0);
        int size = ctx.font->width(label, 8) <= int(art.w) - 12 ? 8 : 6;
        int tw = ctx.font->width(label, size);
        bool center = gfx == TOUCH_GFX_CIRCLE || gfx == TOUCH_GFX_PAD;
        int tx = int(art.x + (art.w - float(tw)) * 0.5f);
        int ty = center ? int(art.y + (art.h - float(size)) * 0.5f) : int(art.y + art.h - float(size) - 6);
        ctx.font->draw(ctx, label, tx, ty, size);
        ctx.font->setColor(255, 255, 255);
    }
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
}

int Hud::touchChromeH() {
    auto l = layout();
    // overlay chrome is the main row; jump-direction sits over the world
    const TouchKey chrome[] = {TOUCH_LEFT, TOUCH_RIGHT, TOUCH_ENTER, TOUCH_JUMP};
    float top = float(VIEW_H);
    for (auto k: chrome) {
        if (l.keys[k].h > 1) {
            top = std::min(top, l.keys[k].y);
        }
    }
    return std::max(0, VIEW_H - int(top));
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
        constexpr int W = 76;
        constexpr int H = 64;
        constexpr int KGAP = 6;
        int yBot = VIEW_H - H - 4;
        int yTop = yBot - H - 4;
        l.keys[TOUCH_LEFT] = SDL_FRect{float(4), float(yBot), float(W), float(H)};
        l.keys[TOUCH_RIGHT] = SDL_FRect{float(4 + W + KGAP), float(yBot), float(W), float(H)};
        l.keys[TOUCH_ENTER] = SDL_FRect{float(VIEW_W - 2 * W - 4 - KGAP), float(yBot), float(W), float(H)};
        l.keys[TOUCH_JUMP] = SDL_FRect{float(VIEW_W - W - 4), float(yBot), float(W), float(H)};
        l.keys[TOUCH_JUMP_LEFT] = SDL_FRect{float(4), float(yTop), float(W), float(H)};
        l.keys[TOUCH_JUMP_RIGHT] = SDL_FRect{float(VIEW_W - W - 4), float(yTop), float(W), float(H)};
    } else {
        constexpr int SLOT = 36;
        constexpr int GAP = 8;
        int top = WORLD_Y + WORLD_H;
        int x0 = (VIEW_W - (BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP)) / 2;
        for (int i = 0; i < BAG_SLOTS; ++i) {
            l.slots[i] = SDL_FRect{float(x0 + i * (SLOT + GAP)), float(top + 20), float(SLOT), float(SLOT)};
        }
        constexpr int W = 88;
        int keyH = bottom - 14;
        int y = top + 8;
        l.keys[TOUCH_LEFT] = SDL_FRect{8.0f, float(y), float(W), float(keyH)};
        l.keys[TOUCH_RIGHT] = SDL_FRect{float(8 + W + 8), float(y), float(W), float(keyH)};
        l.keys[TOUCH_ENTER] = SDL_FRect{float(VIEW_W - 8 - 2 * W - 8), float(y), float(W), float(keyH)};
        l.keys[TOUCH_JUMP] = SDL_FRect{float(VIEW_W - 8 - W), float(y), float(W), float(keyH)};
        constexpr int JW = 56;
        float jy = float(top - JW - 4);
        l.keys[TOUCH_JUMP_LEFT] = SDL_FRect{8.0f, jy, float(JW), float(JW)};
        l.keys[TOUCH_JUMP_RIGHT] = SDL_FRect{float(VIEW_W - 8 - JW), jy, float(JW), float(JW)};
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

void Hud::draw(GameContext &ctx, bool showPads) {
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
        if (ctx.touch && !showPads) {
            drawFitted(ctx, tr("МЕНЮ - ПАУЗА И СКАЗКА"), VIEW_H - 12, 6);
        } else if (!ctx.touch) {
            drawFitted(ctx, tr("СТРЕЛКИ-ХОД  ПРОБЕЛ-ПРЫЖОК  ENTER-ГОВОРИТЬ  ДЕРЖАТЬ-ПОЛОЖИТЬ  1-6 КОТОМКА  M-МУЗЫКА  F3-ЯЗЫК"),
                       VIEW_H - 12, 6);
        }
    }

    if (showPads) {
        for (int k = 0; k < TOUCH_KEYS; ++k) {
            auto which = TouchKey(k);
            bool hold = which == TOUCH_ENTER;
            bool overWorld = l.keys[k].y < float(WORLD_Y + WORLD_H);
            drawPad(ctx, l.keys[k], gfxOf(which), overWorld, hold ? tr("ENTER") : std::string{}, hold);
        }
    }

    quest.drawFinale(ctx);
    quest.drawMenu(ctx);
}
