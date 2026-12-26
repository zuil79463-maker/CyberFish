#include "render/renderer.h"
#include "fish/model.h"
#include <stdio.h>
#include <stdlib.h>
#include "aquarium.h"
#include <string.h>
#include <assert.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
static uint8_t canvas[HEIGHT][WIDTH][3];
static void paint(int x, int y, int w, int h, const uint8_t *rgb) {
    assert(x >= 0 && y >= 0 && x + w <= WIDTH && y + h <= HEIGHT);
    for (int i = 0; i < h; i++)
        memcpy(&canvas[y + i][x][0], rgb + i * w * 3, w * 3);
}
int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc != 4)
        return 1;
    int species = atoi(argv[1]), degrees = atoi(argv[2]), ms = atoi(argv[3]);
    if (species == -1) {
        Aquarium tank;
        aquarium_init(&tank, 1234);
        for (int t = 0; t < ms; t += 50)
            aquarium_step(&tank, 50, (MotionInput){0});
        if (degrees >= 0) {
            tank.camera.x = (degrees % 2) * WIDTH * UNIT;
            tank.camera.y = (degrees / 2) * HEIGHT * UNIT;
        }
        render_aquarium(&tank, paint);
        return fwrite(canvas, 1, sizeof canvas, stdout) != sizeof canvas;
    }
    if (species < 0 || species >= SPECIES || degrees < 0 || degrees > 360)
        return 2;
    render_fish(species, degrees * 1000, ms, 256, paint);
    return fwrite(canvas, 1, sizeof canvas, stdout) != sizeof canvas;
}
