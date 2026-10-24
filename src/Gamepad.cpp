#include "Gamepad.h"

#include <cstdio>

namespace {
    // a stick that lightly rests is not a walk
    constexpr Sint16 DEAD_ZONE = 8000;

    bool held(SDL_Gamepad *pad, SDL_GamepadButton button) {
        return SDL_GetGamepadButton(pad, button) != 0;
    }
}

PadAction padAction(SDL_GamepadButton button, PadContext context) {
    using enum PadAction;
    switch (context) {
        case PadContext::play:
            switch (button) {
                case SDL_GAMEPAD_BUTTON_SOUTH:
                    return jump;
                case SDL_GAMEPAD_BUTTON_WEST:
                    return use;
                case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
                    return slotPrev;
                case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
                    return slotNext;
                case SDL_GAMEPAD_BUTTON_EAST:
                    return language;
                case SDL_GAMEPAD_BUTTON_START:
                    return quit;
                default:
                    return none;
            }
        case PadContext::quitQuestion:
            switch (button) {
                case SDL_GAMEPAD_BUTTON_SOUTH:
                    return quitYes;
                // B and START both step out of the question
                case SDL_GAMEPAD_BUTTON_EAST:
                case SDL_GAMEPAD_BUTTON_START:
                    return quitNo;
                default:
                    return none;
            }
        case PadContext::questMenu:
        case PadContext::overlay:
            switch (button) {
                case SDL_GAMEPAD_BUTTON_DPAD_UP:
                    return menuUp;
                case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
                    return menuDown;
                case SDL_GAMEPAD_BUTTON_SOUTH:
                    return menuConfirm;
                case SDL_GAMEPAD_BUTTON_EAST:
                case SDL_GAMEPAD_BUTTON_START:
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

PadHeld padHeld(SDL_Gamepad *pad) {
    PadHeld heldState;
    if (!pad) {
        return heldState;
    }
    Sint16 stick = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    heldState.left = ::held(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || stick < -DEAD_ZONE;
    heldState.right = ::held(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || stick > DEAD_ZONE;
    heldState.jump = ::held(pad, SDL_GAMEPAD_BUTTON_SOUTH);
    // B stays "back": it answers the quit question, so it must not also use a thing
    heldState.use = ::held(pad, SDL_GAMEPAD_BUTTON_WEST);
    return heldState;
}

bool Gamepad::open(SDL_JoystickID device) {
    if (pad_ || !SDL_IsGamepad(device)) {
        return false;
    }
    pad_ = SDL_OpenGamepad(device);
    if (!pad_) {
        return false;
    }
    id_ = SDL_GetJoystickID(SDL_GetGamepadJoystick(pad_));
    SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "Gamepad connected: %s", SDL_GetGamepadName(pad_));
    return true;
}

void Gamepad::acquire() {
    int count;
    SDL_JoystickID *joysticks = SDL_GetJoysticks(&count);
    for (int i = 0; joysticks && !pad_ && i < count; ++i) {
        open(joysticks[i]);
    }
    SDL_free(joysticks);
}

void Gamepad::handleEvent(const SDL_Event &event) {
    switch (event.type) {
        case SDL_EVENT_GAMEPAD_ADDED:
            open(event.cdevice.which);
            break;
        case SDL_EVENT_JOYSTICK_ADDED:
            // a stick no mapping fits is not a hero's pad; the reason has to be in the log
            if (!SDL_IsGamepad(event.jdevice.which)) {
                const char *name = SDL_GetJoystickNameForID(event.jdevice.which);
                SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Joystick %s is not known as a gamepad; run kolobok --pads",
                            name ? name : "?");
            }
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (event.cdevice.which == id_) {
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "Gamepad disconnected");
                // the pointer is still valid inside this event, so it is closed here and not kept
                SDL_CloseGamepad(pad_);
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
        SDL_CloseGamepad(pad_);
    }
}
