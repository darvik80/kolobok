#include "Gamepad.h"

#include <cstdio>

namespace {
    // a stick that lightly rests is not a walk
    constexpr Sint16 DEAD_ZONE = 8000;

    bool held(SDL_GameController *pad, SDL_GameControllerButton button) {
        return SDL_GameControllerGetButton(pad, button) != 0;
    }
}

PadAction padAction(SDL_GameControllerButton button, PadContext context) {
    using enum PadAction;
    switch (context) {
        case PadContext::play:
            switch (button) {
                case SDL_CONTROLLER_BUTTON_A:
                    return jump;
                case SDL_CONTROLLER_BUTTON_X:
                    return use;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    return slotPrev;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    return slotNext;
                case SDL_CONTROLLER_BUTTON_BACK:
                    return language;
                case SDL_CONTROLLER_BUTTON_START:
                    return quit;
                default:
                    return none;
            }
        case PadContext::quitQuestion:
            switch (button) {
                case SDL_CONTROLLER_BUTTON_A:
                    return quitYes;
                // B and START both step out of the question
                case SDL_CONTROLLER_BUTTON_B:
                case SDL_CONTROLLER_BUTTON_START:
                    return quitNo;
                default:
                    return none;
            }
        case PadContext::questMenu:
            switch (button) {
                case SDL_CONTROLLER_BUTTON_DPAD_UP:
                    return menuUp;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                    return menuDown;
                case SDL_CONTROLLER_BUTTON_A:
                    return menuConfirm;
                case SDL_CONTROLLER_BUTTON_B:
                case SDL_CONTROLLER_BUTTON_START:
                    return menuCancel;
                default:
                    return none;
            }
    }
    return none;
}

SDL_Scancode padMenuScancode(PadAction action) {
    switch (action) {
        case PadAction::menuUp:
            return SDL_SCANCODE_UP;
        case PadAction::menuDown:
            return SDL_SCANCODE_DOWN;
        case PadAction::menuConfirm:
            return SDL_SCANCODE_RETURN;
        case PadAction::menuCancel:
            return SDL_SCANCODE_ESCAPE;
        default:
            return SDL_SCANCODE_UNKNOWN;
    }
}

PadHeld padHeld(SDL_GameController *pad) {
    PadHeld heldState;
    if (!pad) {
        return heldState;
    }
    Sint16 stick = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    heldState.left = ::held(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || stick < -DEAD_ZONE;
    heldState.right = ::held(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || stick > DEAD_ZONE;
    heldState.jump = ::held(pad, SDL_CONTROLLER_BUTTON_A);
    // B stays "back": it answers the quit question, so it must not also use a thing
    heldState.use = ::held(pad, SDL_CONTROLLER_BUTTON_X);
    return heldState;
}

bool Gamepad::open(int device) {
    if (pad_ || !SDL_IsGameController(device)) {
        return false;
    }
    pad_ = SDL_GameControllerOpen(device);
    if (!pad_) {
        return false;
    }
    id_ = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad_));
    SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "Gamepad connected: %s", SDL_GameControllerName(pad_));
    return true;
}

void Gamepad::acquire() {
    for (int device = 0; !pad_ && device < SDL_NumJoysticks(); ++device) {
        open(device);
    }
}

void Gamepad::handleEvent(const SDL_Event &event) {
    switch (event.type) {
        case SDL_CONTROLLERDEVICEADDED:
            open(event.cdevice.which);
            break;
        case SDL_JOYDEVICEADDED:
            // a stick no mapping fits is not a hero's pad; the reason has to be in the log
            if (!SDL_IsGameController(event.jdevice.which)) {
                const char *name = SDL_JoystickNameForIndex(event.jdevice.which);
                SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Joystick %s is not known as a gamepad; run kolobok --pads",
                            name ? name : "?");
            }
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (event.cdevice.which == id_) {
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "Gamepad disconnected");
                // the pointer is still valid inside this event, so it is closed here and not kept
                SDL_GameControllerClose(pad_);
                pad_ = nullptr;
                id_ = -1;
                acquire();
            }
            break;
        default:
            break;
    }
}

Gamepad::~Gamepad() {
    if (pad_) {
        SDL_GameControllerClose(pad_);
    }
}
