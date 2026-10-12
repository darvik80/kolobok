#include "Hud.h"
#include "GameContext.h"
#include "Font.h"
#include "Texture.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace {
    void panel(SDL_Renderer *renderer, SDL_Rect rect, bool goldTop) {
        SDL_SetRenderDrawColor(renderer, 0x1b, 0x14, 0x24, 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
        SDL_Rect line{rect.x, goldTop ? rect.y : rect.y + rect.h - 2, rect.w, 2};
        SDL_RenderFillRect(renderer, &line);
    }
}

void Hud::draw(GameContext &ctx) {
    auto *renderer = ctx.renderer;
    panel(renderer, SDL_Rect{0, 0, VIEW_W, WORLD_Y}, false);
    panel(renderer, SDL_Rect{0, WORLD_Y + WORLD_H, VIEW_W, VIEW_H - WORLD_Y - WORLD_H}, true);

    constexpr int TEXT = 12;
    constexpr int ICON = 20;
    drawCoin(ctx, SDL_FRect{12, (WORLD_Y - ICON) / 2.0f, ICON, ICON}, float(ctx.millis) / 2000.0f);
    if (!ctx.font) {
        return;
    }
    ctx.font->draw(ctx, std::to_string(ctx.coins), 12 + ICON + 6, (WORLD_Y - TEXT) / 2, TEXT);
    ctx.font->draw(ctx, ctx.title, (VIEW_W - ctx.font->width(ctx.title, TEXT)) / 2, (WORLD_Y - TEXT) / 2, TEXT);

    // strength: green while healthy, yellow, red when one more touch may finish him
    constexpr int BAR_W = 110;
    constexpr int BAR_H = 10;
    const char *strength = "СИЛА";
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
    }

    // the bag: the chosen thing is framed in gold and named over the slots
    int top = WORLD_Y + WORLD_H;
    const auto &quest = ctx.quest;
    std::string label = "КОТОМКА";
    if (quest.selected < (int) quest.bag.size()) {
        label += ": " + quest.nameOf(quest.bag[quest.selected]);
    }
    constexpr int SLOT = 36;
    constexpr int GAP = 8;
    int slotsW = BAG_SLOTS * SLOT + (BAG_SLOTS - 1) * GAP;
    int x0 = (VIEW_W - slotsW) / 2;
    ctx.font->draw(ctx, label, (VIEW_W - ctx.font->width(label, 8)) / 2, top + 8, 8);
    for (int i = 0; i < BAG_SLOTS; ++i) {
        SDL_Rect slot{x0 + i * (SLOT + GAP), top + 20, SLOT, SLOT};
        SDL_SetRenderDrawColor(renderer, 0x2c, 0x22, 0x38, 0xff);
        SDL_RenderFillRect(renderer, &slot);
        SDL_SetRenderDrawColor(renderer, 0x6b, 0x55, 0x80, 0xff);
        SDL_RenderDrawRect(renderer, &slot);
        quest.drawSlot(ctx, i, slot);
    }
    const char *help = "СТРЕЛКИ - ИДТИ  ПРОБЕЛ - ПРЫЖОК  ENTER - ДЕЙСТВИЕ  1-6, Q, E - КОТОМКА  F11 - ЭКРАН";
    ctx.font->draw(ctx, help, (VIEW_W - ctx.font->width(help, 6)) / 2, VIEW_H - 12, 6);

    auto drawTouchBtn = [&](SDL_Rect rect, const std::string &btnLabel) {
        SDL_SetRenderDrawColor(renderer, 0x2c, 0x22, 0x38, 0xff);
        SDL_RenderFillRect(renderer, &rect);
        SDL_SetRenderDrawColor(renderer, 0xc8, 0x9b, 0x3c, 0xff);
        SDL_RenderDrawRect(renderer, &rect);
        if (ctx.font) {
            ctx.font->draw(ctx, btnLabel, rect.x + (rect.w - ctx.font->width(btnLabel, 8)) / 2, rect.y + (rect.h - 8) / 2, 8);
        }
    };
    drawTouchBtn(SDL_Rect{20, 285, 70, 35}, "◄ ЛЕВО");
    drawTouchBtn(SDL_Rect{100, 285, 70, 35}, "ПРАВО ▶");
    drawTouchBtn(SDL_Rect{460, 285, 70, 35}, "ДЕЙСТВИЕ");
    drawTouchBtn(SDL_Rect{540, 285, 80, 35}, "ПРЫЖОК");

    quest.drawFinale(ctx);
    quest.drawMenu(ctx);
}
