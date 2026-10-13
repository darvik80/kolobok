// The pad path of the game, tested against a virtual SDL gamepad: hot plug, the button meanings,
// and what a pulled plug leaves behind. No hardware and no window, so main stays main:
//   cmake --build build/windows/Release --target pad_test && build/windows/Release/pad_test.exe
#define SDL_MAIN_HANDLED

#include "Gamepad.h"

#include <SDL2/SDL.h>
#include <cstdio>

namespace {
    int failures = 0;

    void check(bool ok, const char *what) {
        std::printf("%-4s %s\n", ok ? "ok" : "FAIL", what);
        if (!ok) {
            ++failures;
        }
    }

    // a controller of the standard shape: every button of the Xbox layout and the left stick.
    // the virtual driver numbers buttons and axes in the order of the SDL enums, so a
    // SDL_GameControllerButton is also the index to drive it with
    constexpr int PAD_BUTTONS = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
    constexpr Uint16 STICK_BUTTONS = 4;

    int attach(SDL_JoystickType type = SDL_JOYSTICK_TYPE_GAMECONTROLLER) {
        SDL_VirtualJoystickDesc desc{};
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type = type;
        desc.nbuttons = type == SDL_JOYSTICK_TYPE_GAMECONTROLLER ? PAD_BUTTONS : STICK_BUTTONS;
        desc.naxes = 2;
        desc.nhats = 0;
        desc.button_mask = (1u << desc.nbuttons) - 1;
        desc.axis_mask = (1u << SDL_CONTROLLER_AXIS_LEFTX) | (1u << SDL_CONTROLLER_AXIS_LEFTY);
        desc.vendor_id = 0x1234;
        desc.product_id = 0x5678;
        desc.name = type == SDL_JOYSTICK_TYPE_GAMECONTROLLER ? "Test pad" : "Test stick";
        return SDL_JoystickAttachVirtualEx(&desc);
    }

    // everything SDL has queued, through the same hands the game loop passes it
    void pump(Gamepad &pad) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            pad.handleEvent(event);
        }
    }

    // what the hero of the game sees is the state after an update: the virtual pads move only there,
    // in the game SDL_PollEvent does this between the drives and the reads
    void refresh(Gamepad &pad) {
        SDL_JoystickUpdate();
        pump(pad);
    }

    void drive(SDL_GameController *pad, SDL_GameControllerButton button, Uint8 state) {
        SDL_JoystickSetVirtualButton(SDL_GameControllerGetJoystick(pad), button, state);
    }

    void driveStick(SDL_GameController *pad, Sint16 value) {
        SDL_JoystickSetVirtualAxis(SDL_GameControllerGetJoystick(pad), SDL_CONTROLLER_AXIS_LEFTX, value);
    }

    // a pulled plug: the index of the device the hero holds, indexes move when a pad goes away
    void pull(Gamepad &pad) {
        for (int device = SDL_NumJoysticks() - 1; device >= 0; --device) {
            if (SDL_JoystickGetDeviceInstanceID(device) == pad.id()) {
                SDL_JoystickDetachVirtual(device);
            }
        }
        pump(pad);
    }

    void pullAll() {
        for (int device = SDL_NumJoysticks() - 1; device >= 0; --device) {
            if (SDL_JoystickIsVirtual(device)) {
                SDL_JoystickDetachVirtual(device);
            }
        }
    }
}

int main() {
    // a real pad may sit on this machine; SDL then shows the test only the pads the test itself
    // attaches, by the vendor/product the virtual ones carry. The hint is read while the
    // gamepad subsystem starts, so it has to be set before that
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1234,0x5678");

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) < 0) {
        std::printf("FAIL no gamepad subsystem: %s\n", SDL_GetError());
        return 1;
    }
    // the device events of a virtual pad only arrive while the joystick queue is open
    SDL_JoystickEventState(SDL_ENABLE);
    SDL_GameControllerEventState(SDL_ENABLE);

    // 1. what a button means depends on what the game is waiting for
    using enum PadAction;
    check(padAction(SDL_CONTROLLER_BUTTON_A, PadContext::play) == jump, "play: A jumps");
    check(padAction(SDL_CONTROLLER_BUTTON_X, PadContext::play) == use, "play: X talks and uses");
    check(padAction(SDL_CONTROLLER_BUTTON_B, PadContext::play) == none, "play: B does nothing");
    check(padAction(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PadContext::play) == slotPrev, "play: LB is the slot before");
    check(padAction(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PadContext::play) == slotNext, "play: RB is the slot after");
    check(padAction(SDL_CONTROLLER_BUTTON_BACK, PadContext::play) == language, "play: Back switches the language");
    check(padAction(SDL_CONTROLLER_BUTTON_START, PadContext::play) == quit, "play: Start asks to quit");
    check(padAction(SDL_CONTROLLER_BUTTON_A, PadContext::quitQuestion) == quitYes, "question: A leaves");
    check(padAction(SDL_CONTROLLER_BUTTON_B, PadContext::quitQuestion) == quitNo, "question: B stays");
    check(padAction(SDL_CONTROLLER_BUTTON_START, PadContext::quitQuestion) == quitNo, "question: Start stays");
    check(padAction(SDL_CONTROLLER_BUTTON_DPAD_UP, PadContext::questMenu) == menuUp, "menu: the D-pad walks up");
    check(padAction(SDL_CONTROLLER_BUTTON_DPAD_DOWN, PadContext::questMenu) == menuDown, "menu: the D-pad walks down");
    check(padAction(SDL_CONTROLLER_BUTTON_A, PadContext::questMenu) == menuConfirm, "menu: A picks a quest");
    check(padAction(SDL_CONTROLLER_BUTTON_B, PadContext::questMenu) == menuCancel, "menu: B leaves");
    check(padAction(SDL_CONTROLLER_BUTTON_START, PadContext::questMenu) == menuCancel, "menu: Start leaves");
    check(padMenuScancode(menuUp) == SDL_SCANCODE_UP && padMenuScancode(menuDown) == SDL_SCANCODE_DOWN &&
              padMenuScancode(menuConfirm) == SDL_SCANCODE_RETURN && padMenuScancode(menuCancel) == SDL_SCANCODE_ESCAPE,
          "menu: the buttons reach the quest list as keys");

    // 2. no pad at all: nothing is held
    {
        Gamepad pad;
        pump(pad);
        check(!pad.connected(), "the hero starts without a pad");
        check(padHeld(pad.controller()) == PadHeld{}, "an empty pad holds nothing");
    }

    // 3. a stick SDL has no mapping for is not a hero's pad
    {
        Gamepad pad;
        int device = attach(SDL_JOYSTICK_TYPE_UNKNOWN);
        check(device >= 0, "a plain stick is attached");
        pump(pad);
        check(!pad.connected(), "an unmapped stick is refused");
        SDL_JoystickDetachVirtual(device);
        pump(pad);
    }

    // 4. plugged in, held state, the plug pulled out, the spare taken over
    {
        Gamepad pad;
        int device = attach();
        check(device >= 0, "a virtual gamepad is attached");
        refresh(pad);
        check(pad.connected(), "the connect event opens the pad");
        if (pad.connected()) {
            SDL_GameController *hero = pad.controller();
            check(SDL_JoystickNumButtons(SDL_GameControllerGetJoystick(hero)) == PAD_BUTTONS,
                  "the pad is taken as a game controller");

            driveStick(hero, 0);
            refresh(pad);
            check(padHeld(hero) == PadHeld{}, "a stick at rest walks nowhere");
            driveStick(hero, 20000);
            refresh(pad);
            check(padHeld(hero).right && !padHeld(hero).left, "the stick right walks right");
            driveStick(hero, 5000);
            refresh(pad);
            check(padHeld(hero) == PadHeld{}, "a stick inside the dead zone walks nowhere");
            driveStick(hero, -20000);
            refresh(pad);
            check(padHeld(hero).left && !padHeld(hero).right, "the stick left walks left");
            driveStick(hero, 0);

            drive(hero, SDL_CONTROLLER_BUTTON_DPAD_LEFT, 1);
            refresh(pad);
            check(padHeld(hero).left, "the D-pad left walks left");
            drive(hero, SDL_CONTROLLER_BUTTON_DPAD_LEFT, 0);
            drive(hero, SDL_CONTROLLER_BUTTON_A, 1);
            refresh(pad);
            check(padHeld(hero).jump && !padHeld(hero).left, "A jumps");
            drive(hero, SDL_CONTROLLER_BUTTON_A, 0);
            drive(hero, SDL_CONTROLLER_BUTTON_X, 1);
            refresh(pad);
            check(padHeld(hero).use, "X is held as use");
            drive(hero, SDL_CONTROLLER_BUTTON_X, 0);
            refresh(pad);
            check(padHeld(hero) == PadHeld{}, "released buttons hold nothing");

            // a second pad never takes the hero away from the first one
            attach();
            refresh(pad);
            check(pad.controller() == hero, "a second pad is left alone");

            drive(hero, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 1);
            refresh(pad);
            check(padHeld(hero).right, "the D-pad right walks right");
            pull(pad);
            check(pad.connected() && pad.controller() != hero, "the spare becomes the hero pad");
            check(padHeld(pad.controller()) == PadHeld{}, "a pad that was just taken holds nothing");
            pull(pad);
            check(!pad.connected(), "with every pad pulled the hero stands");
        }
        pullAll();
    }

    // 5. the pad was already plugged in when the game started
    {
        int device = attach();
        Gamepad pad;
        pad.acquire();
        check(pad.connected(), "a pad plugged in before the start is found");
        SDL_JoystickDetachVirtual(device);
        refresh(pad);
        check(!pad.connected(), "the pad that went away is let go");
        pullAll();
    }

    std::printf("%s\n", failures ? "pad test FAILED" : "pad test ok");
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    return failures ? 1 : 0;
}
