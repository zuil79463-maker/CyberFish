#pragma once
#include "game.h"
#include <stdio.h>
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
static uint32_t checksum(const Game *g) {
    const unsigned char *b = (const unsigned char *)g;
    uint32_t crc = ~0u;
    for (size_t i = 0; i < sizeof(*g); i++) {
        crc ^= b[i];
        for (int j = 0; j < 8; j++)
            crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    return ~crc;
}
static bool read_save(const wchar_t *path, Game *g) {
    Snapshot s;
    FILE *fp = _wfopen(path, L"rb");
    if (!fp)
        return false;
    bool ok = fread(&s, sizeof s, 1, fp) == 1 && fgetc(fp) == EOF && s.version == 1 &&
              s.crc == checksum(&s.game) && game_valid(&s.game);
    fclose(fp);
    if (ok)
        *g = s.game;
    return ok;
}
static bool write_save(const Game *g) {
    if (!game_valid(g))
        return false;
    Snapshot s = {.version = 1, .game = *g};
    s.crc = checksum(&s.game);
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