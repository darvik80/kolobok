#include "Overlay.h"
#include "FileIO.h"
#include "Lang.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <sstream>

namespace {
    constexpr int STORY_SIZE = 8;
    constexpr int STORY_LINE = STORY_SIZE + 2;
    constexpr int MENU_SIZE = 12;
    constexpr int TOUCH_CHROME = 64; // strip under overlays on the phone

    // how many story rows fit in the panel (leave room for hint + phone chrome)
    int storyVisible(bool touch) {
        int panelH = VIEW_H - 40 - (touch ? TOUCH_CHROME : 0);
        int textH = panelH - 20 - 18; // top pad + hint band
        return std::max(6, textH / STORY_LINE);
    }

    void drawBtn(GameContext &ctx, SDL_FRect rect, const std::string &label) {
        if (!ctx.renderer) {
            return;
        }
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(ctx.renderer, 0x2a, 0x1e, 0x38, 255);
        SDL_RenderFillRect(ctx.renderer, &rect);
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc0, 0x30, 255);
        SDL_RenderRect(ctx.renderer, &rect);
        if (!ctx.font || label.empty()) {
            return;
        }
        ctx.font->setColor(255, 255, 255);
        constexpr int size = 8;
        int tw = ctx.font->width(label, size);
        ctx.font->draw(ctx, label, int(rect.x + (rect.w - float(tw)) / 2), int(rect.y + (rect.h - size) / 2), size);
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
    _kind = OverlayKind::QuitAsk;
}

void Overlay::openNewGameAsk() {
    _kind = OverlayKind::NewGameAsk;
}

void Overlay::openStory(GameContext &ctx) {
    _kind = OverlayKind::Story;
    _scroll = 0;
    _chapter = 0;
    loadStory(ctx);
}

void Overlay::openFeedback() {
    _kind = OverlayKind::Feedback;
    _index = 0;
}

void Overlay::close() {
    _kind = OverlayKind::None;
    _savedFlash = false;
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
    return ctx.touch ? TOUCH_CHROME : 0;
}

SDL_FRect Overlay::touchBtn(const GameContext &ctx, int which) {
    float h = float(TOUCH_CHROME - 8);
    float y = float(VIEW_H - TOUCH_CHROME + 4);
    float gap = 6;
    float w = (float(VIEW_W) - 5 * gap) / 4;
    return SDL_FRect{gap + which * (w + gap), y, w, h};
}

void Overlay::drawTouchChrome(GameContext &ctx) const {
    if (!ctx.touch || !ctx.renderer) {
        return;
    }
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    SDL_FRect strip{0, float(VIEW_H - TOUCH_CHROME), float(VIEW_W), float(TOUCH_CHROME)};
    SDL_SetRenderDrawColor(ctx.renderer, 0x12, 0x0c, 0x18, 255);
    SDL_RenderFillRect(ctx.renderer, &strip);
    auto mark = [&](SDL_FRect rect, auto paint) {
        drawBtn(ctx, rect, {});
        paint(rect);
    };
    auto tri = [&](SDL_FPoint a, SDL_FPoint b, SDL_FPoint c) {
        SDL_Vertex v[3] = {
                {{a.x, a.y}, {1, 0.75f, 0.19f, 1}, {0, 0}},
                {{b.x, b.y}, {1, 0.75f, 0.19f, 1}, {0, 0}},
                {{c.x, c.y}, {1, 0.75f, 0.19f, 1}, {0, 0}},
        };
        SDL_RenderGeometry(ctx.renderer, nullptr, v, 3, nullptr, 0);
    };
    if (_kind == OverlayKind::QuitAsk || _kind == OverlayKind::NewGameAsk) {
        float h = float(TOUCH_CHROME - 8);
        float y = float(VIEW_H - TOUCH_CHROME + 4);
        float w = (float(VIEW_W) - 18) / 2;
        drawBtn(ctx, SDL_FRect{6, y, w, h}, tr("НЕТ"));
        drawBtn(ctx, SDL_FRect{12 + w, y, w, h}, tr("ДА"));
        return;
    }
    // geometry icons (bitmap labels on the strip were invisible on some GPUs)
    mark(touchBtn(ctx, 0), [&](SDL_FRect r) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2, s = std::min(r.w, r.h) * 0.22f;
        tri({cx - s, cy}, {cx + s, cy - s}, {cx + s, cy + s}); // back
        if (ctx.font) {
            ctx.font->setColor(255, 255, 255);
            auto t = tr("НАЗАД");
            ctx.font->draw(ctx, t, int(r.x + (r.w - ctx.font->width(t, 6)) / 2), int(r.y + r.h - 12), 6);
        }
    });
    mark(touchBtn(ctx, 1), [&](SDL_FRect r) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2 - 4, s = std::min(r.w, r.h) * 0.2f;
        tri({cx, cy - s}, {cx - s, cy + s}, {cx + s, cy + s});
        if (ctx.font) {
            ctx.font->setColor(255, 255, 255);
            auto t = tr("ВВЕРХ");
            ctx.font->draw(ctx, t, int(r.x + (r.w - ctx.font->width(t, 6)) / 2), int(r.y + r.h - 12), 6);
        }
    });
    mark(touchBtn(ctx, 2), [&](SDL_FRect r) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2 - 4, s = std::min(r.w, r.h) * 0.2f;
        tri({cx, cy + s}, {cx - s, cy - s}, {cx + s, cy - s});
        if (ctx.font) {
            ctx.font->setColor(255, 255, 255);
            auto t = tr("ВНИЗ");
            ctx.font->draw(ctx, t, int(r.x + (r.w - ctx.font->width(t, 6)) / 2), int(r.y + r.h - 12), 6);
        }
    });
    mark(touchBtn(ctx, 3), [&](SDL_FRect r) {
        // OK = filled diamond (font on the strip is unreliable at the bottom edge)
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2, s = std::min(r.w, r.h) * 0.2f;
        tri({cx, cy - s}, {cx + s, cy}, {cx, cy + s});
        tri({cx, cy - s}, {cx, cy + s}, {cx - s, cy});
    });
}

void Overlay::drawStory(GameContext &ctx) const {
    if (!ctx.font) {
        return;
    }
    int chrome = touchChromeH(ctx);
    SDL_FRect rect{16, 20, float(VIEW_W - 32), float(VIEW_H - 40 - chrome)};
    box(ctx.renderer, rect);
    int visible = storyVisible(ctx.touch);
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
    if (!ctx.touch) {
        auto hint = tr("СТРЕЛКИ - ЛИСТАТЬ   ESC - НАЗАД");
        int hintY = int(rect.y + rect.h) - 14;
        ctx.font->draw(ctx, hint, (VIEW_W - ctx.font->width(hint, 6)) / 2, hintY, 6);
    }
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
            drawPanel(ctx, tr("Колобок"), {tr("Продолжить"), tr("Новая игра")}, true);
            break;
        case OverlayKind::Pause: {
            std::vector<std::string> items{
                    tr("Продолжить"),
                    tr("Сказка"),
                    tr("Обратная связь"),
                    tr("Сохранить"),
                    tr("Новая игра"),
                    tr("Выйти"),
            };
            drawPanel(ctx, tr("Пауза"), items, true);
            if (_savedFlash && ctx.font && ctx.millis - _savedAt < 1500) {
                auto ok = tr("Сохранено");
                int y = VIEW_H - 24 - touchChromeH(ctx);
                ctx.font->draw(ctx, ok, (VIEW_W - ctx.font->width(ok, 8)) / 2, y, 8);
            }
            break;
        }
        case OverlayKind::QuitAsk:
        case OverlayKind::NewGameAsk: {
            if (!ctx.font) {
                break;
            }
            std::string question = _kind == OverlayKind::NewGameAsk ? tr("Начать сначала?") : tr("Выйти из игры?");
            std::string answer = ctx.touch ? std::string{} : tr("ENTER - да   ESC - нет");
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

bool Overlay::key(GameContext &ctx, SDL_Scancode key, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame) {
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
            _kind = OverlayKind::Pause;
            _index = 5;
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
    if (_kind == OverlayKind::Story) {
        if (key == SDL_SCANCODE_ESCAPE) {
            _kind = OverlayKind::Pause;
            _index = 1;
            return true;
        }
        if (key == SDL_SCANCODE_DOWN || key == SDL_SCANCODE_S) {
            _scroll = std::min(_scroll + 1, std::max(0, int(_lines.size()) - storyVisible(ctx.touch)));
            return true;
        }
        if (key == SDL_SCANCODE_UP || key == SDL_SCANCODE_W) {
            _scroll = std::max(0, _scroll - 1);
            return true;
        }
        if (key == SDL_SCANCODE_PAGEDOWN || key == SDL_SCANCODE_RIGHT) {
            _chapter = std::min(_chapter + 1, int(_chapters.size()) - 1);
            _scroll = _chapters[_chapter];
            return true;
        }
        if (key == SDL_SCANCODE_PAGEUP || key == SDL_SCANCODE_LEFT) {
            _chapter = std::max(0, _chapter - 1);
            _scroll = _chapters[_chapter];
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
        count = 2;
    } else if (_kind == OverlayKind::Pause) {
        count = 6;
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
            return true; // must choose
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
        } else {
            set(newGame);
        }
        close();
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
        case 5:
            openQuitAsk();
            break;
        default:
            break;
    }
    return true;
}

bool Overlay::touch(GameContext &ctx, float x, float y, bool *quitGame, bool *doSave, bool *loadSave,
                    bool *newGame) {
    if (_kind == OverlayKind::None || !ctx.touch) {
        return false;
    }
    SDL_FPoint p{x, y};

    if (_kind == OverlayKind::QuitAsk || _kind == OverlayKind::NewGameAsk) {
        float h = float(TOUCH_CHROME - 8);
        float by = float(VIEW_H - TOUCH_CHROME + 4);
        float w = (float(VIEW_W) - 18) / 2;
        SDL_FRect no{6, by, w, h};
        SDL_FRect yes{12 + w, by, w, h};
        if (SDL_PointInRectFloat(&p, &no)) {
            return key(ctx, SDL_SCANCODE_ESCAPE, quitGame, doSave, loadSave, newGame);
        }
        if (SDL_PointInRectFloat(&p, &yes)) {
            return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame);
        }
        return true;
    }

    for (int i = 0; i < 4; ++i) {
        SDL_FRect b = touchBtn(ctx, i);
        if (!SDL_PointInRectFloat(&p, &b)) {
            continue;
        }
        if (i == 0) {
            return key(ctx, SDL_SCANCODE_ESCAPE, quitGame, doSave, loadSave, newGame);
        }
        if (i == 1) {
            return key(ctx, SDL_SCANCODE_UP, quitGame, doSave, loadSave, newGame);
        }
        if (i == 2) {
            return key(ctx, SDL_SCANCODE_DOWN, quitGame, doSave, loadSave, newGame);
        }
        return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame);
    }

    // tap a menu row: select and confirm in one go
    if (_kind == OverlayKind::Boot || _kind == OverlayKind::Pause || _kind == OverlayKind::Feedback) {
        std::vector<std::string> items;
        std::string title;
        if (_kind == OverlayKind::Boot) {
            title = tr("Колобок");
            items = {tr("Продолжить"), tr("Новая игра")};
        } else if (_kind == OverlayKind::Pause) {
            title = tr("Пауза");
            items = {tr("Продолжить"), tr("Сказка"), tr("Обратная связь"), tr("Сохранить"), tr("Новая игра"),
                     tr("Выйти")};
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
                return key(ctx, SDL_SCANCODE_RETURN, quitGame, doSave, loadSave, newGame);
            }
        }
    }
    return true;
}
