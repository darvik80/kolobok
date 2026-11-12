#include "Overlay.h"
#include "FileIO.h"
#include "Hud.h"
#include "Lang.h"
#include "Save.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

namespace {
    constexpr int STORY_SIZE = 8;
    constexpr int STORY_LINE = STORY_SIZE + 2;
    constexpr int MENU_SIZE = 12;

    int chromeH(const GameContext &ctx) {
        if (!ctx.touch || (ctx.hidePads && ctx.padConnected)) {
            return 0;
        }
        return Hud::touchChromeH();
    }

    bool showHidePadsItem(const GameContext &ctx) {
        return ctx.touch && ctx.padConnected;
    }

    std::vector<std::string> pauseItems(const GameContext &ctx) {
        std::vector<std::string> items{
                tr("Продолжить"),
                tr("Сказка"),
                tr("Обратная связь"),
                tr("Сохранить"),
                tr("Новая игра"),
        };
        if (showHidePadsItem(ctx)) {
            items.push_back(ctx.hidePads ? tr("Показать кнопки") : tr("Скрыть кнопки"));
        }
        items.push_back(tr("Выйти"));
        return items;
    }

    int pauseHideIndex(const GameContext &ctx) {
        return showHidePadsItem(ctx) ? 5 : -1;
    }

    int pauseQuitIndex(const GameContext &ctx) {
        return int(pauseItems(ctx).size()) - 1;
    }

    std::vector<std::string> bootItems() {
        return {tr("Продолжить"), tr("Новая игра"), tr("Выйти")};
    }

    std::vector<std::string> feastChoiceItems() {
        return {tr("Завершить сказку"), tr("Собрать всё злато")};
    }

    // how many story rows fit in the panel (leave room for hint + phone pads)
    int storyVisible(const GameContext &ctx) {
        int panelH = VIEW_H - 40 - chromeH(ctx);
        int textH = panelH - 20 - 18; // top pad + hint band
        return std::max(6, textH / STORY_LINE);
    }

    std::vector<std::string> wrapLine(const Font &font, const std::string &text, int maxW, int size) {
        std::vector<std::string> out;
        if (text.empty()) {
            out.emplace_back();
            return out;
        }
        size_t start = 0;
        while (start < text.size()) {
            size_t end = start;
            size_t lastSpace = std::string::npos;
            while (end < text.size()) {
                size_t next = end;
                // advance one UTF-8 codepoint roughly by bytes, measuring width
                if ((unsigned char) text[end] < 0x80) {
                    next = end + 1;
                } else if ((unsigned char) text[end] < 0xe0) {
                    next = std::min(text.size(), end + 2);
                } else if ((unsigned char) text[end] < 0xf0) {
                    next = std::min(text.size(), end + 3);
                } else {
                    next = std::min(text.size(), end + 4);
                }
                auto piece = text.substr(start, next - start);
                if (font.width(piece, size) > maxW) {
                    break;
                }
                if (text[end] == ' ') {
                    lastSpace = end;
                }
                end = next;
            }
            if (end == start) {
                // single glyph wider than the box
                end = std::min(text.size(), start + 1);
            } else if (end < text.size() && lastSpace != std::string::npos && lastSpace > start) {
                end = lastSpace;
            }
            auto line = text.substr(start, end - start);
            while (!line.empty() && line.front() == ' ') {
                line.erase(line.begin());
            }
            out.push_back(line);
            start = end;
            while (start < text.size() && text[start] == ' ') {
                ++start;
            }
        }
        return out;
    }

    std::string stripMd(std::string s) {
        // drop image lines and soft markdown
        if (s.rfind("![", 0) == 0) {
            return {};
        }
        for (const char *tag: {"**", "__", "*", "_"}) {
            for (size_t p = 0; (p = s.find(tag, p)) != std::string::npos;) {
                s.erase(p, strlen(tag));
            }
        }
        return s;
    }

    void dim(SDL_Renderer *r) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
        SDL_RenderFillRect(r, nullptr);
    }

    void box(SDL_Renderer *r, SDL_FRect rect) {
        SDL_SetRenderDrawColor(r, 0x1a, 0x14, 0x2a, 255);
        SDL_RenderFillRect(r, &rect);
        SDL_SetRenderDrawColor(r, 0xf0, 0xc0, 0x30, 255);
        SDL_RenderRect(r, &rect);
    }
}

void Overlay::openBoot() {
    _kind = OverlayKind::Boot;
    _index = 0;
}

void Overlay::openPause() {
    _kind = OverlayKind::Pause;
    _index = 0;
    _savedFlash = false;
}

void Overlay::openQuitAsk() {
    _from = _kind;
    _kind = OverlayKind::QuitAsk;
}

void Overlay::openNewGameAsk() {
    _kind = OverlayKind::NewGameAsk;
}

void Overlay::openFeastChoice() {
    _kind = OverlayKind::FeastChoice;
    _index = 0;
}

void Overlay::openGoldDone() {
    _kind = OverlayKind::GoldDone;
    _index = 0;
}

void Overlay::openStory(GameContext &ctx) {
    _kind = OverlayKind::Story;
    _scroll = 0;
    _scrollDir = 0;
    _scrollDragging = false;
    _chapter = 0;
    loadStory(ctx);
}

void Overlay::openFeedback() {
    _kind = OverlayKind::Feedback;
    _index = 0;
}

void Overlay::close() {
    _kind = OverlayKind::None;
    _scrollDir = 0;
    _scrollDragging = false;
    _savedFlash = false;
}

int Overlay::storyMaxScroll(const GameContext &ctx) const {
    return std::max(0, int(_lines.size()) - storyVisible(ctx));
}

void Overlay::setStoryScroll(GameContext &ctx, int line) {
    _scroll = std::clamp(line, 0, storyMaxScroll(ctx));
}

SDL_FRect Overlay::storyPanel(const GameContext &ctx) const {
    return {16, 20, float(VIEW_W - 32), float(VIEW_H - 40 - touchChromeH(ctx))};
}

SDL_FRect Overlay::storyScrollTrack(const GameContext &ctx) const {
    auto panel = storyPanel(ctx);
    constexpr float pad = 8;
    // wide enough for a mouse / thumb; the drawn bar sits inside this hit strip
    return {panel.x + panel.w - 22, panel.y + pad, 16, panel.h - pad * 2 - 16};
}

SDL_FRect Overlay::storyScrollThumb(const GameContext &ctx) const {
    auto track = storyScrollTrack(ctx);
    int maxScroll = storyMaxScroll(ctx);
    int visible = storyVisible(ctx);
    int total = std::max(1, int(_lines.size()));
    float thumbH = std::max(18.0f, track.h * float(visible) / float(total));
    float travel = std::max(0.0f, track.h - thumbH);
    float t = maxScroll > 0 ? float(_scroll) / float(maxScroll) : 0;
    return {track.x, track.y + travel * t, track.w, thumbH};
}

void Overlay::tickScroll(GameContext &ctx, int dir) {
    if (_kind != OverlayKind::Story || _scrollDragging) {
        if (dir == 0) {
            _scrollDir = 0;
        }
        return;
    }
    if (dir == 0) {
        _scrollDir = 0;
        return;
    }
    uint32_t now = SDL_GetTicks();
    auto step = [&]() {
        if (dir > 0) {
            setStoryScroll(ctx, _scroll + 1);
        } else {
            setStoryScroll(ctx, _scroll - 1);
        }
    };
    if (dir != _scrollDir) {
        _scrollDir = dir;
        _scrollHeldAt = now;
        _scrollLast = now;
        step(); // first step on press; hold keeps going after the delay
        return;
    }
    // wait a beat after the first step, then repeat
    if (now - _scrollHeldAt < 280 || now - _scrollLast < 70) {
        return;
    }
    _scrollLast = now;
    step();
}

void Overlay::markSaved(uint32_t millis) {
    _savedFlash = true;
    _savedAt = millis;
}

void Overlay::loadStory(GameContext &ctx) {
    _storyLang = lang::english() ? "en" : "ru";
    auto raw = readFile(std::string("assets/story/") + _storyLang + ".md");
    wrapStory(ctx, raw.value_or(""));
}

void Overlay::wrapStory(GameContext &ctx, const std::string &raw) {
    _lines.clear();
    _chapters.clear();
    if (!ctx.font || raw.empty()) {
        _lines.push_back(tr("(Сказка не найдена)"));
        return;
    }
    constexpr int maxW = VIEW_W - 48;
    std::istringstream in(raw);
    std::string line;
    bool skipTail = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        auto clean = stripMd(line);
        if (clean.rfind("## ", 0) == 0) {
            auto title = clean.substr(3);
            // drop the download section at the end
            if (title == "Сыграть" || title == "Play") {
                skipTail = true;
                continue;
            }
            if (skipTail) {
                continue;
            }
            if (!_lines.empty()) {
                _lines.emplace_back();
            }
            _chapters.push_back(int(_lines.size()));
            for (auto &w: wrapLine(*ctx.font, title, maxW, STORY_SIZE + 2)) {
                _lines.push_back(w);
            }
            _lines.emplace_back();
            continue;
        }
        if (skipTail || clean.empty()) {
            if (!skipTail && clean.empty()) {
                _lines.emplace_back();
            }
            continue;
        }
        for (auto &w: wrapLine(*ctx.font, clean, maxW, STORY_SIZE)) {
            _lines.push_back(w);
        }
    }
    if (_chapters.empty()) {
        _chapters.push_back(0);
    }
}

void Overlay::drawPanel(GameContext &ctx, const std::string &title, const std::vector<std::string> &items,
                        bool cursor) const {
    if (!ctx.font) {
        return;
    }
    // never tint the bitmap font: color-mod + colour-key bleeds into a box around every glyph
    ctx.font->setColor(255, 255, 255);
    int maxItem = 0;
    for (auto &s: items) {
        maxItem = std::max(maxItem, ctx.font->width(s, MENU_SIZE));
    }
    int tw = ctx.font->width(title, MENU_SIZE);
    int rowH = 24;
    int w = std::max(tw, maxItem) + 48;
    int h = 32 + int(items.size()) * rowH + 16;
    int chrome = touchChromeH(ctx);
    SDL_FRect rect{float((VIEW_W - w) / 2), float((VIEW_H - chrome - h) / 2), float(w), float(h)};
    box(ctx.renderer, rect);
    ctx.font->draw(ctx, title, (VIEW_W - tw) / 2, int(rect.y) + 10, MENU_SIZE);
    for (int i = 0; i < (int) items.size(); ++i) {
        int y = int(rect.y) + 34 + i * rowH;
        bool selected = cursor && i == _index;
        if (selected) {
            // warm dark bar + gold frame; text stays yellow like the rest
            SDL_FRect bar{rect.x + 6, float(y - 4), rect.w - 12, float(rowH)};
            SDL_SetRenderDrawColor(ctx.renderer, 0x3a, 0x28, 0x10, 255);
            SDL_RenderFillRect(ctx.renderer, &bar);
            SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc0, 0x30, 255);
            SDL_RenderRect(ctx.renderer, &bar);
            SDL_FRect inner{bar.x + 1, bar.y + 1, bar.w - 2, bar.h - 2};
            SDL_RenderRect(ctx.renderer, &inner);
            // left chevron
            float cx = bar.x + 10;
            float cy = bar.y + bar.h / 2;
            SDL_Vertex v[3] = {
                    {{cx, cy - 5}, {1, 0.75f, 0.19f, 1}, {0, 0}},
                    {{cx + 7, cy}, {1, 0.75f, 0.19f, 1}, {0, 0}},
                    {{cx, cy + 5}, {1, 0.75f, 0.19f, 1}, {0, 0}},
            };
            SDL_RenderGeometry(ctx.renderer, nullptr, v, 3, nullptr, 0);
        }
        ctx.font->draw(ctx, items[i], int(rect.x) + 24, y, MENU_SIZE);
    }
}

int Overlay::touchChromeH(const GameContext &ctx) {
    return chromeH(ctx);
}

void Overlay::drawTouchChrome(GameContext &ctx) const {
    if (chromeH(ctx) == 0 || !ctx.renderer) {
        return;
    }
    auto l = Hud::layout();
    if (_kind == OverlayKind::QuitAsk || _kind == OverlayKind::NewGameAsk) {
        Hud::drawPad(ctx, l.keys[TOUCH_RIGHT], TOUCH_GFX_PAD, false, tr("НЕТ"));
        Hud::drawPad(ctx, l.keys[TOUCH_ENTER], TOUCH_GFX_CIRCLE, false, tr("ДА"));
        return;
    }
    if (_kind == OverlayKind::GoldDone) {
        Hud::drawPad(ctx, l.keys[TOUCH_ENTER], TOUCH_GFX_CIRCLE, false, tr("ДА"));
        return;
    }
    Hud::drawPad(ctx, l.keys[TOUCH_LEFT], TOUCH_GFX_LEFT, false, tr("НАЗАД"));
    Hud::drawPad(ctx, l.keys[TOUCH_JUMP], TOUCH_GFX_UP, false, tr("ВВЕРХ"));
    Hud::drawPad(ctx, l.keys[TOUCH_RIGHT], TOUCH_GFX_DOWN, false, tr("ВНИЗ"));
    Hud::drawPad(ctx, l.keys[TOUCH_ENTER], TOUCH_GFX_CIRCLE, false, tr("ENTER"));
}

void Overlay::drawStory(GameContext &ctx) const {
    if (!ctx.font) {
        return;
    }
    SDL_FRect rect = storyPanel(ctx);
    box(ctx.renderer, rect);
    int visible = storyVisible(ctx);
    int y0 = int(rect.y) + 10;
    int shown = 0;
    for (int i = _scroll; i < (int) _lines.size() && shown < visible; ++i, ++shown) {
        int size = STORY_SIZE;
        bool heading = std::find(_chapters.begin(), _chapters.end(), i) != _chapters.end();
        if (heading) {
            size = STORY_SIZE + 2;
        }
        ctx.font->draw(ctx, _lines[i], 28, y0 + shown * STORY_LINE, size);
    }
    if (storyMaxScroll(ctx) > 0) {
        auto track = storyScrollTrack(ctx);
        auto thumb = storyScrollThumb(ctx);
        // draw a thinner groove inside the hit strip
        SDL_FRect groove{track.x + 4, track.y, track.w - 8, track.h};
        SDL_FRect knob{thumb.x + 4, thumb.y, thumb.w - 8, thumb.h};
        SDL_SetRenderDrawColor(ctx.renderer, 0x2a, 0x20, 0x38, 255);
        SDL_RenderFillRect(ctx.renderer, &groove);
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc0, 0x30, 255);
        SDL_RenderFillRect(ctx.renderer, &knob);
        SDL_RenderRect(ctx.renderer, &groove);
    }
    if (!ctx.touch) {
        auto hint = tr("ДЕРЖИ СТРЕЛКИ - ЛИСТАТЬ   ESC - НАЗАД");
        int hintY = int(rect.y + rect.h) - 14;
        ctx.font->draw(ctx, hint, (VIEW_W - ctx.font->width(hint, 6)) / 2, hintY, 6);
    }
}

bool Overlay::pointerDown(GameContext &ctx, float x, float y) {
    if (_kind != OverlayKind::Story || storyMaxScroll(ctx) <= 0) {
        return false;
    }
    SDL_FPoint p{x, y};
    auto track = storyScrollTrack(ctx);
    auto thumb = storyScrollThumb(ctx);
    // generous hit strip: mouse and fat fingers both land here
    SDL_FRect hit{track.x - 4, track.y - 4, track.w + 12, track.h + 8};
    if (!SDL_PointInRectFloat(&p, &hit)) {
        return false;
    }
    if (!SDL_PointInRectFloat(&p, &thumb)) {
        // jump the thumb so its center sits under the pointer
        float thumbH = thumb.h;
        float travel = std::max(0.0f, track.h - thumbH);
        float rel = std::clamp(y - track.y - thumbH * 0.5f, 0.0f, travel);
        int maxScroll = storyMaxScroll(ctx);
        setStoryScroll(ctx, travel > 0 ? int(std::lround(rel / travel * float(maxScroll))) : 0);
        thumb = storyScrollThumb(ctx);
    }
    _scrollDragging = true;
    _scrollDragGrab = y - storyScrollThumb(ctx).y;
    _scrollDir = 0;
    return true;
}

bool Overlay::pointerMove(GameContext &ctx, float x, float y) {
    (void) x;
    if (!_scrollDragging || _kind != OverlayKind::Story) {
        return false;
    }
    auto track = storyScrollTrack(ctx);
    float thumbH = storyScrollThumb(ctx).h;
    float travel = std::max(0.0f, track.h - thumbH);
    float rel = std::clamp(y - _scrollDragGrab - track.y, 0.0f, travel);
    int maxScroll = storyMaxScroll(ctx);
    setStoryScroll(ctx, travel > 0 ? int(std::lround(rel / travel * float(maxScroll))) : 0);
    return true;
}

void Overlay::pointerUp() {
    _scrollDragging = false;
}

void Overlay::drawFeedback(GameContext &ctx) const {
    std::vector<std::string> items{
            tr("Страница игры"),
            tr("Форма на сайте"),
            tr("Написать письмо"),
            tr("Назад"),
    };
    drawPanel(ctx, tr("Обратная связь"), items, true);
    if (!ctx.font) {
        return;
    }
    auto note = tr("Напиши, что понравилось или где застрял.");
    int noteY = VIEW_H - 28 - touchChromeH(ctx);
    ctx.font->draw(ctx, note, (VIEW_W - ctx.font->width(note, 7)) / 2, noteY, 7);
}

void Overlay::draw(GameContext &ctx) const {
    if (_kind == OverlayKind::None || !ctx.renderer) {
        return;
    }
    dim(ctx.renderer);
    switch (_kind) {
        case OverlayKind::Boot:
            drawPanel(ctx, tr("Колобок"), bootItems(), true);
            break;
        case OverlayKind::Pause: {
            drawPanel(ctx, tr("Пауза"), pauseItems(ctx), true);
            if (_savedFlash && ctx.font && ctx.millis - _savedAt < 1500) {
                auto ok = tr("Сохранено");
                int y = VIEW_H - 24 - touchChromeH(ctx);
                ctx.font->draw(ctx, ok, (VIEW_W - ctx.font->width(ok, 8)) / 2, y, 8);
            }
            break;
        }
        case OverlayKind::QuitAsk:
        case OverlayKind::NewGameAsk:
        case OverlayKind::GoldDone: {
            if (!ctx.font) {
                break;
            }
            std::string question = _kind == OverlayKind::NewGameAsk ? tr("Начать сначала?")
                                   : _kind == OverlayKind::GoldDone  ? tr("Всё злато собрано!")
                                                                    : tr("Выйти из игры?");
            std::string answer = ctx.touch ? std::string{}
                                 : _kind == OverlayKind::GoldDone ? tr("ENTER - НА ЗАСТАВКУ")
                                                                  : tr("ENTER - да   ESC - нет");
            int w = std::max(ctx.font->width(question, 12), answer.empty() ? 0 : ctx.font->width(answer, 8)) + 32;
            int boxH = answer.empty() ? 44 : 60;
            SDL_FRect boxRect{float((VIEW_W - w) / 2), float(VIEW_H / 2 - boxH / 2 - touchChromeH(ctx) / 2), float(w),
                              float(boxH)};
            box(ctx.renderer, boxRect);
            ctx.font->draw(ctx, question, (VIEW_W - ctx.font->width(question, 12)) / 2, int(boxRect.y) + 12, 12);
            if (!answer.empty()) {
                ctx.font->draw(ctx, answer, (VIEW_W - ctx.font->width(answer, 8)) / 2, int(boxRect.y) + 38, 8);
            }
            break;
        }
        case OverlayKind::FeastChoice:
            drawPanel(ctx, tr("Сказка"), feastChoiceItems(), true);
            break;
        case OverlayKind::Story:
            drawStory(ctx);
            break;
        case OverlayKind::Feedback:
            drawFeedback(ctx);
            break;
        default:
            break;
    }
    drawTouchChrome(ctx);
}

bool Overlay::key(GameContext &ctx, SDL_Scancode key, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame,
                  bool *endTale) {
    auto set = [&](bool *flag) {
        if (flag) {
            *flag = true;
        }
    };
    if (_kind == OverlayKind::None) {
        return false;
    }
    if (_kind == OverlayKind::QuitAsk) {
        if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_Y) {
            set(quitGame);
            return true;
        }
        if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_N) {
            if (_from == OverlayKind::Boot) {
                _kind = OverlayKind::Boot;
                _index = 2;
            } else {
                _kind = OverlayKind::Pause;
                _index = pauseQuitIndex(ctx);
            }
            return true;
        }
        return true;
    }
    if (_kind == OverlayKind::NewGameAsk) {
        if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_Y) {
            set(newGame);
            close();
            return true;
        }
        if (key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_N) {
            _kind = OverlayKind::Pause;
            _index = 4;
            return true;
        }
        return true;
    }
    if (_kind == OverlayKind::GoldDone) {
        if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_SPACE ||
            key == SDL_SCANCODE_ESCAPE) {
            set(endTale);
            close();
            return true;
        }
        return true;
    }
    if (_kind == OverlayKind::FeastChoice) {
        int count = int(feastChoiceItems().size());
        if (key == SDL_SCANCODE_UP || key == SDL_SCANCODE_W) {
            _index = (_index + count - 1) % count;
            return true;
        }
        if (key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_S) {
            _index = (_index + 1) % count;
            return true;
        }
        if (key == SDL_SCANCODE_ESCAPE) {
            // keep hunting gold (same as the second item)
            close();
            return true;
        }
        if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER || key == SDL_SCANCODE_SPACE) {
            if (_index == 0) {
                set(endTale);
            }
            close();
            return true;
        }
        return true;
    }
    if (_kind == OverlayKind::Story) {
        if (key == SDL_SCANCODE_ESCAPE) {
            _kind = OverlayKind::Pause;
            _index = 1;
            _scrollDragging = false;
            return true;
        }
        // up/down are hold-only via tickScroll; page keys still jump by chapter
        if (key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_S || key == SDL_SCANCODE_UP || key == SDL_SCANCODE_W) {
            return true;
        }
        if (key == SDL_SCANCODE_PAGEDOWN || key == SDL_SCANCODE_RIGHT) {
            _chapter = std::min(_chapter + 1, int(_chapters.size()) - 1);
            setStoryScroll(ctx, _chapters[_chapter]);
            return true;
        }
        if (key == SDL_SCANCODE_PAGEUP || key == SDL_SCANCODE_LEFT) {
            _chapter = std::max(0, _chapter - 1);
            setStoryScroll(ctx, _chapters[_chapter]);
            return true;
        }
        // reload if language flipped while reading
        if ((lang::english() ? "en" : "ru") != _storyLang) {
            loadStory(ctx);
            _scroll = 0;
            _chapter = 0;
        }
        return true;
    }

    int count = 0;
    if (_kind == OverlayKind::Boot) {
        count = int(bootItems().size());
    } else if (_kind == OverlayKind::Pause) {
        count = int(pauseItems(ctx).size());
        if (count > 0 && _index >= count) {
            _index = count - 1;
        }
    } else if (_kind == OverlayKind::Feedback) {
        count = 4;
    }

    if (key == SDL_SCANCODE_UP || key == SDL_SCANCODE_W) {
        _index = (_index + count - 1) % count;
        return true;
    }
    if (key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_S) {
        _index = (_index + 1) % count;
        return true;
    }
    if (key == SDL_SCANCODE_ESCAPE) {
        if (_kind == OverlayKind::Boot) {
            openQuitAsk();
            return true;
        }
        if (_kind == OverlayKind::Feedback) {
            _kind = OverlayKind::Pause;
            _index = 2;
            return true;
        }
        close();
        return true;
    }
    if (key != SDL_SCANCODE_RETURN && key != SDL_SCANCODE_KP_ENTER && key != SDL_SCANCODE_SPACE) {
        return true;
    }

    if (_kind == OverlayKind::Boot) {
        if (_index == 0) {
            set(loadSave);
            close();
        } else if (_index == 1) {
            set(newGame);
            close();
        } else {
            openQuitAsk();
        }
        return true;
    }
    if (_kind == OverlayKind::Feedback) {
        const char *urls[] = {
                "https://cogitor.dev/kolobok",
                "https://cogitor.dev/contact",
                "mailto:darvik80@gmail.com?subject=Kolobok",
                nullptr,
        };
        if (_index == 3) {
            _kind = OverlayKind::Pause;
            _index = 2;
        } else if (urls[_index]) {
            SDL_OpenURL(urls[_index]);
        }
        return true;
    }
    // Pause
    if (_index == pauseHideIndex(ctx)) {
        ctx.hidePads = !ctx.hidePads;
        Save::setHidePads(ctx.hidePads);
        return true;
    }
    switch (_index) {
        case 0:
            close();
            break;
        case 1:
            openStory(ctx);
            break;
        case 2:
            openFeedback();
            break;
        case 3:
            set(doSave);
            break;
        case 4:
            openNewGameAsk();
            break;
        default:
            openQuitAsk();
            break;
    }
    return true;
}

bool Overlay::touch(GameContext &ctx, float x, float y, bool *quitGame, bool *doSave, bool *loadSave,
                    bool *newGame, bool *endTale) {
    if (_kind == OverlayKind::None || !ctx.touch) {
        return false;
    }
    SDL_FPoint p{x, y};

    auto l = Hud::layout();
    if (_kind == OverlayKind::Story && pointerDown(ctx, x, y)) {
        return true;
    }
    if (chromeH(ctx) > 0) {
        if (_kind == OverlayKind::QuitAsk || _kind == OverlayKind::NewGameAsk) {
            if (SDL_PointInRectFloat(&p, &l.keys[TOUCH_RIGHT])) {
                return key(ctx, SDL_SCANCODE_ESCAPE, quitGame, doSave, loadSave, newGame, endTale);
            }
            if (SDL_PointInRectFloat(&p, &l.keys[TOUCH_ENTER])) {
                return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame, endTale);
            }
            return true;
        }
        if (_kind == OverlayKind::GoldDone) {
            if (SDL_PointInRectFloat(&p, &l.keys[TOUCH_ENTER])) {
                return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame, endTale);
            }
            return true;
        }
        if (_kind == OverlayKind::Story) {
            // up/down pads are held for tickScroll; only Back is a tap
            if (SDL_PointInRectFloat(&p, &l.keys[TOUCH_LEFT])) {
                return key(ctx, SDL_SCANCODE_ESCAPE, quitGame, doSave, loadSave, newGame, endTale);
            }
            if (SDL_PointInRectFloat(&p, &l.keys[TOUCH_JUMP]) || SDL_PointInRectFloat(&p, &l.keys[TOUCH_RIGHT]) ||
                SDL_PointInRectFloat(&p, &l.keys[TOUCH_ENTER])) {
                return true;
            }
        } else {
            const struct {
                TouchKey which;
                SDL_Scancode sc;
            } chrome[] = {
                    {TOUCH_LEFT, SDL_SCANCODE_ESCAPE},
                    {TOUCH_JUMP, SDL_SCANCODE_UP},
                    {TOUCH_RIGHT, SDL_SCANCODE_DOWN},
                    {TOUCH_ENTER, SDL_SCANCODE_RETURN},
            };
            for (auto &c: chrome) {
                if (SDL_PointInRectFloat(&p, &l.keys[c.which])) {
                    return key(ctx, c.sc, quitGame, doSave, loadSave, newGame, endTale);
                }
            }
        }
    } else if (_kind == OverlayKind::QuitAsk || _kind == OverlayKind::NewGameAsk || _kind == OverlayKind::GoldDone) {
        return true;
    }

    // tap a menu row: select and confirm in one go
    if (_kind == OverlayKind::Boot || _kind == OverlayKind::Pause || _kind == OverlayKind::Feedback ||
        _kind == OverlayKind::FeastChoice) {
        std::vector<std::string> items;
        std::string title;
        if (_kind == OverlayKind::Boot) {
            title = tr("Колобок");
            items = bootItems();
        } else if (_kind == OverlayKind::Pause) {
            title = tr("Пауза");
            items = pauseItems(ctx);
        } else if (_kind == OverlayKind::FeastChoice) {
            title = tr("Сказка");
            items = feastChoiceItems();
        } else {
            title = tr("Обратная связь");
            items = {tr("Страница игры"), tr("Форма на сайте"), tr("Написать письмо"), tr("Назад")};
        }
        if (!ctx.font) {
            return true;
        }
        int maxItem = 0;
        for (auto &s: items) {
            maxItem = std::max(maxItem, ctx.font->width(s, MENU_SIZE));
        }
        int tw = ctx.font->width(title, MENU_SIZE);
        int rowH = 24;
        int w = std::max(tw, maxItem) + 48;
        int h = 32 + int(items.size()) * rowH + 16;
        int chrome = touchChromeH(ctx);
        SDL_FRect rect{float((VIEW_W - w) / 2), float((VIEW_H - chrome - h) / 2), float(w), float(h)};
        for (int i = 0; i < (int) items.size(); ++i) {
            SDL_FRect row{rect.x + 6, rect.y + 34 + float(i * rowH) - 4, rect.w - 12, float(rowH)};
            if (SDL_PointInRectFloat(&p, &row)) {
                _index = i;
                return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame, endTale);
            }
        }
    }
    return true;
}
