#pragma once
#include "game.h"
#include <stdio.h>
#include <stddef.h>
#include <string.h>
_Static_assert(offsetof(Pet,genes)==36 && sizeof(Pet)==104 && offsetof(Pet,slept)==100,"v4 Windows pet layout");
// v1-v12: 13 swimmer slots and 28 pet slots. The payload from stored
// onward is byte-identical, but its offset changed with the larger arrays.
enum { OLD_TANK=13, OLD_BOX=15, OLD_PETS=OLD_TANK+OLD_BOX, OLD_EVENTS=24, SAVE_VERSION=16 };
// v13 already has 30 swimmers. Only the pet array grew in v14.
#define BOX_DELTA ((BOX-OLD_BOX)*sizeof(Pet))
#define V13_STORED (offsetof(Game,stored)-BOX_DELTA)
_Static_assert(TANK_CAPACITY==30 && V13_STORED==offsetof(Game,pet)+45*sizeof(Pet),"v13 slots");
typedef struct {
    int count;
    Camera camera;
    FishInstance fish[OLD_TANK];
    uint32_t random;
} OldTank;
typedef struct { OldTank tank; Pet pet[OLD_PETS]; } OldSlots;
#define SLOT_DELTA (offsetof(Game,stored)-sizeof(OldSlots))
#define LEGACY_SIZE (offsetof(Game,incubation)-SLOT_DELTA)
// v15 expands the log directly before the hatch masks.
#define LOG_DELTA ((EVENTS-OLD_EVENTS)*sizeof(Event))
#define V15_SIZE offsetof(Game,box_prize)
#define V14_SIZE (V15_SIZE-LOG_DELTA)
_Static_assert(V14_SIZE-SLOT_DELTA==47976,"v12 Windows payload");
static bool import_tank(Aquarium *dst,const OldTank *src,int stored) {
    if ((unsigned)src->count>OLD_TANK || (unsigned)stored>OLD_BOX) return false;
    dst->count=src->count;
    dst->camera=src->camera;
    dst->random=src->random;
    memcpy(dst->fish,src->fish,sizeof src->fish);
    return true;
}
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
    OldTank tank;
    PetV1 pet[OLD_PETS];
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
    *g = (Game){.stored = src->stored, .coins = src->coins,
                .meals = src->meals, .serial = src->serial, .stamp = src->stamp,
                .day = src->day, .hatch = src->hatch, .embryo = src->embryo, .trait = src->trait};
    if (!import_tank(&g->tank,&src->tank,g->stored)) return false;
    memcpy(g->parents, src->parents, sizeof g->parents);
    memcpy(g->stock, src->stock, sizeof g->stock);
    for (int i = 0; i < OLD_PETS; i++) {
        const PetV1 *p = src->pet + i;
        if (p->xp < 0)
            return false;
        g->pet[i] = (Pet){.uid = p->uid, .species = p->species, .trait = p->trait,
                          .xp = migrate_xp(p->xp, 1), .full = p->full, .health = p->health,
                          .mood = p->mood, .bond = p->bond, .age = p->age, .cooldown = p->cooldown};
        g->pet[i].reserved[0]=p->parents[0];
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
        size_t bytes=s.version<5 ? LEGACY_SIZE : s.version==5 ? offsetof(Game,meal)-SLOT_DELTA :
                     s.version==6 ? offsetof(Game,journal)-SLOT_DELTA :
                     s.version==7 ? offsetof(Game,hatched)-LOG_DELTA-SLOT_DELTA :
                     s.version<=12 ? V14_SIZE-SLOT_DELTA :
                     s.version==13 ? V14_SIZE-BOX_DELTA : s.version==14 ? V14_SIZE :
                     s.version==15 ? V15_SIZE : sizeof(Game);
        ok=ok && s.version>=2 && s.version<=SAVE_VERSION && fread(&s.game,bytes,1,fp)==1 &&
           fgetc(fp)==EOF && s.crc==checksum(&s.game,bytes);
        if (ok && s.version<=12) {
            OldSlots old;
            memcpy(&old,&s.game,sizeof old);
            unsigned char *raw=(unsigned char *)&s.game;
            memmove(raw+offsetof(Game,stored),raw+sizeof old,bytes-sizeof old);
            memset(raw,0,offsetof(Game,stored));
            ok=import_tank(&s.game.tank,&old.tank,s.game.stored);
            memcpy(s.game.pet,old.pet,sizeof old.pet);
        } else if (ok && s.version==13) {
            unsigned char *raw=(unsigned char *)&s.game;
            memmove(raw+offsetof(Game,stored),raw+V13_STORED,bytes-V13_STORED);
            memset(raw+V13_STORED,0,BOX_DELTA);
            ok=(unsigned)s.game.stored<=OLD_BOX;
        }
        if (ok && s.version>=7 && s.version<=14) {
            unsigned char *old_masks=(unsigned char *)&s.game+offsetof(Game,hatched)-LOG_DELTA;
            if (s.version>=8) memmove(s.game.hatched,old_masks,sizeof s.game.hatched);
            memset(old_masks,0,LOG_DELTA);
            ok=(unsigned)s.game.journal.events<=OLD_EVENTS;
        }
        if (ok && s.version<5)
            for (int i=0;i<PETS;i++) s.game.pet[i].slept=0;
        ok=ok && game_valid(&s.game);
        if (ok && s.version<5)
            for (int i=0;i<s.game.tank.count+s.game.stored;i++)
                s.game.pet[i].xp=migrate_xp(s.game.pet[i].xp,s.version);
    }
    if (ok && s.version<7) {
        for (int i=0;i<s.game.tank.count+s.game.stored;i++) {
            Pet *p=s.game.pet+i;
            p->genes=0;
            record_pet(&s.game,p,0);
        }
        for (int i=0;i<s.game.drops;i++) {
            s.game.drop[i].pet.genes=0;
            remember(&s.game,&s.game.drop[i].pet);
        }
    }
    if (ok && s.version<8) {
        Game *old=&s.game;
        for (int i=0;i<SPECIES;i++) {
            Discovery *d=old->journal.book+i;
            old->hatched[i][BODY]=d->colors&254;
            old->hatched[i][FIN]=d->fins&254;
        }
        for (int i=0;i<old->tank.count+old->stored;i++)
            if (old->pet[i].reserved[0]) record_hatch(old,old->pet+i);
        for (int i=0;i<old->journal.memories;i++)
            if (old->journal.past[i].reserved[0]) record_hatch(old,old->journal.past+i);
        for (int i=0;i<old->drops;i++)
            if (old->drop[i].pet.reserved[0]) record_hatch(old,&old->drop[i].pet);
    }
    if (ok && s.version<5) {
        s.game.legacy_grace=1;
        if (s.game.hatch) s.game.incubation=DAY;
        for (int i=0;i<s.game.tank.count;i++) refresh_pet(&s.game,i);
    }
    // v1-v8 stored the deadline as pairing time plus 72 hours.
    if (ok && s.version<9) {
        for (int i=0;i<s.game.tank.count+s.game.stored;i++) {
            Pet *p=&s.game.pet[i];
            if (p->cooldown>s.game.stamp) {
                p->cooldown-=2*DAY;
                if (p->cooldown<=s.game.stamp) p->cooldown=0;
            }
        }
    }
    if (ok && s.version<12) {
        Game *old=&s.game;
        old->journal.egg&=ACTIVE_GENES;
        if (s.version<11) for (int i=0;i<SPECIES;i++) {
            Discovery *d=old->journal.book+i;
            // Before v10, hatch masks also included tails. The discovery
            // field at this offset previously held unrelated texture data.
            d->tails=s.version==8 || s.version==9 ? old->hatched[i][TAIL]&15u : 0;
            if (d->colors) d->tails|=1u; // Shop founders have standard tails.
            if (d->largest>100) d->largest=100;
            memset(old->hatched[i]+2,0,sizeof old->hatched[i]-2);
        }
        for (int i=0;i<PETS;i++) old->pet[i].genes&=ACTIVE_GENES;
        for (int i=0;i<old->tank.count;i++) refresh_pet(old,i);
        for (int i=old->tank.count;i<old->tank.count+old->stored;i++)
            record_pet(old,old->pet+i,0);
        for (int i=0;i<old->drops;i++) {
            Pet *p=&old->drop[i].pet;
            p->genes&=ACTIVE_GENES;
            record_pet(old,p,0);
        }
        for (int i=0;i<old->journal.memories;i++) {
            Pet *p=old->journal.past+i;
            p->genes&=ACTIVE_GENES;
            record_pet(old,p,0);
        }
    }
    if (ok && s.version<6 && !s.game.stock[0])
        s.game.meal=s.game.stock[1]?1:s.game.stock[2]?2:0;
    fclose(fp);
    if (ok) {
        // Older saves used these bytes to identify hatchlings. Only the
        // discovery masks and achievement survive migration.
        Game *game=&s.game;
        if (!game->hatch) memset(game->parents,0,sizeof game->parents);
        if (game->journal.total) game->journal.awards|=1u<<5;
        for (int i=0;i<PETS+HISTORY+MAX_DROPS;i++) {
            Pet *p=i<PETS?game->pet+i:i<PETS+HISTORY?&game->journal.past[i-PETS]:
                &game->drop[i-PETS-HISTORY].pet;
            if (s.version<7 && p->reserved[0]) game->journal.awards|=1u<<5;
            memset(p->reserved,0,sizeof p->reserved);
        }
        *g = *game;
    }
    return ok;
}
static bool write_save(const Game *g) {
    if (!game_valid(g))
        return false;
    Snapshot s = {.version = SAVE_VERSION, .game = *g};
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