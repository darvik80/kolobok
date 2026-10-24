#pragma once

#include "Font.h"
#include "GameContext.h"
#include <string>
#include <vector>

// Pause menu, boot Continue/New, story reader and feedback screen drawn over the world.
enum class OverlayKind {
    None,
    Boot,       // Continue / New game
    Pause,      // Continue, Story, Feedback, Save, New game, Quit
    QuitAsk,    // confirm leaving
    NewGameAsk, // confirm restart from the beginning
    Story,
    Feedback,
};

class Overlay {
    OverlayKind _kind{OverlayKind::None};
    int _index{0};
    int _scroll{0};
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

    // phone chrome strip under the panel (НАЗАД / ВВЕРХ / ВНИЗ / ОК)
    [[nodiscard]] static int touchChromeH(const GameContext &ctx);
    [[nodiscard]] static SDL_FRect touchBtn(const GameContext &ctx, int which); // 0 back, 1 up, 2 down, 3 ok

public:
    [[nodiscard]] OverlayKind kind() const { return _kind; }
    [[nodiscard]] bool blocksWorld() const { return _kind != OverlayKind::None; }

    void openBoot();
    void openPause();
    void openQuitAsk();
    void openNewGameAsk();
    void openStory(GameContext &ctx);
    void openFeedback();
    void close();

    // true when the key was handled; may set *quitGame / *doSave / *loadSave / *newGame
    bool key(GameContext &ctx, SDL_Scancode key, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame);

    // phone: tap on chrome buttons or a menu row; returns true when handled
    bool touch(GameContext &ctx, float x, float y, bool *quitGame, bool *doSave, bool *loadSave, bool *newGame);

    void draw(GameContext &ctx) const;

    void markSaved(uint32_t millis);
};
