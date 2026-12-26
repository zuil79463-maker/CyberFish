#pragma once
#include "game.h"
#include <stdio.h>
#include <stddef.h>
_Static_assert(sizeof(Pet)==104 && offsetof(Pet,slept)==100,"v4 Windows pet layout");
#define LEGACY_SIZE offsetof(Game,incubation)
#include <wchar.h>
#include <windows.h>
typedef struct {
    uint32_t version, crc;
    Game game;
} Snapshot;
static wchar_t primary[MAX_PATH], backup[MAX_PATH], tempfile[MAX_PATH];
static bool paths(const wchar_t *folder) {
    wchar_t dir[MAX_PATH];
    if (!folder || wcslen(folder) > MAX_PATH - 40)
        return false;
    swprintf(dir, MAX_PATH, L"%ls\\CyberFish", folder);
    if (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    swprintf(primary, MAX_PATH, L"%ls\\save.dat", dir);
    swprintf(backup, MAX_PATH, L"%ls\\save.bak", dir);
    swprintf(tempfile, MAX_PATH, L"%ls\\save.tmp", dir);
    return true;
}
// Version 1 used 32-bit XP and a linear cost. Keep its Windows layout for import.
typedef struct {
    uint32_t uid, parents[2];
    int species, trait, xp, full, health, mood, bond;
    int64_t age, cooldown;
    uint16_t name[17];
} PetV1;
typedef struct {
    Aquarium tank;
    PetV1 pet[PETS];
    int stored, coins, stock[3], meals;
    uint32_t serial, parents[2];
    int64_t stamp, day, hatch;
    int embryo, trait;
} GameV1;
static int64_t migrate_xp(int64_t old, unsigned version) {
    int64_t total = 0, cost = FIRST_XP, old_cost = FIRST_XP;
    for (int lv = 1; lv < MAX_LEVEL; lv++) {
        if (old < old_cost)
            return total + old * cost / old_cost;
        old -= old_cost;
        total += cost;
        // Advance the source curve independently of the current curve.
        if (version == 1) old_cost += 5;
        else if (version == 2) old_cost *= 2;
        else if (version == 3) old_cost = (3 * old_cost + 1) / 2;
        else old_cost = next_xp_cost(old_cost);
        if (lv < FLAT_LEVEL) cost = next_xp_cost(cost);
    }
    return total + old;
}
static bool migrate_game(Game *g, const GameV1 *src) {
    *g = (Game){.tank = src->tank, .stored = src->stored, .coins = src->coins,
                .meals = src->meals, .serial = src->serial, .stamp = src->stamp,
                .day = src->day, .hatch = src->hatch, .embryo = src->embryo, .trait = src->trait};
    memcpy(g->parents, src->parents, sizeof g->parents);
    memcpy(g->stock, src->stock, sizeof g->stock);
    for (int i = 0; i < PETS; i++) {
        const PetV1 *p = src->pet + i;
        if (p->xp < 0)
            return false;
        g->pet[i] = (Pet){.uid = p->uid, .species = p->species, .trait = p->trait,
                          .xp = migrate_xp(p->xp, 1), .full = p->full, .health = p->health,
                          .mood = p->mood, .bond = p->bond, .age = p->age, .cooldown = p->cooldown};
        memcpy(g->pet[i].parents, p->parents, sizeof p->parents);
        memcpy(g->pet[i].name, p->name, sizeof p->name);
    }
    return game_valid(g);
}
static uint32_t checksum(const void *g, size_t size) {
    const unsigned char *b = (const unsigned char *)g;
    uint32_t crc = ~0u;
    for (size_t i = 0; i < size; i++) {
        crc ^= b[i];
        for (int j = 0; j < 8; j++)
            crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    return ~crc;
}
static bool read_save(const wchar_t *path, Game *g) {
    Snapshot s={0};
    FILE *fp = _wfopen(path, L"rb");
    if (!fp)
        return false;
    bool ok = fread(&s.version, sizeof s.version, 1, fp) == 1 &&
              fread(&s.crc, sizeof s.crc, 1, fp) == 1;
    if (ok && s.version == 1) {
        GameV1 legacy;
        ok = fread(&legacy, sizeof legacy, 1, fp) == 1 && fgetc(fp) == EOF &&
             s.crc == checksum(&legacy, sizeof legacy) && migrate_game(&s.game, &legacy);
    } else {
        size_t bytes=s.version<5 ? LEGACY_SIZE : s.version==5 ? offsetof(Game,meal) : sizeof(Game);
        ok=ok && s.version>=2 && s.version<=6 && fread(&s.game,bytes,1,fp)==1 &&
           fgetc(fp)==EOF && s.crc==checksum(&s.game,bytes);
        if (ok && s.version<5)
            for (int i=0;i<PETS;i++) s.game.pet[i].slept=0;
        ok=ok && game_valid(&s.game);
        if (ok && s.version<5)
            for (int i=0;i<s.game.tank.count+s.game.stored;i++)
                s.game.pet[i].xp=migrate_xp(s.game.pet[i].xp,s.version);
    }
    if (ok && s.version<5) {
        s.game.legacy_grace=1;
        if (s.game.hatch) s.game.incubation=DAY;
        for (int i=0;i<s.game.tank.count;i++) refresh_pet(&s.game,i);
    }
    if (ok && s.version<6 && !s.game.stock[0])
        s.game.meal=s.game.stock[1]?1:s.game.stock[2]?2:0;
    fclose(fp);
    if (ok)
        *g = s.game;
    return ok;
}
static bool write_save(const Game *g) {
    if (!game_valid(g))
        return false;
    Snapshot s = {.version = 6, .game = *g};
    s.crc = checksum(&s.game, sizeof s.game);
    FILE *fp = _wfopen(tempfile, L"wb");
    if (!fp)
        return false;
    bool ok = fwrite(&s, sizeof s, 1, fp) == 1;
    if (fclose(fp) || !ok)
        return false;
    Game previous;
    if (read_save(primary, &previous) && !CopyFileW(primary, backup, FALSE))
        return false;
    return MoveFileExW(tempfile, primary, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}