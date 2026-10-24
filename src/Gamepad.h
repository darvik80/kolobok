#pragma once

#include <SDL3/SDL.h>

// The hero is driven by the first pad that is plugged in; the buttons mean the same thing they do
// in the Xbox layout, only that they depend on what the game is waiting for.
enum class PadContext {
    play,          // the world moves
    quitQuestion,  // the game asks to leave
    questMenu,     // the quest list of a --debug run
    overlay,       // pause / story / feedback / boot
};

enum class PadAction {
    none,
    jump,
    use,
    slotPrev,
    slotNext,
    language,
    quit,
    quitYes,
    quitNo,
    menuUp,
    menuDown,
    menuConfirm,
    menuCancel,
};

// what the pad holds right now: the stick and the D-pad walk, A jumps, X talks and uses
struct PadHeld {
    bool left = false;
    bool right = false;
    bool jump = false;
    bool use = false;

    bool operator==(const PadHeld &) const = default;
};

PadAction padAction(SDL_GamepadButton button, PadContext context);

// the quest list is driven by keys inside Quest.h, a pad button turns into one of them
SDL_Scancode padMenuScancode(PadAction action);

// a pad that is not there holds nothing, so a pulled plug can not leave the hero running
PadHeld padHeld(SDL_Gamepad *pad);

class Gamepad {
    SDL_Gamepad *pad_ = nullptr;
    SDL_JoystickID id_ = -1;

    bool open(SDL_JoystickID device);

public:
    // the hero's pad: at the start, and the spare that is already plugged in after a pull
    void acquire();

    // plug and pull; any other event is none of its business
    void handleEvent(const SDL_Event &event);

    // the pad of the hero, null while nothing is plugged in
    SDL_Gamepad *controller() const { return pad_; }

    SDL_JoystickID id() const { return id_; }

    bool connected() const { return pad_ != nullptr; }

    ~Gamepad();
};
