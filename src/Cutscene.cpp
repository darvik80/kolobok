#include "Cutscene.h"
#include "Player.h"
#include "Font.h"
#include "Lang.h"
#include "FileIO.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr int TITLE_LOOP_MS = 22000;

    struct TitleBeat {
        uint32_t until;
        int dir;          // -1 left, 0 idle, 1 right, 2 jump
        const char *who;
        const char *line;
        float speakX;
    };

    // scripted stroll across the dedicated title screen
    const TitleBeat BEATS[] = {
            {2000, 1, "Колобок", "Качусь в сказку!", 80},
            {4000, 0, "Дед", "Катись, Колобок! Впереди|Тридевятое царство!", 56},
            {5500, 1, nullptr, nullptr, 0},
            {7500, 0, "Баба", "Пирожков напеку -|только катись с умом!", 112},
            {9000, 1, nullptr, nullptr, 0},
            {11000, 0, "Служивый", "Каша из топора ждёт.|Здравия желаю!", 176},
            {12500, 1, nullptr, nullptr, 0},
            {14500, 0, "Леший", "Без клубочка в лесу|по кругу ходить будешь!", 408},
            {16000, 1, nullptr, nullptr, 0},
            {18000, 0, "Жар-птица", "Свободы жду, Колобок!|Кощей в тронном зале.", 464},
            {19500, 2, nullptr, nullptr, 0},
            {22000, 0, "Колобок", "Жар-птицу вызволю!", 300},
    };
}

float Cutscene::rnd(float lo, float hi) {
    _seed ^= _seed << 13;
    _seed ^= _seed >> 17;
    _seed ^= _seed << 5;
    return lo + (_seed % 10000) / 10000.0f * (hi - lo);
}

void Cutscene::boom(float x, float y, int n) {
    static const SDL_Color COLORS[] = {
            {255, 80, 40, 255}, {255, 200, 40, 255}, {255, 255, 120, 255},
            {120, 200, 255, 255}, {255, 100, 200, 255}, {80, 255, 120, 255},
    };
    for (int i = 0; i < n; ++i) {
        float a = rnd(0, 6.28318f);
        float sp = rnd(0.8f, 3.2f);
        Spark s;
        s.x = x;
        s.y = y;
        s.vx = std::cos(a) * sp;
        s.vy = std::sin(a) * sp - rnd(0.5f, 1.5f);
        s.color = COLORS[int(rnd(0, 5.99f))];
        s.size = rnd(2.5f, 5.5f);
        s.maxLife = s.life = int(rnd(30, 70));
        _sparks.push_back(s);
    }
}

void Cutscene::updateSparks() {
    for (auto &s: _sparks) {
        s.x += s.vx;
        s.y += s.vy;
        s.vy += 0.06f;
        s.vx *= 0.98f;
        --s.life;
    }
    _sparks.erase(std::remove_if(_sparks.begin(), _sparks.end(),
                                 [](const Spark &s) { return s.life <= 0; }),
                  _sparks.end());
}

void Cutscene::drawSparks(GameContext &ctx) const {
    if (!ctx.renderer) {
        return;
    }
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    for (auto &s: _sparks) {
        float k = float(s.life) / float(s.maxLife);
        SDL_SetRenderDrawColor(ctx.renderer, s.color.r, s.color.g, s.color.b, Uint8(k * 255));
        SDL_FRect r{s.x - s.size / 2, s.y - s.size / 2, s.size, s.size};
        SDL_RenderFillRect(ctx.renderer, &r);
    }
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
}

void Cutscene::drawBird(GameContext &ctx) const {
    if (!ctx.renderer) {
        return;
    }
    // soft aura only — no campfire sprite hitching a ride under her
    if (ctx.glow) {
        auto &g = *ctx.glow;
        float r = 28.0f + 4.0f * std::sin(float(ctx.millis) * 0.01f);
        g.setColor(255, 170, 60);
        g.setAlpha(140);
        g.draw(ctx, SDL_Rect{0, 0, g.getWidth(), g.getHeight()},
               SDL_FRect{_birdX - r, _birdY - r, 2 * r, 2 * r});
        g.setColor(255, 255, 255);
        g.setAlpha(255);
    }
    if (_people && _birdRow >= 0 && _birdCw > 0 && _birdCh > 0) {
        int frame = (ctx.millis / 110) % 4;
        SDL_Rect src{frame * _birdCw, _birdRow * _birdCh, _birdCw, _birdCh};
        // same aspect as Npc cells (64×48 world)
        float w = 64.0f, h = 48.0f;
        SDL_FRect dst{_birdX - w / 2, _birdY - h / 2, w, h};
        if (_birdFacing < 0) {
            _people->draw(ctx, src, dst, SDL_FLIP_HORIZONTAL);
        } else {
            _people->draw(ctx, src, dst);
        }
    }
}

void Cutscene::ensureTitleLogo(GameContext &ctx) {
    if (_titleLogo || !ctx.renderer) {
        return;
    }
    _titleLogo = std::make_shared<Texture>();
    if (_titleLogo->load(ctx, "assets/hd/title_logo.png")) {
        _titleLogo.reset();
        return;
    }
    _titleLogo->setSmooth();
}

void Cutscene::drawTitleBanner(GameContext &ctx) const {
    int bob = int(std::lround(std::sin(float(ctx.millis) * 0.004f) * 2.0f));
    if (_titleLogo) {
        // painted logo — keeps the fairy-tale look of the backdrop
        float tw = 360.0f;
        float th = tw * float(_titleLogo->getHeight()) / float(_titleLogo->getWidth());
        SDL_FRect dst{(VIEW_W - tw) / 2.0f, float(VIEW_H) * 0.28f - th / 2.0f + float(bob), tw, th};
        _titleLogo->draw(ctx, SDL_Rect{0, 0, _titleLogo->getWidth(), _titleLogo->getHeight()}, dst);
    } else if (ctx.font) {
        auto title = tr("КОЛОБОК");
        constexpr int titleSize = 16;
        int tw = ctx.font->width(title, titleSize);
        ctx.font->draw(ctx, title, (VIEW_W - tw) / 2, VIEW_H / 2 - 20 + bob, titleSize);
    }
    if (ctx.font && (ctx.millis / 400) % 2 == 0) {
        auto hint = ctx.touch ? tr("НАЖМИ, ЧТОБЫ НАЧАТЬ") : tr("ENTER - НАЧАТЬ");
        ctx.font->draw(ctx, hint, (VIEW_W - ctx.font->width(hint, 10)) / 2, VIEW_H - 28, 10);
    }
}

bool Cutscene::feastReady(const GameContext &ctx) const {
    if (_kind != CutsceneKind::Finale) {
        return true; // no cutscene: show feast as soon as won
    }
    return float(ctx.millis - _start) / 1000.0f >= FINALE_FEAST_SEC;
}

void Cutscene::startTitle(GameContext &ctx, Player &player) {
    _kind = CutsceneKind::Title;
    _start = ctx.millis;
    _titlePhase = 0;
    _phaseAt = ctx.millis;
    _titleDir = 1;
    _sparks.clear();
    ensureTitleLogo(ctx);
    player.placeAt(40, 180);
    ctx.quest.messages.clear();
}

void Cutscene::startFinale(GameContext &ctx) {
    _kind = CutsceneKind::Finale;
    _start = ctx.millis ? ctx.millis : 1;
    // leave the cage at ~450,160 and soar across the hall
    _birdX = 452;
    _birdY = 160;
    _birdFacing = 1;
    ctx.quest.wonAt = _start;
    _sparks.clear();
    if (!_people) {
        _people = std::make_shared<Texture>();
        if (_people->load(ctx, "assets/hd/people.png")) {
            _people.reset();
        } else {
            _people->setSmooth();
            _birdCw = _people->getWidth() / 16;
            _birdCh = int(std::lround(float(_birdCw) * 48.0f / 64.0f));
            // firebird row scanned from hall_throne objects
            if (auto json = readJson("assets/hd/hall_throne.json")) {
                for (const auto &layer: (*json)["layers"]) {
                    if (layer.value("name", "") != "Items") {
                        continue;
                    }
                    for (const auto &obj: layer.value("objects", nlohmann::json::array())) {
                        if (obj.value("type", "") != "npc") {
                            continue;
                        }
                        auto name = obj.value("name", "");
                        int row = -1;
                        for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                            if (prop.value("name", "") == "row") {
                                row = prop["value"].get<int>();
                            }
                        }
                        if (name == "Жар-птица") {
                            _birdRow = row;
                        }
                    }
                }
            }
            if (_birdRow < 0) {
                _birdRow = 5; // people.png: Firebird row from hall_throne
            }
        }
    }
    // celebrate the release around the hall — not under the bird
    boom(220, 70, 18);
    boom(380, 40, 22);
    boom(560, 90, 18);
}

void Cutscene::stop() {
    _kind = CutsceneKind::None;
    _sparks.clear();
}

bool Cutscene::trySkipTitle(GameContext &ctx, Player &player, int spawnX, int spawnY) {
    if (_kind != CutsceneKind::Title) {
        return false;
    }
    stop();
    ctx.control = Control{};
    ctx.quest.messages.clear();
    player.placeAt(spawnX, spawnY);
    return true;
}

bool Cutscene::trySkipFinale(GameContext &ctx) {
    if (_kind != CutsceneKind::Finale || !feastReady(ctx)) {
        return false;
    }
    stop();
    ctx.quest.wonAt = 0;
    ctx.quest.messages.clear();
    ctx.control = Control{};
    ctx.dropHoldTicks = 0;
    return true;
}

void Cutscene::driveTitle(GameContext &ctx, Player &player) {
    uint32_t elapsed = (ctx.millis - _start) % TITLE_LOOP_MS;
    ctx.control = Control{};
    int beat = 0;
    uint32_t prev = 0;
    for (int i = 0; i < int(sizeof(BEATS) / sizeof(BEATS[0])); ++i) {
        if (elapsed < BEATS[i].until) {
            beat = i;
            break;
        }
        prev = BEATS[i].until;
    }
    const auto &b = BEATS[beat];
    // hysteresis: flip only past the guests, then keep going until the other side
    // (old x>580 / x<24 fight made him jitter between Sadko and Yaga)
    if (player.getX() > 600) {
        _titleDir = -1;
    } else if (player.getX() < 48) {
        _titleDir = 1;
    }
    if (b.dir == 1 || b.dir == -1) {
        if (_titleDir > 0) {
            ctx.control.moveRight = true;
        } else {
            ctx.control.moveLeft = true;
        }
    } else if (b.dir == 2) {
        ctx.control.jump = true;
    }
    if (b.who && _titlePhase != beat + 1 && elapsed >= prev + 80) {
        _titlePhase = beat + 1;
        float x = b.speakX > 0 ? b.speakX : float(player.centerX());
        ctx.quest.say(ctx, b.who, b.line, {x, 170.0f});
    }
}

void Cutscene::update(GameContext &ctx, Player &player) {
    if (_kind == CutsceneKind::Title) {
        driveTitle(ctx, player);
        return;
    }
    if (_kind != CutsceneKind::Finale) {
        return;
    }
    float t = float(int64_t(ctx.millis) - int64_t(_start)) / 1000.0f;
    if (t < 0) {
        t = 0;
    }
    // fly up and to the right; fireworks elsewhere in the hall, not stuck to the bird
    if (t < 4.5f) {
        _birdX = 452.0f + t * 40.0f;
        _birdY = 160.0f - t * 22.0f - 8.0f * std::sin(t * 2.5f);
        _birdFacing = 1;
        if (int(t * 2) != int((t - 0.016f) * 2)) {
            boom(rnd(60, 580), rnd(30, 170), 26);
        }
    } else {
        _birdX = 452.0f + 4.5f * 40.0f + (t - 4.5f) * 80.0f;
        _birdY = 160.0f - 4.5f * 22.0f - (t - 4.5f) * 30.0f;
        if (int(t * 3) != int((t - 0.016f) * 3)) {
            boom(rnd(80, 560), rnd(20, 150), 32);
        }
    }
    updateSparks();
}

void Cutscene::draw(GameContext &ctx) const {
    if (_kind == CutsceneKind::Title) {
        drawTitleBanner(ctx);
        return;
    }
    if (_kind != CutsceneKind::Finale) {
        return;
    }
    float t = float(int64_t(ctx.millis) - int64_t(_start)) / 1000.0f;
    if (t < 0) {
        t = 0;
    }
    // always paint the bird during the flight; sparks ride along
    drawBird(ctx);
    drawSparks(ctx);
    (void) t;
}
