#include "../tools/cyber.c"
#include <assert.h>
static void capture(const char *path, void *pixels) {
    GdiFlush();
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(fwrite(pixels, 4, 960 * 640, f) == 960 * 640);
    fclose(f);
}
int main(void) {
    assert(paths(L"build-host"));
    game_new(&g, 1800000000);
    HDC desktop = GetDC(NULL);
    screen = CreateCompatibleDC(desktop);
    void *pixels;
    BITMAPINFO bi = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                   .biWidth = 960,
                                   .biHeight = -640,
                                   .biPlanes = 1,
                                   .biBitCount = 32}};
    HBITMAP bmp = CreateDIBSection(desktop, &bi, DIB_RGB_COLORS, &pixels, NULL, 0);
    assert(bmp && screen);
    HGDIOBJ old = SelectObject(screen, bmp);
    normal = font(23, 500);
    title = font(33, 700);
    small = font(19, 400);
    show(TANK);
    swim(&g, &food, 50, (MotionInput){0});
    render_aquarium(&g.tank, band);
    draw();
    capture("build-host/tank.bgra", pixels);
    Camera c = g.tank.camera;
    g.tank.camera = (Camera){.x = 0, .y = 320 * UNIT};
    draw();
    click(470, 310);
    assert(page == TANK && g.tank.camera.y != 320 * UNIT);
    g.tank.camera = c;
    show(TANK);
    draw();
    click(300, 580);
    assert(page == LIST);
    draw();
    click(120, 172);
    assert(page == PROFILE);
    draw();
    capture("build-host/profile.bgra", pixels);
    click(300, 550);
    assert(page == MODEL);
    draw();
    action(1);
    action(1);
    draw();
    click(450, 570);
    assert(page == SHOP);
    draw();
    capture("build-host/store.bgra", pixels);
    click(150, 180);
    assert(g.coins == 0 && g.tank.count == 4);
    action(1);
    draw();
    click(610, 580);
    assert(page == PAIR);
    draw();
    Game saved;
    assert(read_save(primary, &saved) && saved.tank.count == 4);
    SelectObject(screen, old);
    DeleteObject(bmp);
    DeleteDC(screen);
    ReleaseDC(NULL, desktop);
    DeleteObject(normal);
    DeleteObject(title);
    DeleteObject(small);
    puts("PASS: Win32 menu, profile, model, purchase, breeding page and persistence");
    return 0;
}
