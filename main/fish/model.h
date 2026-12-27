#pragma once
#include <stdint.h>
enum {
    SPECIES = 13,
    MAX_VERTICES = 1200,
    MAX_FACES = 2200,
    STRIDE = 256,
    FIN_ROW = 128,
    EYE_ROW = 192
};
extern const uint8_t catalog[];
extern const uint32_t offsets[SPECIES];
typedef struct {
    int16_t x, y, z;   // sixteenths of a pixel
    int8_t nx, ny, nz; // normals scaled by 127
    uint8_t u, v, bend, flap, gill;
} Vertex;
typedef struct {
    uint16_t a, b, c;
} Face;
typedef struct { int8_t x,y,z; } Stretch;
typedef struct {
    const Vertex *points;
    const Face *faces;
    const uint16_t *texture;
    int vertices, triangles, opaque;
    int tail_rate, fin_rate, breath_rate; // millihertz
    enum { SWIM, JELLY, TURTLE, SEAHORSE, VEIL, HALFMOON, FAN_WING, GURNARD } motion;
    int tail_root; // caudal fin attachment X, in sixteenths of a pixel
    // Optional centreline offsets in model pixels, one per vertex.
    const Stretch *stretch;
} Fish;
extern const Fish tank_models[SPECIES];
extern const Fish models[SPECIES];
extern const int16_t sine_table[1024];
