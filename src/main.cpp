#include "Game.h"

int main(int argc, char *argv[]) {
    Game app;
    if (!app.create(argc, argv)) {
        return 1;
    }

    return app.run();
}
