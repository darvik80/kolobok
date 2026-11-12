#pragma once

#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "GameObject.h"

struct GameContext;
class Texture;

// What Kolobok can carry (assets/hd/items.json, icons in items.png)
struct ItemInfo {
    std::string id;
    std::string name;
    int cell{0};
    // strength it gives back when eaten, 0: not food
    int food{0};
};

// One quest of the story (assets/hd/quests.json, tools/quests.py), for the debug jump
struct QuestInfo {
    std::string id;
    std::string name;
    std::string screen;
    SDL_Point pos{0, 0};
    // brought from the quests before it
    std::vector<std::string> give;
    int coins{0};
    std::string requires_;
    std::vector<std::string> sets;
    std::string done;
};

// The story so far: flags, the bag, things left lying about, what someone just said.
// Lives in GameContext and survives screen changes and deaths.
struct QuestState {
    static constexpr int CAPACITY = 6;
    // ctx.collected keys of the quest items, they come back when jumping to a quest
    static constexpr const char *ITEM_KEY = "item:";

    enum Status { NOT_STARTED, ACTIVE, DONE };

    struct Dropped {
        std::string item;
        SDL_Point pos;      // bottom middle, world pixels
    };

    // lines of a speech bubble at once, ENTER shows the next ones
    static constexpr int PAGE_LINES = 4;
    // a dialog closes when the hero walks this far from where it opened
    static constexpr int TALK_RANGE = 40;

    struct Message {
        std::string who;
        std::vector<std::string> lines;
        SDL_FPoint at;      // the speaker's head, world pixels
        uint32_t ms;        // how long the hero's own words stay
        // someone speaks to the hero: stays until ENTER or until he walks away
        bool dialog{false};
        bool angry{false};
        int page{0};
        bool placed{false};
        SDL_FPoint from{};  // the hero when it opened
    };

    std::set<std::string> flags;
    std::vector<std::string> bag;
    int selected{0};
    std::map<std::string, ItemInfo> catalog;
    std::shared_ptr<Texture> sheet;
    int cellPx{96};
    int columns{8};
    // screen path -> what was put down there
    std::map<std::string, std::vector<Dropped>> dropped;
    std::vector<Message> messages;
    uint32_t messageStart{0};
    int deaths{0};
    int coinsTotal{0};
    bool won{false};
    uint32_t wonAt{0};
    // a quest door or a looping edge asks ScreenManager to move the hero
    std::string travel;
    SDL_Point travelSpawn{0, 0};
    // a debug jump: the hero is moved even when dead or after the finale
    bool jumped{false};

    std::vector<QuestInfo> quests;
    // F2 lists the quests to jump to: always in a debug build, with --debug in a release one
    bool debug{false};
    bool menu{false};
    int menuIndex{0};

    void loadCatalog(GameContext &ctx);

    // assets/hd/quests.json only, no renderer needed
    void loadQuests();

    [[nodiscard]] int questIndex(const std::string &id) const;

    [[nodiscard]] Status status(int index) const;

    // as if every quest before it was done: their flags, the things it needs, the hero at its start
    void jump(GameContext &ctx, int index);

    // F2, arrows and ENTER while the menu is open; true when the key was taken
    bool menuKey(GameContext &ctx, SDL_Scancode key);

    void drawMenu(GameContext &ctx) const;

    // all the coins of the world, for the score of the finale
    void countCoins(const std::vector<std::string> &screens);

    // rebuild coinsFound from collected keys (fixes old saves / spent gold)
    void resyncCoinsFound(GameContext &ctx, const std::vector<std::string> &screens);

    // Firebird free (kletka) → start the feast; gold is optional for the full feast title
    void checkWin(GameContext &ctx);

    [[nodiscard]] bool allCoinsFound(const GameContext &ctx) const;

    [[nodiscard]] bool has(const std::string &flag) const { return flags.count(flag) > 0; }

    [[nodiscard]] bool carries(const std::string &item) const;

    // "a,!b,@item": every flag set, b not set, item in the bag; "a|b": either; empty is true
    [[nodiscard]] bool check(std::string_view condition) const;

    [[nodiscard]] std::string nameOf(const std::string &item) const;

    bool take(const std::string &item);

    void remove(const std::string &item);

    // the hero's words go by themselves, anyone else's wait for ENTER; angry: an enemy's green frame
    void say(GameContext &ctx, const std::string &who, const std::string &text, SDL_FPoint at, bool angry = false);

    [[nodiscard]] bool dialogOpen() const;

    // ENTER while someone speaks: the next page, the next message, or closed
    void advance(GameContext &ctx);

    void update(GameContext &ctx);

    void drawIcon(GameContext &ctx, const std::string &item, SDL_FRect dst, Uint8 alpha = 255) const;

    void drawMessage(GameContext &ctx) const;

    // the bag slot i in the HUD
    void drawSlot(GameContext &ctx, int i, const SDL_FRect &slot) const;

    // the feast over the whole screen once the Firebird is free
    void drawFinale(GameContext &ctx) const;
};

// Splits "a,b,c" (or with another separator)
std::vector<std::string> splitList(std::string_view text, char sep = ',');

// The quest things of one screen, from the "Items" layer of its map: items lying about, places where
// something is given, used, crafted or said, props that show up or vanish by the story, doors that open
// by it and screen edges that lead the hero in circles.
class QuestLayer : public GameObject {
public:
    struct Item {
        std::string key;
        std::string item;
        SDL_Rect rect;
        std::string showIf;
    };

    struct Use {
        std::string id;
        std::string flag;
        SDL_Rect rect;
        std::vector<std::string> needs;
        std::vector<std::string> keeps;
        std::vector<std::string> gives;
        int coins{0};
        std::string requires_;
        std::string who;
        std::string say;
        std::string text;
        std::string done;
        std::string after;
        // while it holds, a bobbing "!" over the place calls the hero from afar: a sign to read
        std::string notice;
        bool repeat{false};
        bool win{false};
    };

    struct Prop {
        std::string item;
        SDL_Rect rect;
        bool solid{false};
        std::string showIf;
        float alpha{1.0f};
    };

    struct Door {
        SDL_Rect rect;
        std::string target;
        SDL_Point spawn;
        std::string requires_;
        std::string who;
        std::string locked;
    };

    struct Loop {
        bool right{true};
        std::string unless;
        std::string target;
        SDL_Point spawn;
        std::string who;
        std::string text;
    };

private:
    std::string _path;
    std::vector<Item> _items;
    std::vector<Use> _uses;
    std::vector<Prop> _props;
    std::vector<Door> _doors;
    std::vector<Loop> _loops;

    [[nodiscard]] SDL_Rect reach(const GameContext &ctx) const;

    // ready: its conditions hold; complete: the bag also has everything it needs
    [[nodiscard]] const Use *useAt(const GameContext &ctx, bool &ready, bool *complete = nullptr) const;

    // what a use place says or does on ENTER; true when something was said or given
    bool useOrSay(GameContext &ctx, const Use &use, bool ready);

    [[nodiscard]] const Door *doorAt(const GameContext &ctx) const;

    bool tryUse(GameContext &ctx, const Use &use);

    void putDown(GameContext &ctx, const std::string &item);

public:
    int order() override { return 1; }

    std::error_code load(GameContext &ctx, std::string_view path) override;

    void update(GameContext &ctx) override;

    std::list<GameObjectAttributes> collision(GameContext &ctx, SDL_Rect rect) override;

    void draw(GameContext &ctx) override;

    void drawOverlay(GameContext &ctx) override;

    // ENTER, first of all: a place where the bag has everything that is needed
    bool useComplete(GameContext &ctx);

    // a thing lying within reach is taken: it is closer than anyone to talk to
    bool pickUp(GameContext &ctx);

    // ENTER at someone: what the place of his story (a use with who == name) says, if there is one
    bool talkUse(GameContext &ctx, const std::string &name);

    // ENTER: a door, then giving or using, then picking up, then eating; putting down only if putDownToo
    // (a held ENTER, not a tap); true when it did something
    bool interact(GameContext &ctx, bool putDownToo = true);

    // a screen edge that brings the hero back instead (the Leshy's circles); fills ctx.quest.travel
    bool loopAt(GameContext &ctx, bool right);
};
