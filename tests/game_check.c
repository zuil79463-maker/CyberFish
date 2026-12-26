#include <assert.h>
#include <string.h>
#include "saves.h"
#include "render/renderer.h"
static void band(int x, int y, int w, int h, const uint8_t *bytes) {
    assert(x >= 0 && y >= 0 && x + w <= WIDTH && y + h <= HEIGHT && bytes);
}
int main(void) {
    Game g;
    int64_t start = 1800000000;
    game_new(&g, start);
    assert(game_valid(&g) && g.coins == 100 && g.tank.count == 3);
    Food food = {0};
    assert(feed(&g, &food, 330, 245, 0));
    assert(swim(&g, &food, 50, (MotionInput){0}));
    assert(g.pet[0].xp == 5 && g.coins == 102);
    assert(!feed(&g, &food, 330, 245, 0));
    for (int i = 0; i < 59; i++)
        swim(&g, &food, 50, (MotionInput){0});
    assert(feed(&g, &food, 330, 245, 0));
    assert(!buy(&g, 0) && g.coins == 2 && buy(&g, 1));
    assert(!transfer(&g, 0) && g.pet[3].uid == 1 && game_valid(&g));
    assert(advance(&g, start + DAY) && g.pet[3].age == 0 && g.pet[0].age == DAY);
    assert(!advance(&g, start) && !transfer(&g, 3) && g.pet[3].uid == 1);
    g.pet[0].age = g.pet[3].age = 14 * DAY;
    g.pet[0].full = g.pet[3].full = 90;
    g.pet[0].xp = 1349;
    g.pet[3].xp = 1350;
    g.coins = 100;
    assert(level(g.pet) == 20 && level(g.pet + 3) == 21 && breed(&g, 0, 3));
    g.pet[0].xp++;
    assert(!breed(&g, 0, 3) && g.coins == 50 && breed(&g, 0, 3));
    assert(advance(&g, start + 2 * DAY) && g.tank.count == 5 && g.pet[4].parents[1] == 1);
    assert(advance(&g, start + 30 * DAY) && g.pet[0].full == 0 && g.pet[0].health >= 1);
    assert(paths(L"build-host"));
    assert(write_save(&g));
    int coins = g.coins;
    g.coins++;
    assert(write_save(&g));
    FILE *fp = _wfopen(primary, L"wb");
    assert(fp);
    fputc(0, fp);
    fclose(fp);
    assert(!read_save(primary, &g) && read_save(backup, &g) && g.coins == coins);
    assert(write_save(&g));
    game_new(&g, start);
    g.coins = 10000;
    for (int i = 0; i < BOX; i++) {
        assert(!buy(&g, i % SPECIES));
        assert(!transfer(&g, 3));
    }
    assert(g.stored == 15 && transfer(&g, 1));
    uint32_t uid = g.pet[0].uid;
    assert(swap_pet(&g, 0, 14) && g.pet[g.tank.count + 14].uid == uid && game_valid(&g));
    while (g.tank.count < SPECIES)
        assert(!buy(&g, 0));
    assert(buy(&g, 1) && game_valid(&g));
    for (int k = 0; k < SPECIES; k++) {
        int types[SPECIES];
        for (int j = 0; j < SPECIES; j++)
            types[j] = k;
        Aquarium a;
        assert(aquarium_stock(&a, 1234, types, SPECIES));
        for (int t = 0; t < 12000; t++) {
            aquarium_step(&a, 50, (MotionInput){0});
            if (t % 200 == 0)
                render_aquarium(&a, band);
        }
    }
    game_new(&g, start);
    g.coins = 9999;
    for (int i = 3; i < SPECIES; i++)
        assert(!buy(&g, i));
    food = (Food){0};
    for (int t = 0; t < 144000; t++) {
        if (t % 20 == 0)
            advance(&g, start + t / 20);
        if (t % 300 == 0)
            feed(&g, &food, 480, 250, 0);
        swim(&g, &food, 50, (MotionInput){0});
        if (t % 100 == 0) {
            assert(game_valid(&g));
            render_aquarium(&g.tank, band);
        }
    }
    puts("PASS: 2 simulated hours with 13 pets, feeding and periodic render");
    puts("PASS: feeding, purchases, storage, 20/21, offline hatch, backup recovery, 13 "
         "same-species schools");
    return 0;
}