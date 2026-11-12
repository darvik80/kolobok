#pragma once

#include "Font.h"
#include "GameContext.h"
#include <string>
#include <vector>

// Pause menu, boot Continue/New, story reader and feedback screen drawn over the world.
enum class OverlayKind {
    None,
    Boot,       // Continue / New game / Quit
    Pause,      // Continue, Story, Feedback, Save, New game, Hide pads (stick), Quit
    QuitAsk,    // confirm leaving
    NewGameAsk, // confirm restart from the beginning
    FeastChoice, // after the feast: end the tale or keep hunting gold
    GoldDone,   // every coin found — confirm and return to the title
    Story,
    Feedback,
};

class Overlay {
    OverlayKind _kind{OverlayKind::None};
    OverlayKind _from{OverlayKind::None};
    int _index{0};
    int _scroll{0};
    int _scrollDir{0};
    uint32_t _scrollHeldAt{0};
    uint32_t _scrollLast{0};
    bool _scrollDragging{false};
    float _scrollDragGrab{0}; // pointer Y minus thumb top when the drag started
    bool _savedFlash{false};
    uint32_t _savedAt{0};
    std::string _storyLang;
    std::vector<std::string> _lines;   // wrapped story body
    std::vector<int> _chapters;        // line index of each ## heading
    int _chapter{0};

    void loadStory(GameContext &ctx);
    void wrapStory(GameContext &ctx, const std::string &raw);

    void drawPanel(GameContext &ctx, const std::string &title, const std::vector<std::string> &items,
                   bool cursor) const;
    void drawStory(GameContext &ctx) const;
    void drawFeedback(GameContext &ctx) const;
    void drawTouchChrome(GameContext &ctx) const;

    // story panel / scrollbar geometry (view coords)
    [[nodiscard]] SDL_FRect storyPanel(const GameContext &ctx) const;
    [[nodiscard]] SDL_FRect storyScrollTrack(const GameContext &ctx) const;
    [[nodiscard]] SDL_FRect storyScrollThumb(const GameContext &ctx) const;
    [[nodiscard]] int storyMaxScroll(const GameContext &ctx) const;
    void setStoryScroll(GameContext &ctx, int line);

    // phone pads under the panel (same wooden buttons as the game)
    [[nodiscard]] static int touchChromeH(const GameContext &ctx);

public:
    [[nodiscard]] OverlayKind kind() const { return _kind; }
    [[nodiscard]] bool blocksWorld() const { return _kind != OverlayKind::None; }

    void openBoot();
    void openPause();
    void openQuitAsk();
    void openNewGameAsk();
    void openFeastChoice();
    void openGoldDone();
    void openStory(GameContext &ctx);
    void openFeedback();
    void close();

    // true when the key was handled; may set *quitGame / *doSave / *loadSave / *newGame / *endTale
    bool key(GameContext &ctx, SDL_Scancode key, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame,
             bool *endTale = nullptr);

    // phone: tap on chrome buttons or a menu row; returns true when handled
    bool touch(GameContext &ctx, float x, float y, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame,
               bool *endTale = nullptr);

    // story scrollbar / panel drag: down, move while held, up (true when the story ate it)
    bool pointerDown(GameContext &ctx, float x, float y);
    bool pointerMove(GameContext &ctx, float x, float y);
    void pointerUp();

    void draw(GameContext &ctx) const;

    // story: keep holding up/down to keep scrolling (dir -1 / 0 / +1); no click-step
    void tickScroll(GameContext &ctx, int dir);

    void markSaved(uint32_t millis);
};
