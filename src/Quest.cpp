#include "Quest.h"
#include "GameContext.h"
#include "Texture.h"
#include "Font.h"
#include "FileIO.h"
#include "Lang.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>

namespace {
    constexpr int TEXT_SIZE = 8;
    constexpr int LINE_HEIGHT = 10;
    constexpr int SCREEN_WIDTH = 640;
    // an item lying in the world
    constexpr int ITEM_SIZE = 16;
    // how far around the hero things can be reached
    constexpr int REACH_X = 8;
    constexpr int REACH_Y = 6;
    constexpr const char *HERO = "Колобок";

    uint32_t readingMs(const std::vector<std::string> &lines) {
        size_t chars = 0;
        for (auto &l: lines) {
            chars += std::count_if(l.begin(), l.end(), [](char c) { return (c & 0xC0) != 0x80; });
        }
        return std::clamp<uint32_t>(uint32_t(1500 + 55 * chars), 2000, 7000);
    }

    // enter: a dialog, a blinking mark asks for ENTER
    void bubble(GameContext &ctx, const std::string &who, const std::vector<std::string> &lines, SDL_FPoint at,
                bool hero, bool angry, bool enter) {
        int w = who.empty() ? 0 : ctx.font->width(who, TEXT_SIZE);
        for (auto &line: lines) {
            w = std::max(w, ctx.font->width(line, TEXT_SIZE));
        }
        int rows = int(lines.size()) + (who.empty() ? 0 : 1);
        int h = rows * LINE_HEIGHT + 2;
        if (enter) {
            // room for the ENTER arrow after the last word
            w += 8;
        }
        SDL_FRect box{at.x - float(w) / 2 - 6, at.y - float(h) - 14, float(w + 12), float(h + 8)};
        box.x = std::clamp(box.x, 2.0f, float(SCREEN_WIDTH) - box.w - 2.0f);
        box.y = std::max(box.y, 2.0f);
        SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(ctx.renderer, &box);
        // the hero speaks in gold, the others in the red frame of the friends
        if (hero) {
            SDL_SetRenderDrawColor(ctx.renderer, 0xe0, 0xb0, 0x30, 255);
        } else if (angry) {
            SDL_SetRenderDrawColor(ctx.renderer, 0x40, 0xc0, 0x40, 255);
        } else {
            SDL_SetRenderDrawColor(ctx.renderer, 0xd0, 0x20, 0x20, 255);
        }
        SDL_RenderRect(ctx.renderer, &box);
        SDL_FRect inner{box.x + 2, box.y + 2, box.w - 4, box.h - 4};
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xf0, 0xf0, 255);
        SDL_RenderRect(ctx.renderer, &inner);
        float y = box.y + 5;
        if (!who.empty()) {
            ctx.font->draw(ctx, who, int(box.x + box.w / 2 - float(ctx.font->width(who, TEXT_SIZE)) / 2), int(y), TEXT_SIZE);
            y += LINE_HEIGHT + 2;
        }
        for (auto &line: lines) {
            ctx.font->draw(ctx, line, int(box.x) + 6, int(y), TEXT_SIZE);
            y += LINE_HEIGHT;
        }
        if (enter && ctx.millis % 900 < 600) {
            // a small arrow down in the corner
            SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc8, 0x50, 255);
            float ax = box.x + box.w - 9, ay = box.y + box.h - 6;
            for (int i = 0; i < 3; ++i) {
                SDL_RenderLine(ctx.renderer, ax + i, ay + i, ax + 4 - i, ay + i);
            }
        }
    }

    void hint(GameContext &ctx, const std::string &text, int cx, int bottom) {
        constexpr int SIZE = 6;
        int w = ctx.font->width(text, SIZE);
        int x = std::clamp(cx - w / 2, 2, SCREEN_WIDTH - w - 2);
        int y = bottom - SIZE - 4;
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 160);
        SDL_FRect bg{float(x - 2), float(y - 2), float(w + 4), float(SIZE + 4)};
        SDL_RenderFillRect(ctx.renderer, &bg);
        SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
        ctx.font->draw(ctx, text, x, y, SIZE);
    }
}

std::vector<std::string> splitList(std::string_view text, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = std::min(text.find(sep, start), text.size());
        auto part = text.substr(start, end - start);
        while (!part.empty() && part.front() == ' ') {
            part.remove_prefix(1);
        }
        while (!part.empty() && part.back() == ' ') {
            part.remove_suffix(1);
        }
        if (!part.empty()) {
            out.emplace_back(part);
        }
        start = end + 1;
    }
    return out;
}

// ---------------------------------------------------------------- QuestState

void QuestState::loadCatalog(GameContext &ctx) {
    auto json = readJson("assets/hd/items.json");
    if (!json) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No assets/hd/items.json, the bag stays empty");
        return;
    }
    columns = json->value("columns", 8);
    for (const auto &item: (*json)["items"]) {
        ItemInfo info{item["id"].get<std::string>(), item["name"].get<std::string>(), item["cell"].get<int>(),
                      item.value("food", 0)};
        catalog[info.id] = info;
    }
    sheet = std::make_shared<Texture>();
    if (sheet->load(ctx, "assets/hd/items.png")) {
        sheet.reset();
        return;
    }
    sheet->setSmooth();
    cellPx = sheet->getWidth() / columns;
}

void QuestState::countCoins(const std::vector<std::string> &screens) {
    coinsTotal = 0;
    for (const auto &path: screens) {
        auto map = readJson(path);
        if (!map) {
            continue;
        }
        for (const auto &layer: (*map)["layers"]) {
            if (layer.value("name", "") != "Items") {
                continue;
            }
            for (const auto &obj: layer["objects"]) {
                coinsTotal += obj.value("type", "") == "coin" ? 1 : 0;
            }
        }
    }
}

void QuestState::resyncCoinsFound(GameContext &ctx, const std::vector<std::string> &screens) {
    int found = 0;
    for (const auto &path: screens) {
        auto map = readJson(path);
        if (!map) {
            continue;
        }
        for (const auto &layer: (*map)["layers"]) {
            if (layer.value("name", "") != "Items") {
                continue;
            }
            for (const auto &obj: layer["objects"]) {
                if (obj.value("type", "") != "coin") {
                    continue;
                }
                auto key = path + "#" + std::to_string(obj.value("id", 0));
                if (ctx.collected.count(key)) {
                    ++found;
                }
            }
        }
    }
    ctx.coinsFound = std::max({ctx.coinsFound, ctx.coins, found});
}

bool QuestState::allCoinsFound(const GameContext &ctx) const {
    return coinsTotal > 0 && ctx.coinsFound >= coinsTotal;
}

void QuestState::checkWin(GameContext &ctx) {
    // Freeing the Firebird ends the quests; gathering every coin is a separate epilogue.
    if (won || !has("kletka")) {
        return;
    }
    won = true;
    wonAt = ctx.millis ? ctx.millis : 1;
}

void QuestState::loadQuests() {
    auto json = readJson("assets/hd/quests.json");
    if (!json) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No quests.json, nothing to jump to");
        return;
    }
    quests.clear();
    for (const auto &q: (*json)["quests"]) {
        QuestInfo info;
        info.id = q.value("id", "");
        info.name = q.value("name", "");
        info.screen = q.value("screen", "");
        info.pos = SDL_Point{q.value("x", 0), q.value("y", 0)};
        info.give = splitList(q.value("give", ""));
        info.coins = q.value("coins", 0);
        info.requires_ = q.value("requires", "");
        info.sets = splitList(q.value("sets", ""));
        info.done = q.value("done", "");
        quests.push_back(info);
    }
}

int QuestState::questIndex(const std::string &id) const {
    for (size_t i = 0; i < quests.size(); ++i) {
        if (quests[i].id == id) {
            return int(i);
        }
    }
    return -1;
}

QuestState::Status QuestState::status(int index) const {
    const auto &q = quests[index];
    if (!q.done.empty() && check(q.done)) {
        return DONE;
    }
    return check(q.requires_) ? ACTIVE : NOT_STARTED;
}

void QuestState::jump(GameContext &ctx, int index) {
    const auto &q = quests[index];
    flags.clear();
    for (int i = 0; i < index; ++i) {
        flags.insert(quests[i].sets.begin(), quests[i].sets.end());
    }
    bag.clear();
    for (auto &item: q.give) {
        take(item);
    }
    selected = 0;
    dropped.clear();
    messages.clear();
    won = false;
    for (auto it = ctx.collected.begin(); it != ctx.collected.end();) {
        it = it->rfind(ITEM_KEY, 0) == 0 ? ctx.collected.erase(it) : std::next(it);
    }
    ctx.coins = std::max(ctx.coins, q.coins);
    ctx.energy = GameContext::MAX_ENERGY;
    travel = q.screen;
    travelSpawn = q.pos;
    jumped = true;
    menu = false;
    menuIndex = index;
}

bool QuestState::menuKey(GameContext &ctx, SDL_Scancode key) {
    if (!debug || quests.empty()) {
        return false;
    }
    if (key == SDL_SCANCODE_F2) {
        menu = !menu;
        return true;
    }
    if (!menu) {
        return false;
    }
    int n = int(quests.size());
    switch (key) {
        case SDL_SCANCODE_UP:
            menuIndex = (menuIndex + n - 1) % n;
            return true;
        case SDL_SCANCODE_DOWN:
            menuIndex = (menuIndex + 1) % n;
            return true;
        case SDL_SCANCODE_RETURN:
            jump(ctx, menuIndex);
            return true;
        case SDL_SCANCODE_ESCAPE:
            menu = false;
            return true;
        default:
            // the hero stands still while the menu is open
            return true;
    }
}

void QuestState::drawMenu(GameContext &ctx) const {
    if (!menu || !ctx.font) {
        return;
    }
    constexpr int SIZE = 8;
    constexpr int ROW = 11;
    int h = int(quests.size()) * ROW + 36;
    SDL_FRect box{70.0f, float(std::max(2, (VIEW_H - h) / 2)), float(VIEW_W - 140), float(h)};
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ctx.renderer, 0x10, 0x0c, 0x18, 235);
    SDL_RenderFillRect(ctx.renderer, &box);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(ctx.renderer, 0xc8, 0x9b, 0x3c, 0xff);
    SDL_RenderRect(ctx.renderer, &box);
    auto title = tr("КВЕСТЫ (F2): ВВЕРХ, ВНИЗ, ENTER - ПРЫЖОК");
    ctx.font->draw(ctx, title, int(box.x + (box.w - float(ctx.font->width(title, SIZE))) / 2), int(box.y) + 6, SIZE);
    const std::string names[] = {tr("НЕ НАЧАТ"), tr("АКТИВЕН"), tr("ВЫПОЛНЕН")};
    static const SDL_Color colors[] = {{0x70, 0x68, 0x80, 0xff}, {0xe8, 0xc0, 0x30, 0xff}, {0x5c, 0xc8, 0x4a, 0xff}};
    float y = box.y + 24;
    for (int i = 0; i < (int) quests.size(); ++i, y += ROW) {
        if (i == menuIndex) {
            SDL_FRect row{box.x + 4, y - 2, box.w - 8, ROW};
            SDL_SetRenderDrawColor(ctx.renderer, 0x4a, 0x36, 0x20, 0xff);
            SDL_RenderFillRect(ctx.renderer, &row);
        }
        auto s = status(i);
        SDL_FRect mark{box.x + 10, y + 1, 6, 6};
        SDL_SetRenderDrawColor(ctx.renderer, colors[s].r, colors[s].g, colors[s].b, 0xff);
        SDL_RenderFillRect(ctx.renderer, &mark);
        ctx.font->draw(ctx, quests[i].id, int(box.x) + 24, int(y), SIZE);
        ctx.font->draw(ctx, tr(quests[i].name), int(box.x) + 110, int(y), SIZE);
        ctx.font->draw(ctx, names[s], int(box.x + box.w - 10 - float(ctx.font->width(names[s], SIZE))), int(y), SIZE);
    }
}

bool QuestState::carries(const std::string &item) const {
    return std::find(bag.begin(), bag.end(), item) != bag.end();
}

bool QuestState::check(std::string_view condition) const {
    if (condition.find('|') != std::string_view::npos) {
        auto any = splitList(condition, '|');
        return std::any_of(any.begin(), any.end(), [&](const std::string &part) { return check(part); });
    }
    for (auto &term: splitList(condition)) {
        bool negate = term[0] == '!';
        std::string_view name = std::string_view(term).substr(negate ? 1 : 0);
        bool ok = !name.empty() && name[0] == '@' ? carries(std::string(name.substr(1))) : has(std::string(name));
        if (ok == negate) {
            return false;
        }
    }
    return true;
}

std::string QuestState::nameOf(const std::string &item) const {
    auto it = catalog.find(item);
    return it == catalog.end() ? item : tr(it->second.name);
}

bool QuestState::take(const std::string &item) {
    if ((int) bag.size() >= CAPACITY) {
        return false;
    }
    bag.push_back(item);
    selected = int(bag.size()) - 1;
    return true;
}

void QuestState::remove(const std::string &item) {
    auto it = std::find(bag.begin(), bag.end(), item);
    if (it != bag.end()) {
        bag.erase(it);
    }
    selected = std::clamp(selected, 0, std::max(0, int(bag.size()) - 1));
}

void QuestState::say(GameContext &ctx, const std::string &who, const std::string &text, SDL_FPoint at, bool angry) {
    if (text.empty()) {
        return;
    }
    if (messages.empty()) {
        messageStart = ctx.millis;
    }
    auto lines = splitList(tr(text), '|');
    Message m{who, lines, at, readingMs(lines)};
    m.dialog = who != HERO;
    m.angry = angry;
    messages.push_back(m);
}

bool QuestState::dialogOpen() const {
    return std::any_of(messages.begin(), messages.end(), [](const Message &m) { return m.dialog; });
}

void QuestState::advance(GameContext &ctx) {
    if (messages.empty()) {
        return;
    }
    auto &m = messages.front();
    if ((m.page + 1) * PAGE_LINES < (int) m.lines.size()) {
        ++m.page;
    } else {
        messages.erase(messages.begin());
    }
    messageStart = ctx.millis;
}

void QuestState::update(GameContext &ctx) {
    if (messages.empty()) {
        return;
    }
    auto &m = messages.front();
    SDL_FPoint hero{float(ctx.playerRect.x + ctx.playerRect.w / 2), float(ctx.playerRect.y + ctx.playerRect.h / 2)};
    if (!m.dialog) {
        if (ctx.millis - messageStart >= m.ms) {
            messages.erase(messages.begin());
            messageStart = ctx.millis;
        }
        return;
    }
    if (!m.placed) {
        // the hero may have just been moved (a door, the Leshy's circle): measured from where he is now
        m.placed = true;
        m.from = hero;
    } else if (std::fabs(hero.x - m.from.x) > TALK_RANGE || std::fabs(hero.y - m.from.y) > TALK_RANGE) {
        // walked away: whatever anyone was saying is left unheard
        messages.erase(std::remove_if(messages.begin(), messages.end(), [](const Message &x) { return x.dialog; }),
                       messages.end());
        messageStart = ctx.millis;
    }
}

void QuestState::drawIcon(GameContext &ctx, const std::string &item, SDL_FRect dst, Uint8 alpha) const {
    auto it = catalog.find(item);
    if (!sheet || it == catalog.end()) {
        return;
    }
    int cell = it->second.cell;
    SDL_Rect src{(cell % columns) * cellPx, (cell / columns) * cellPx, cellPx, cellPx};
    sheet->setAlpha(alpha);
    sheet->draw(ctx, src, dst);
    sheet->setAlpha(255);
}

void QuestState::drawMessage(GameContext &ctx) const {
    if (messages.empty() || !ctx.font) {
        return;
    }
    const auto &m = messages.front();
    auto first = m.lines.begin() + std::min<long>(long(m.page) * PAGE_LINES, long(m.lines.size()));
    std::vector<std::string> page(first, first + std::min<long>(PAGE_LINES, m.lines.end() - first));
    bubble(ctx, tr(m.who), page, m.at, m.who == HERO, m.angry, m.dialog);
}

void QuestState::drawSlot(GameContext &ctx, int i, const SDL_FRect &slot) const {
    if (i < (int) bag.size()) {
        drawIcon(ctx, bag[i], SDL_FRect{slot.x + 2, slot.y + 2, slot.w - 4, slot.h - 4});
    }
    if (i == selected) {
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc8, 0x50, 0xff);
        SDL_FRect frame{slot.x - 1, slot.y - 1, slot.w + 2, slot.h + 2};
        SDL_RenderRect(ctx.renderer, &frame);
        SDL_FRect frame2{slot.x - 2, slot.y - 2, slot.w + 4, slot.h + 4};
        SDL_RenderRect(ctx.renderer, &frame2);
    }
}

void QuestState::drawFinale(GameContext &ctx) const {
    // wonAt==0: loaded a finished save without replaying the flight — no feast card
    if (!won || !wonAt || !ctx.font) {
        return;
    }
    // the feast card waits while the Firebird flies (Cutscene::FINALE_FEAST_SEC)
    float t = float(int64_t(ctx.millis) - int64_t(wonAt)) / 1000.0f;
    constexpr float FEAST_AT = 5.0f;
    if (t < FEAST_AT) {
        return;
    }
    float fade = t - FEAST_AT;
    auto alpha = Uint8(std::clamp(fade / 1.2f, 0.0f, 1.0f) * 235.0f);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ctx.renderer, 0x1b, 0x10, 0x08, alpha);
    SDL_FRect all{0, 0, float(VIEW_W), float(VIEW_H)};
    SDL_RenderFillRect(ctx.renderer, &all);
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_NONE);
    if (fade < 1.0f) {
        return;
    }
    if (ctx.glow) {
        // the Firebird's light over the feast
        auto &glow = *ctx.glow;
        float r = 90.0f + 8.0f * std::sin(t * 2.0f);
        glow.setColor(255, 170, 60);
        glow.setAlpha(150);
        glow.draw(ctx, SDL_Rect{0, 0, glow.getWidth(), glow.getHeight()},
                  SDL_FRect{VIEW_W / 2.0f - r, 70 - r, 2 * r, 2 * r});
        glow.setColor(255, 255, 255);
        glow.setAlpha(255);
    }
    bool all_coins = allCoinsFound(ctx);
    std::vector<std::pair<std::string, int>> lines = {
            {all_coins ? tr("ПИР НА ВЕСЬ МИР!") : tr("ПОБЕДА!"), 16},
            {"", 8},
            {tr("Кощей рассыпался прахом, Жар-птица на воле,"), 8},
            {tr("Навья ночь отступила от Тридевятого царства."), 8},
            {tr("Дед и Баба накрыли столы для всего честного народа."), 8},
            {"", 8},
            {tr("И я там был, мёд-пиво пил,"), 8},
            {tr("по усам текло, а в рот не попало."), 8},
            {"", 8},
            {lang::format(tr("ЗЛАТО: {} ИЗ {}"), {std::to_string(ctx.coinsFound), std::to_string(coinsTotal)}), 10},
            {lang::format(tr("ГИБЕЛИ: {}"), {std::to_string(deaths)}), 10},
    };
    if (all_coins) {
        lines.emplace_back("", 8);
        lines.emplace_back(tr("Всё злато собрано - сказка может закончиться!"), 8);
    } else {
        lines.emplace_back("", 8);
        lines.emplace_back(tr("Собери всё злато - и пир будет на весь мир!"), 8);
    }
    int y = 60;
    for (auto &[text, size]: lines) {
        ctx.font->draw(ctx, text, (VIEW_W - ctx.font->width(text, size)) / 2, y, size);
        y += size + 6;
    }
    auto hint = ctx.touch ? tr("КОСНИСЬ ЭКРАНА, ЧТОБЫ ПРОДОЛЖИТЬ") : tr("ENTER, ПРОБЕЛ - ПРОДОЛЖИТЬ");
    ctx.font->draw(ctx, hint, (VIEW_W - ctx.font->width(hint, 8)) / 2, VIEW_H - 20, 8);
}

// ---------------------------------------------------------------- QuestLayer

std::error_code QuestLayer::load(GameContext &ctx, std::string_view path) {
    _path = path;
    auto json = readJson(path);
    if (!json) {
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }
    for (const auto &layer: (*json)["layers"]) {
        if (layer.value("type", "") != "objectgroup" || layer.value("name", "") != "Items") {
            continue;
        }
        for (const auto &obj: layer["objects"]) {
            const auto type = obj.value("type", "");
            SDL_Rect rect{int(obj["x"].get<double>()), int(obj["y"].get<double>()),
                          int(obj.value("width", 16.0)), int(obj.value("height", 16.0))};
            std::map<std::string, nlohmann::json> props;
            for (const auto &prop: obj.value("properties", nlohmann::json::array())) {
                props[prop["name"].get<std::string>()] = prop["value"];
            }
            auto str = [&](const char *name) {
                auto it = props.find(name);
                return it == props.end() ? std::string() : it->second.is_string()
                                                           ? it->second.get<std::string>()
                                                           : it->second.dump();
            };
            auto num = [&](const char *name, int fallback) {
                auto it = props.find(name);
                return it == props.end() || !it->second.is_number() ? fallback : it->second.get<int>();
            };
            auto flag = [&](const char *name) {
                auto it = props.find(name);
                return it != props.end() && it->second.is_boolean() && it->second.get<bool>();
            };
            if (type == "item") {
                auto key = QuestState::ITEM_KEY + _path + "#" + std::to_string(obj.value("id", 0));
                _items.push_back(Item{key, str("item"), rect, str("showIf")});
            } else if (type == "use") {
                Use use;
                use.id = obj.value("name", "");
                use.flag = props.count("flag") ? str("flag") : use.id;
                use.rect = rect;
                use.needs = splitList(str("needs"));
                use.keeps = splitList(str("keeps"));
                use.gives = splitList(str("gives"));
                use.coins = num("coins", 0);
                use.requires_ = str("requires");
                use.who = str("who");
                use.say = str("say");
                use.text = str("text");
                use.done = str("done");
                use.after = str("after");
                use.notice = str("notice");
                use.repeat = flag("repeat");
                use.win = flag("win");
                _uses.push_back(std::move(use));
            } else if (type == "prop") {
                Prop prop{str("item"), rect, flag("solid"), str("showIf")};
                prop.alpha = props.count("alpha") ? props["alpha"].get<float>() : 1.0f;
                _props.push_back(prop);
            } else if (type == "qdoor") {
                _doors.push_back(Door{rect, str("target"), SDL_Point{num("spawnX", 0), num("spawnY", 0)},
                                      str("requires"), str("who"), str("locked")});
            } else if (type == "loop") {
                _loops.push_back(Loop{str("edge") != "left", str("unless"), str("target"),
                                      SDL_Point{num("spawnX", 0), num("spawnY", 0)}, str("who"), str("text")});
            }
        }
    }
    return {};
}

SDL_Rect QuestLayer::reach(const GameContext &ctx) const {
    const auto &p = ctx.playerRect;
    return SDL_Rect{p.x - REACH_X, p.y - REACH_Y, p.w + 2 * REACH_X, p.h + 2 * REACH_Y};
}

const QuestLayer::Use *QuestLayer::useAt(const GameContext &ctx, bool &ready, bool *complete) const {
    if (complete) {
        *complete = false;
    }
    auto r = reach(ctx);
    const auto &q = ctx.quest;
    const Use *open = nullptr, *locked = nullptr, *done = nullptr;
    for (const auto &use: _uses) {
        if (!SDL_HasRectIntersection(&use.rect, &r)) {
            continue;
        }
        bool finished = !use.repeat && q.has(use.flag);
        if (finished) {
            done = &use;
        } else if (q.check(use.requires_)) {
            // of two ways to the same end the one the bag already has everything for wins
            bool all = std::all_of(use.needs.begin(), use.needs.end(), [&](const std::string &n) {
                return q.carries(n) || q.has(use.id + ":" + n);
            }) && std::all_of(use.keeps.begin(), use.keeps.end(), [&](const std::string &k) { return q.carries(k); });
            if (all && ctx.coins >= use.coins) {
                ready = true;
                if (complete) {
                    *complete = true;
                }
                return &use;
            }
            if (!open) {
                open = &use;
            }
        } else if (!locked) {
            locked = &use;
        }
    }
    ready = open != nullptr;
    return open ? open : locked ? locked : done;
}

const QuestLayer::Door *QuestLayer::doorAt(const GameContext &ctx) const {
    for (const auto &door: _doors) {
        if (SDL_HasRectIntersection(&door.rect, &ctx.playerRect)) {
            return &door;
        }
    }
    return nullptr;
}

void QuestLayer::putDown(GameContext &ctx, const std::string &item) {
    const auto &p = ctx.playerRect;
    ctx.quest.dropped[_path].push_back(QuestState::Dropped{item, SDL_Point{p.x + p.w / 2, p.y + p.h}});
}

bool QuestLayer::tryUse(GameContext &ctx, const Use &use) {
    auto &q = ctx.quest;
    SDL_FPoint at{float(use.rect.x + use.rect.w / 2), float(use.rect.y)};
    SDL_FPoint hero{float(ctx.playerRect.x + ctx.playerRect.w / 2), float(ctx.playerRect.y)};
    std::vector<std::string> missing, given;
    for (const auto &need: use.needs) {
        auto mark = use.id + ":" + need;
        if (q.has(mark)) {
            continue;
        }
        if (q.carries(need)) {
            q.remove(need);
            q.flags.insert(mark);
            given.push_back(need);
        } else {
            missing.push_back(need);
        }
    }
    for (const auto &keep: use.keeps) {
        if (!q.carries(keep)) {
            missing.push_back(keep);
        }
    }
    bool rich = ctx.coins >= use.coins;
    if (!missing.empty() || !rich) {
        if (!given.empty()) {
            std::string list;
            for (auto &m: missing) {
                list += (list.empty() ? "" : ", ") + q.nameOf(m);
            }
            if (!rich) {
                list += (list.empty() ? "" : ", ") + lang::format(tr("злато: {}"), {std::to_string(use.coins)});
            }
            q.say(ctx, use.who, lang::format(tr("Спасибо, {} - кстати!|Ещё бы: {}."), {q.nameOf(given.front()), list}),
                  at);
        } else {
            q.say(ctx, use.who, use.text, at);
        }
        return !given.empty();
    }
    ctx.coins -= use.coins;
    for (const auto &need: use.needs) {
        q.flags.erase(use.id + ":" + need);
    }
    if (!use.say.empty()) {
        q.say(ctx, HERO, use.say, hero);
    }
    q.flags.insert(use.flag);
    for (const auto &give: use.gives) {
        if (!q.take(give)) {
            putDown(ctx, give);
        }
    }
    q.say(ctx, use.who, use.done, at);
    if (use.win) {
        q.won = true;
        q.wonAt = ctx.millis ? ctx.millis : 1;
    }
    return true;
}

bool QuestLayer::useOrSay(GameContext &ctx, const Use &use, bool ready) {
    auto &q = ctx.quest;
    q.messages.clear();
    SDL_FPoint at{float(use.rect.x + use.rect.w / 2), float(use.rect.y)};
    if (ready) {
        tryUse(ctx, use);
    } else if (!use.repeat && q.has(use.flag)) {
        q.say(ctx, use.who, use.after, at);
    } else {
        q.say(ctx, use.who, use.text, at);
    }
    return !q.messages.empty();
}

bool QuestLayer::useComplete(GameContext &ctx) {
    bool ready = false, complete = false;
    auto use = useAt(ctx, ready, &complete);
    return use && complete && useOrSay(ctx, *use, true);
}

bool QuestLayer::talkUse(GameContext &ctx, const std::string &name) {
    auto r = reach(ctx);
    const auto &q = ctx.quest;
    for (const auto &use: _uses) {
        if (use.who != name || !SDL_HasRectIntersection(&use.rect, &r)) {
            continue;
        }
        bool finished = !use.repeat && q.has(use.flag);
        if (useOrSay(ctx, use, !finished && q.check(use.requires_))) {
            return true;
        }
    }
    return false;
}

bool QuestLayer::interact(GameContext &ctx, bool putDownToo) {
    auto &q = ctx.quest;
    q.messages.clear();
    auto door = doorAt(ctx);
    if (door && q.check(door->requires_)) {
        q.travel = door->target;
        q.travelSpawn = door->spawn;
        return true;
    }
    bool ready = false;
    auto use = useAt(ctx, ready);
    if (door && !ready) {
        q.say(ctx, door->who, door->locked, SDL_FPoint{float(door->rect.x + door->rect.w / 2), float(door->rect.y)});
        return true;
    }
    if (use && useOrSay(ctx, *use, ready)) {
        return true;
    }
    if (pickUp(ctx)) {
        return true;
    }

    SDL_FPoint hero{float(ctx.playerRect.x + ctx.playerRect.w / 2), float(ctx.playerRect.y)};
    if (q.bag.empty()) {
        return false;
    }
    const auto &chosen = q.bag[q.selected];
    auto info = q.catalog.find(chosen);
    if (info != q.catalog.end() && info->second.food > 0 && ctx.energy < GameContext::MAX_ENERGY) {
        ctx.energy = std::min(GameContext::MAX_ENERGY, ctx.energy + info->second.food);
        ctx.healedAt = ctx.millis;
        q.say(ctx, HERO, lang::format(tr("Ам! {} - сил прибавилось!"), {q.nameOf(chosen)}), hero);
        q.remove(chosen);
        return true;
    }
    if (!putDownToo) {
        return false;
    }
    q.say(ctx, HERO, lang::format(tr("Положил: {}."), {q.nameOf(chosen)}), hero);
    putDown(ctx, chosen);
    q.remove(chosen);
    return true;
}

bool QuestLayer::pickUp(GameContext &ctx) {
    auto &q = ctx.quest;
    SDL_FPoint hero{float(ctx.playerRect.x + ctx.playerRect.w / 2), float(ctx.playerRect.y)};
    auto r = reach(ctx);
    auto pick = [&](const std::string &item) {
        if ((int) q.bag.size() >= QuestState::CAPACITY) {
            // a full bag: the chosen thing is put down in place of the new one
            auto old = q.bag[q.selected];
            q.bag.erase(q.bag.begin() + q.selected);
            putDown(ctx, old);
        }
        q.take(item);
        q.messages.clear();
        q.say(ctx, HERO, lang::format(tr("Взял: {}."), {q.nameOf(item)}), hero);
    };
    for (const auto &item: _items) {
        if (ctx.collected.count(item.key) || !q.check(item.showIf) || !SDL_HasRectIntersection(&item.rect, &r)) {
            continue;
        }
        ctx.collected.insert(item.key);
        pick(item.item);
        return true;
    }
    auto &dropped = q.dropped[_path];
    for (size_t i = 0; i < dropped.size(); ++i) {
        SDL_Rect rect{dropped[i].pos.x - ITEM_SIZE / 2, dropped[i].pos.y - ITEM_SIZE, ITEM_SIZE, ITEM_SIZE};
        if (!SDL_HasRectIntersection(&rect, &r)) {
            continue;
        }
        auto item = dropped[i].item;
        dropped.erase(dropped.begin() + long(i));
        pick(item);
        return true;
    }
    return false;
}

bool QuestLayer::loopAt(GameContext &ctx, bool right) {
    for (const auto &loop: _loops) {
        if (loop.right != right || ctx.quest.check(loop.unless)) {
            continue;
        }
        ctx.quest.travel = loop.target;
        ctx.quest.travelSpawn = loop.spawn;
        ctx.quest.messages.clear();
        ctx.quest.say(ctx, loop.who, loop.text, SDL_FPoint{float(loop.spawn.x + 12), float(loop.spawn.y)});
        return true;
    }
    return false;
}

void QuestLayer::update(GameContext &ctx) {
    ctx.quest.update(ctx);
}

std::list<GameObjectAttributes> QuestLayer::collision(GameContext &ctx, SDL_Rect rect) {
    std::list<GameObjectAttributes> out;
    for (const auto &prop: _props) {
        if (prop.solid && ctx.quest.check(prop.showIf) && SDL_HasRectIntersection(&prop.rect, &rect)) {
            out.emplace_back();
        }
    }
    return out;
}

void QuestLayer::draw(GameContext &ctx) {
    auto &q = ctx.quest;
    for (const auto &prop: _props) {
        if (q.check(prop.showIf)) {
            q.drawIcon(ctx, prop.item, SDL_FRect{float(prop.rect.x), float(prop.rect.y), float(prop.rect.w),
                                                 float(prop.rect.h)}, Uint8(255 * prop.alpha));
        }
    }
    auto glint = [&](const SDL_Rect &rect, int seed) {
        // now and then a glint shows that the thing can be taken
        uint32_t ms = (ctx.millis + uint32_t(seed) * 977u) % 2600u;
        if (ctx.fx && ms < 400) {
            ctx.fx->draw(ctx, ctx.fxRect(FX_SPARKLE, int(ms / 50)),
                         SDL_FRect{float(rect.x + rect.w / 2 - 2), float(rect.y - 4), 12.0f, 12.0f});
        }
    };
    for (const auto &item: _items) {
        if (!ctx.collected.count(item.key) && q.check(item.showIf)) {
            q.drawIcon(ctx, item.item, SDL_FRect{float(item.rect.x + item.rect.w / 2 - ITEM_SIZE / 2),
                                                 float(item.rect.y + item.rect.h - ITEM_SIZE), ITEM_SIZE, ITEM_SIZE});
            glint(item.rect, item.rect.x);
        }
    }
    auto it = q.dropped.find(_path);
    if (it != q.dropped.end()) {
        for (const auto &d: it->second) {
            SDL_Rect rect{d.pos.x - ITEM_SIZE / 2, d.pos.y - ITEM_SIZE, ITEM_SIZE, ITEM_SIZE};
            q.drawIcon(ctx, d.item, SDL_FRect{float(rect.x), float(rect.y), ITEM_SIZE, ITEM_SIZE});
        }
    }
    if (!ctx.font || q.dialogOpen()) {
        return;
    }
    for (const auto &use: _uses) {
        if (use.notice.empty() || !q.check(use.notice)) {
            continue;
        }
        int bob = int(std::lround(std::sin(float(ctx.millis) * 0.006f) * 2.0f));
        SDL_FRect box{float(use.rect.x + use.rect.w / 2 - 6), float(use.rect.y + 2 + bob), 13.0f, 13.0f};
        SDL_SetRenderDrawColor(ctx.renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(ctx.renderer, &box);
        SDL_SetRenderDrawColor(ctx.renderer, 0xf0, 0xc0, 0x30, 255);
        SDL_RenderRect(ctx.renderer, &box);
        ctx.font->draw(ctx, "!", int(box.x) + 2, int(box.y) + 2, 9);
    }
}

void QuestLayer::drawOverlay(GameContext &ctx) {
    auto &q = ctx.quest;
    if (!ctx.font) {
        return;
    }
    if (q.messages.empty()) {
        // what ENTER would do here
        // over the hero's head: the speech bubbles of the people stay above theirs
        auto r = reach(ctx);
        int cx = ctx.playerRect.x + ctx.playerRect.w / 2, top = ctx.playerRect.y - 2;
        bool ready = false;
        if (ctx.dropHoldTicks > 0) {
            hint(ctx, tr("ДЕРЖИ - ПОЛОЖИТЬ"), cx, top);
        } else if (auto door = doorAt(ctx)) {
            hint(ctx, "ENTER", door->rect.x + door->rect.w / 2, door->rect.y);
        } else if (auto use = useAt(ctx, ready); use && !q.has(use->flag)) {
            hint(ctx, "ENTER", cx, top);
        } else {
            for (const auto &item: _items) {
                if (!ctx.collected.count(item.key) && q.check(item.showIf) && SDL_HasRectIntersection(&item.rect, &r)) {
                    hint(ctx, "ENTER: " + q.nameOf(item.item), cx, top);
                    break;
                }
            }
        }
    }
    q.drawMessage(ctx);
}
