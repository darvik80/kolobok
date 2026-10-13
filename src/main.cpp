#include "Game.h"

#ifdef __ANDROID__
#include <SDL3/SDL_main.h>    // renames main to the extern "C" SDL_main the Java bootstrap dlsym's
#endif

int main(int argc, char *argv[]) {
    Game app;
    if (!app.create(argc, argv)) {
        return 1;
    }

    return app.run();
}
