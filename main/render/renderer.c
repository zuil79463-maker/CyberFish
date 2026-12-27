#include "render/renderer.h"
#include "fish/model.h"
#include <string.h>
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#else
#define DMA_ATTR
#endif

// All geometry and lighting are fixed point. Screen coordinates use four fractional bits.
typedef struct {
    int16_t x, y;
    uint16_t z;
    int16_t light;
    uint8_t u, v;
} Point;
typedef struct {
    int left, right;
} Range;
enum { BANDS = (HEIGHT + BAND - 1) / BAND };
#ifdef _WIN32
enum { POOL_VERTICES=TANK_CAPACITY*MAX_VERTICES, POOL_FACES=TANK_CAPACITY*MAX_FACES, BUFFER_SCALE=4 };
#else
enum { POOL_VERTICES=TANK_CAPACITY*450, POOL_FACES=TANK_CAPACITY*850, BUFFER_SCALE=1 };
#endif
static Point points[POOL_VERTICES];
static uint32_t bands[POOL_FACES];

static DMA_ATTR uint8_t buffers[2][BAND_BYTES*BUFFER_SCALE];
_Static_assert(TANK_CAPACITY*2048<=65536,"depth range per swimmer");
static uint16_t depth[WIDTH * BAND*BUFFER_SCALE];
static unsigned frame_buffer;

static inline int min(int a, int b) { return a < b ? a : b; }
static inline int max(int a, int b) { return a > b ? a : b; }
static inline int sn(int phase) { return sine_table[phase & 1023]; }
static inline int cs(int phase) { return sn(phase + 256); }
int32_t sine_mdeg(int angle) {
    int a = (angle % 360000 + 360000) % 360000;
    return sn((a * 1024 + 180000) / 360000);
}
static int phase(uint32_t ms, int rate) { return (uint64_t)ms * rate * 1024 / 1000000 % 1024; }
typedef struct {
    const Fish *fish;
    int angle, brightness, cx, cy, scale, pitch, depth_base, vertex, face;
    int bend, lead, trail, effort, jaw, species;
    bool swimming;
    uint32_t time, visible, clock, dna;
} Draw;
// Integrate rotated 16-pixel spine segments once per turning animal. The
// cross-sections follow the tangent, preserving length and body thickness.
typedef struct {
    int x, z, s, c;
} Joint;
static void curve_spine(Joint *joint, const Draw *draw, int wave, int amplitude) {
    joint[0] = (Joint){0, 0, 0, 16384};
    for (int side = -1; side <= 1; side += 2) {
        int strength = side < 0 ? -draw->lead : draw->trail;
        for (int j = 1; j <= 10; j++) {
            Joint *p = joint + j * side, *prev = p - side;
            int phase = strength * min(j, 5) / 5;
            // A travelling wave of tangent angles keeps the backbone length
            // constant. Small head counter-motion, progressively freer tail.
            int gain = side < 0 ? -min(j, 4) : min(32, j * j + 2 * j);
            phase += (gain * amplitude * sn(wave - side * j * 47)) >> 18;
            p->s = sn(phase);
            p->c = cs(phase);
            p->x = prev->x + side * ((prev->c + p->c + 64) >> 7);
            p->z = prev->z + side * ((prev->s + p->s + 64) >> 7);
        }
    }
}
// Mouth anchors in source mesh pixels. The jellyfish draws food under its bell.
static const int8_t mouth[SPECIES][2] = {
    {-125,8},{-115,5},{-105,8},{0,32},{-113,6},{-121,15},{-118,-6},
    {-122,6},{-127,-2},{-83,-49},{-100,6},{-113,0},{-126,16}
};
void mouth_position(const FishInstance *f, int jaw, int *x, int *y) {
    int k=f->species;
    int forward=mouth[k][0]-(k==3?0:jaw*12/256);
    int vertical=mouth[k][1]+(k==3?10:4)*jaw/256;
    int pitch=f->pitch;
    int px=forward-(vertical*pitch/16384)-(forward*pitch/16384)*pitch/32768;
    int py=vertical+forward*pitch/16384;
    *x=(f->x+(px*f->scale*sine_mdeg(f->yaw+90000)/16384))/UNIT;
    *y=(f->y+py*f->scale)/UNIT;
}
// The second atlas strip runs from upper to lower tail rays (U) and
// from the attached base to the free edge (V). Shape the free edge only.
static inline void shape_tail(const Fish *fish,const Vertex *v,int style,int wave,
                              int *x,int *y,int *z) {
    int t=v->v-FIN_ROW; // 0..63
    if (!t) return;
    int ray=2*(v->u-64)-63;
    int edge=ray*ray;
    int span=*x-fish->tail_root;
    bool fan=fish->motion==HALFMOON;
    bool veil=fish->motion==VEIL;
    // Round the rim continuously across the rays, retaining each species' outline.
    switch (style) {
    case 1:
        *x+=span/5+(160-edge*244/3969-(fan?0:edge*edge/110000))*t/63;
        *y+=*y*t*(fan?10:39)/6300;
        break;
    case 2:
        *x-=span*(fan?26-edge*25/3969:23+edge*26/3969)/100;
        *y-=*y*t*(fan?2:23)/6300;
        break;
    case 3: {
        // A shallow, swept notch with a longer lower lobe.
        int lobe=(16384-cs(ray*(fan?9:5)))/2;
        int extra=(veil?9:fan?16:21)*lobe/1024+ray;
        *x+=span*2/5+extra*t*t/3969;
        *y+=*y*t*(fan?3:16)/6300;
        break;
    }
    default: return;
    }
    // The wave travels outwards and across the fin. Keep the root and its
    // tangent fixed. Halfmoon and veil already have a secondary flutter.
    int lag=wave-(fish->tail_root+528)/12-t*(style==3?3:2)+ray;
    int flex=t*t*(style==3?12:style==1?8:4)*16/3969;
    if (fan || veil) flex/=2;
    *z+=(flex*sn(lag))>>14;
    *y+=(flex*cs(lag))>>16;
    *x-=(flex*(16384-cs(2*lag)))>>17;
}
static void project(const Draw *draw) {
    const Fish *fish = draw->fish;
    int angle = draw->angle, brightness = draw->brightness;
    uint32_t ms = draw->time;
    int sy = sine_mdeg(angle), cy = sine_mdeg(angle + 90000);
    int style=(draw->dna>>12)&3;
    int length_pct=(int[]){0,20,-20,40}[style];
    int wave = phase(ms, fish->tail_rate), flap = phase(ms, fish->fin_rate);
    uint32_t clock = draw->scale == UNIT ? ms : draw->clock;
    int breathe = sn(phase(clock, fish->breath_rate)), float_t = phase(clock, 210);
    int amplitude = draw->scale == UNIT ? 38 : min(46, draw->effort / 3 + 3);
    int pitch = sn(float_t + 200) * 572 >> 14, bob = sn(float_t) * 80 >> 14;
    int swim = sn(phase(ms, 135)) * 440 >> 14;
    // Keep long streamers in the preview throughout the turn. Use a
    // fixed local offset rather than fitting the bounding box every frame.
    if (style==3 && fish->tail_root && draw->scale==UNIT) {
        int shift=fish->motion==VEIL?44:24;
        swim=swim/3+shift*16*cy/16384;
    }
    pitch += draw->pitch;
    Joint spine[21];
    bool curved = (draw->swimming || draw->scale != UNIT) && fish->motion != JELLY && fish->motion != TURTLE &&
                  fish->motion != SEAHORSE;
    // Fade the showcase spine into the resting tail stroke at the same phase.
    int weight = draw->swimming ? min(256, draw->effort * 256 / 152) : 256;
    int idle = curved ? 256 - weight : 256;
    if (curved) {
        int stroke = draw->swimming ? 38 : min(38, draw->effort / 4);
        if (fish->motion == FAN_WING || fish->motion == GURNARD)
            stroke = stroke * 2 / 3;
        if (fish->motion == HALFMOON)
            stroke = stroke * 3 / 4;
        int follow = min(256, 2 * (abs(draw->lead) + abs(draw->trail)));
        curve_spine(spine + 10, draw, wave, stroke * (256 - follow) / 256);
        // No extra vertical oscillator during forward travel.
        if (draw->swimming) {
            bob = bob * idle / 256;
            pitch = draw->pitch + (pitch - draw->pitch) * (256 - 3 * weight / 4) / 256;
        } else {
            bob = bob * max(0, 100 - draw->effort) / 150;
            pitch = draw->pitch + (pitch - draw->pitch) / 4;
        }
    }
    for (int i = 0; i < fish->vertices; i++) {
        const Vertex *v = fish->points + i;
        int x = v->x, y = v->y, z = v->z, side = z < 0 ? -1 : 1;
        // Scale only the caudal fan around its attachment, before bending
        // the spine. The root rings remain embedded at every tail length.
        if (length_pct && fish->tail_root && v->u>=64 && v->u<128 &&
            v->v>=FIN_ROW && v->v<EYE_ROW)
            shape_tail(fish,v,style,wave,&x,&y,&z);
        if (length_pct && fish->stretch) {
            const Stretch *s=fish->stretch+i;
            x+=s->x*16*length_pct/100;
            y+=s->y*16*length_pct/100;
            z+=s->z*16*length_pct/100;
        }
        if (draw->jaw) {
            // Extend the snout and separate the two lips, tapering behind the jaw.
            int k=draw->species, open=draw->jaw;
            if (fish->motion==JELLY) {
                y+=open*10/16;
                x-=x*open/4096;
            } else {
                int reach=max(0,min(512,512+mouth[k][0]*16-x));
                int gape=open*reach/512;
                int lip=max(-16,min(16,y-mouth[k][1]*16));
                x-=gape*9/16;
                y+=gape*(lip+6)/32;
                z+=z*gape/2048;
            }
        }
        int beat = wave - (x + 528) / 12;
        int nx = v->nx, ny = v->ny, nz = v->nz;
        switch (fish->motion) {
        case JELLY: {
            // Tentacles start at y=-30 px. Keep the bell and the root rings fixed.
            if (v->gill && v->flap) y+=(y+30*16)*length_pct/100;
            int pulse = sn(wave);
            x += x * pulse >> 17;
            z += z * pulse >> 17;
            y -= (y + 480) * pulse >> 18;
            x += v->flap * sn(wave - y / 5) >> 13;
            z += v->flap * cs(wave - y / 5) >> 14;
            break;
        }
        case TURTLE:
            if (v->gill) {
                // Keep each paddle on one stroke phase even where its tip crosses x=0.
                bool fore = v->gill == 255;
                int stroke = flap + (fore ? 0 : 220) - v->flap / (fore ? 2 : 4);
                y += v->flap * sn(stroke) >> (fore ? 13 : 15);
                x += v->flap * cs(stroke) >> (fore ? 14 : 15);
                if (fore) {
                    // The paddle's V coordinate spans the leading and trailing edges.
                    // Taper displacement to zero at the joint and the pointed tip.
                    int taper = v->flap * (255 - v->flap) >> 7;
                    int twist = taper * cs(stroke) >> 14;
                    y += (v->v - 103) * twist >> 5;
                    nx -= ny * twist >> 10;
                    int drop = 8192 + sn(stroke);
                    z -= side * ((v->flap * (drop * drop >> 14)) >> 16);
                } else {
                    z -= side * ((v->flap * sn(stroke)) >> 15);
                }
            } else if (x < -1350) {
                y += (x + 1350) * breathe >> 18;
            }
            break;
        case SEAHORSE:
            if (v->flap && v->u >= 128) {
                int stroke = flap - y / 5;
                z += side * ((v->flap * sn(stroke)) >> 15);
                x += v->flap * cs(stroke) >> 15;
            } else if (v->flap) {
                z += v->flap * sn(flap - y) >> 15;
            }
            if (y > 640) {
                int curl = wave - y / 8;
                x += (y - 640) * sn(curl) >> 17;
                y += (y - 640) * cs(curl) >> 18;
            }
            break;
        default:
            if (fish->motion == GURNARD && v->flap) {
                // Sweep both membranes about their roots, keeping the two sides symmetric.
                int spread = flap - v->flap / 2;
                int reach = abs(z) - 400;
                int swing = sn(spread) >> 3;
                y += (reach * swing) >> 14;
                z -= side * (((y - 160) * swing) >> 14);
                x += (v->flap * cs(spread)) >> 15;
                break;
            }
            if (fish->motion == FAN_WING && v->flap) {
                int sweep = flap - (v->v - FIN_ROW) * 2 - v->u * 3;
                y += v->flap * sn(sweep) >> 15;
                z += side * ((v->flap * cs(sweep)) >> 15);
                x -= v->flap * cs(sweep) >> 15;
                break;
            }
            if (fish->motion == HALFMOON && v->v >= FIN_ROW && v->v < EYE_ROW) {
                int reach = v->v - FIN_ROW;
                int ripple = beat - 4 * reach + y / 8;
                int flutter = flap + 6 * v->u - 5 * reach;
                z += reach * (sn(ripple) + (sn(flutter) >> 2)) >> 13;
                y += reach * (cs(ripple) + (cs(flutter) >> 1)) >> 14;
                x += reach * sn(flutter) >> 15;
            }
            if (fish->motion == VEIL && v->v >= FIN_ROW && v->v < EYE_ROW) {
                int reach = v->v - FIN_ROW;
                int ripple = beat + y / 6 - 2 * reach;
                z += reach * sn(ripple) >> 12;
                y += reach * cs(ripple) >> 14;
            }
            if (idle) {
                z += (v->bend * sn(beat) * amplitude >> 18) * idle / 256;
                x -= (v->bend * (16384 - cs(beat * 2)) * ((amplitude + 2) / 10) >> 18) * idle / 256;
                nx -= ((v->nz * v->bend * sn(beat)) >> 24) * idle / 256;
            }
            z += side * ((v->gill * breathe + v->flap * sn(flap) * 10) >> 18);
            x -= (v->flap * sn(flap) * 5) >> 18;
            y += (v->flap * cs(flap) * 4) >> 18;
        }
        if (curved) {
            int ox = x, oz = z, onx = nx, onz = nz;
            int idx = max(-10, min(9, x >> 8)), t = x - idx * 256;
            const Joint *l = spine + 10 + idx, *r = l + 1;
            int s = l->s + (((r->s - l->s) * t) >> 8);
            int c = l->c + (((r->c - l->c) * t) >> 8);
            int center_x = l->x + (((r->x - l->x) * t) >> 8);
            int center_z = l->z + (((r->z - l->z) * t) >> 8);
            x = center_x - ((s * z) >> 14);
            z = center_z + ((c * z) >> 14);
            int normal_x = (nx * c - nz * s) >> 14;
            nz = (nx * s + nz * c) >> 14;
            nx = normal_x;
            if (idle) {
                x = ox + (x - ox) * weight / 256;
                z = oz + (z - oz) * weight / 256;
                nx = onx + (nx - onx) * weight / 256;
                nz = onz + (nz - onz) * weight / 256;
            }
        }
        if (draw->bend && fish->motion != JELLY) {
            // Bank toward the turn without bending a turtle shell or upright seahorse.
            int bank = draw->bend * (curved ? 6 : 4);
            int old_y = y;
            y -= z * bank >> 14;
            z += old_y * bank >> 14;
        }
        if (curved) {
            // Rotate the whole section with the climb, rather than shearing it.
            int old_x = x, cosine = 16384 - ((pitch * pitch) >> 15);
            x = (old_x * cosine - y * pitch) >> 14;
            y = (old_x * pitch + y * cosine) >> 14;
        } else
            y += x * pitch >> 14;
        int px = (x * cy + z * sy) >> 14, pz = (z * cy - x * sy) >> 14;
        // Weak perspective from a camera 900 pixels from the rotation axis.
        int scale = (14400 << 14) / (14400 - pz);
        Point *p = &points[draw->vertex + i];
        p->x = draw->cx + ((((px * scale) >> 14) * draw->scale) >> 8);
        p->y = draw->cy + (((bob + ((y * scale) >> 14)) * draw->scale) >> 8);
        // Leave room below the bell for the longest arms in the 320px preview.
        if (fish->motion==JELLY && draw->scale==UNIT && !draw->swimming && length_pct>0)
            p->y-=length_pct*8;
        p->z = draw->depth_base + pz;
        if (draw->scale == UNIT)
            p->x -= swim;
        else
            p->z = draw->depth_base + (pz >> 2);
        p->u = v->u;
        p->v = v->v;
        int lx = (nx * cy + nz * sy) >> 14, lz = (nz * cy - nx * sy) >> 14;
        int diffuse = (-lx * 40 - ny * 81 + lz * 89) >> 7;
        int spec = max(0, (-lx * 21 - ny * 47 + lz * 116) >> 7);
        int rim = max(0, 48 - lz);
        // Lift shadows and roll off highlights to keep the scale detail.
        int light = 175 + max(-40, diffuse) + min(45, rim);
        if (light > 216)
            light = 216 + (light - 216) / 2;
        light += max(0, spec - 113) * 3;
        // Shell occupies atlas rows 0..78. Keep its reflection broad and muted.
        if (fish->motion == TURTLE && v->v <= 78)
            light = 157 + max(-48, diffuse * 3 / 4) + min(10, rim / 3);
        else if (fish->motion == JELLY)
            light = 236 + (light >> 4);
        else if (v->v >= EYE_ROW)
            light = 256;
        else if (v->v >= FIN_ROW)
            light = 237 + (lz < 0 ? -lz : lz) / 7;
        if (draw->jaw && fish->motion!=JELLY) {
            int lip_x=v->x-mouth[draw->species][0]*16;
            int lip_y=abs(v->y-mouth[draw->species][1]*16);
            if (lip_x>=0 && lip_x<224 && lip_y<128)
                light-=light*draw->jaw*(128-lip_y)/40960;
        }
        p->light = min(256, light) * brightness >> 8;
    }
}

typedef struct {
    int x, z, u, v, l;
} Edge;
// Intersect a triangle edge with a scanline at the pixel center.
static inline Edge intersect(const Point *a, const Point *b, int y) {
    int f = ((y - a->y) << 15) / (b->y - a->y);
    return (Edge){a->x + (((b->x - a->x) * f) >> 15), a->z * 256 + (((b->z - a->z) * f) >> 7),
                  a->u * 65536 + (b->u - a->u) * f * 2, a->v * 65536 + (b->v - a->v) * f * 2,
                  a->light * 256 + (((b->light - a->light) * f) >> 7)};
}
static inline unsigned unpack565(unsigned pixel) {
    unsigned c=((pixel&0xf800)<<8)|((pixel&0x7e0)<<5)|((pixel&31)<<3);
    return c|((c>>5)&0x070007)|((c>>6)&0x0300);
}
#ifdef _WIN32
static inline unsigned mix_rgb(unsigned a,unsigned b,unsigned t) {
    unsigned rb=((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8;
    unsigned g=((a&0xff00)*(256-t)+(b&0xff00)*t)>>8;
    return (rb&0xff00ff)|(g&0xff00);
}
// Interpolate in RGB, never across two different strips of the fin atlas.
static inline unsigned sample_texture(const uint16_t *tex,int u,int v) {
    int x=max(0,u-32768), y=max(0,v-32768);
    int col=x>>16, row=y>>16;
    int right=col<255 && (row<FIN_ROW || (col&63)!=63);
    int bottom=(row==127 || row==191 || row==255)?0:STRIDE;
    const uint16_t *p=tex+row*STRIDE+col;
    unsigned fx=(x>>8)&255,fy=(y>>8)&255;
    unsigned a=mix_rgb(unpack565(p[0]),unpack565(p[right]),fx);
    unsigned b=mix_rgb(unpack565(p[bottom]),unpack565(p[bottom+right]),fx);
    return mix_rgb(a,b,fy);
}
#endif
// Separate texture contrast from pigment. A saturated blue scale can be
// bright even though its green-weighted luminance is relatively low.
typedef struct { unsigned gain, highlight; } Shade;
static inline Shade pigment_shade(unsigned r,unsigned g,unsigned b) {
    unsigned peak=max(r,max(g,b));
    unsigned value=min(255,(int)((r+2*g+b+4*peak+4)>>3));
    unsigned mid=min(192,(int)value);
    unsigned gain=(mid*(768-mid)+216)/432;
    // Ease toward neutral only at highlights, retaining dark pattern edges.
    unsigned high=max(0,(int)value-144);
    unsigned highlight=(high*high+32)/64;
    return (Shade){(gain*(256-highlight)+128)>>8,highlight};
}
// Identify pale bands in the unlit atlas, not in the moving shadow.
enum PigmentPattern { PLAIN_PIGMENT, PALE_BANDS, LION, ZEBRA };
static inline enum PigmentPattern pattern_for(const Fish *model) {
    if (model->texture==models[5].texture) return ZEBRA;
    if (model->texture==models[11].texture) return LION;
    if (model->texture==models[1].texture || model->texture==models[12].texture) return PALE_BANDS;
    return PLAIN_PIGMENT;
}
static inline unsigned pigment_mask(unsigned tex,enum PigmentPattern pattern) {
    int r=tex>>16,g=(tex>>8)&255,b=tex&255;
    int low=min(r,min(g,b));
    if (pattern==LION) return min(256,max(0,(145-g)*4));
    if (pattern==ZEBRA) return min(256,max(0,(142-low)*4));
    if (pattern==PALE_BANDS) return min(256,max(0,(167-low)*4));
    // Preserve neutral whites without treating luminous coloured fins as white.
    int spread=max(r,max(g,b))-low;
    return min(256,max(0,(212-low)*6)+max(0,spread-20)*9);
}
static inline unsigned tinted(unsigned base,Shade shade,unsigned tone,unsigned shift) {
    if (!tone) return min(255u,base);
    // Round once so a fully saturated channel never wraps at 256.
    return (((tone>>shift)&255)*shade.gain+255*shade.highlight+128)>>8;
}
static inline unsigned gradient_channel(unsigned base,Shade shade,unsigned body,unsigned tip,
                                        unsigned shift,unsigned weight) {
    unsigned a=tinted(base,shade,body,shift);
    if (!weight) return a;
    unsigned b=tinted(base,shade,tip,shift);
    return (a*(256-weight)+b*weight+128)>>8;
}
static inline void span(Edge a, Edge b, int row, int lo, int hi, const Fish *model, uint8_t *rgb,
                        bool fin,uint32_t dna) {
    if (a.x > b.x) {
        Edge swap = a;
        a = b;
        b = swap;
    }
    int start = max(lo, (a.x + 7) >> 4), end = min(hi, (b.x + 7) >> 4);
    if (start >= end)
        return;
    int w = b.x - a.x;
    int du = (b.u - a.u) * 16 / w, dv = (b.v - a.v) * 16 / w;
    int dz = (b.z - a.z) * 16 / w, dl = (b.l - a.l) * 16 / w;
    int offset = start * 16 + 8 - a.x;
    int u = a.u + ((offset * du) >> 4) + 32768, v = a.v + ((offset * dv) >> 4) + 32768;
    int z = a.z + ((offset * dz) >> 4), l = a.l + ((offset * dl) >> 4);
    int index = row * (hi - lo) + start - lo;
    uint8_t *dst = rgb + index * 3;
    uint16_t *d = depth + index;
    enum PigmentPattern pattern=(dna&63u)?pattern_for(model):PLAIN_PIGMENT;
    for (int x = start; x < end; x++, u += du, v += dv, z += dz, l += dl, dst += 3, d++) {
        if ((z >> 8) <= *d)
            continue;
#ifndef ESP_PLATFORM
        assert((u >> 16) >= 0 && (u >> 16) < STRIDE);
        assert((v >> 16) >= 0 && (v >> 16) < 256);
#endif
#ifdef _WIN32
        unsigned c=sample_texture(model->texture,u,v);
#else
        unsigned c=unpack565(model->texture[(v>>16)*STRIDE+(u>>16)]);
#endif
        *d = z >> 8;
        unsigned light = l >> 8;
        unsigned r = ((c >> 16) & 255) * light >> 8, g = ((c >> 8) & 255) * light >> 8,
                 blue = (c & 255) * light >> 8;
        if ((dna&63u) && (v>>16)<EYE_ROW) {
            static const unsigned palette[]={0,0x56deff,0xff8877,0xffd358,0x8af2ae,0xbb91ff,0xff93ce,0xe0eeff};
            unsigned body=palette[dna&7],tip=palette[(dna>>3)&7],weight=0;
            bool tentacle=model->motion==JELLY && (v>>16)>96;
            // Turtle skin spans V=81..125. The head ends at U=74,
            // paddles run from 126 to 196 and the tail from 200 to 250.
            bool paddle=model->motion==TURTLE && (v>>16)>=81 && (u>>16)>=126;
            if (body!=tip && paddle) {
                int start=(u>>16)>=200?200:126;
                int width=start==200?15:21;
                unsigned t=(unsigned)max(0,min(256,(u-32768-(start<<16))/(width*256)));
                weight=(t*t*(768-2*t)+32768)>>16;
            } else if (body!=tip && tentacle) {
                // U spans 0..240 on every arm. Blend only at the first 15%.
                enum { ROOT_BLEND=36 };
                unsigned t=(unsigned)max(0,min(256,(u-32768)/(ROOT_BLEND*256)));
                weight=(t*t*(768-2*t)+32768)>>16;
            } else if (body!=tip && (v>>16)>=FIN_ROW) {
                // Fin UV runs from root to tip. Undo nearest-texel bias, then
                // smoothstep in Q8 so a rotating or flexing fin keeps its color.
                int reach=v-32768-(FIN_ROW<<16);
                unsigned t=(unsigned)max(0,min(256,reach/(63*256)));
                weight=(t*t*(768-2*t)+32768)>>16;
            }
            // Bright jelly fibers are translucent tissue, not white markings.
            unsigned mask=tentacle?256:pigment_mask(c,pattern);
            if (mask) {
                Shade shade=pigment_shade(r,g,blue);
                if (pattern==ZEBRA || pattern==LION) {
                    // Dark bands carry the new pigment. Relight them with the
                    // original surface lighting, including the fin translucency.
                    int peak=max(c>>16,max((c>>8)&255,c&255));
                    int reflectance=pattern==ZEBRA?min(246,144+peak):min(248,95+peak*3/4);
                    shade.gain=min(256,(reflectance*(int)light+128)>>8);
                    shade.highlight=0;
                }
                unsigned inv=256-mask;
                r=(r*inv+mask*gradient_channel(r,shade,body,tip,16,weight)+128)>>8;
                g=(g*inv+mask*gradient_channel(g,shade,body,tip,8,weight)+128)>>8;
                blue=(blue*inv+mask*gradient_channel(blue,shade,body,tip,0,weight)+128)>>8;
            }
        }
        if (fin) {
            unsigned alpha = model->motion == JELLY ? 177 : ((u >> 16) / 64 == 2 ? 207 : 235);
            if (model->motion == HALFMOON)
                alpha = ((u >> 16) / 64 == 2 ? 185 : 247) - ((v >> 16) - FIN_ROW) / 2;
            unsigned inv = 256 - alpha;
            r = (r * alpha + dst[0] * inv) >> 8;
            g = (g * alpha + dst[1] * inv) >> 8;
            blue = (blue * alpha + dst[2] * inv) >> 8;
        }
        dst[0] = r;
        dst[1] = g;
        dst[2] = blue;
    }
}
static void triangle(const Point *a, const Point *b, const Point *c, int top, int bottom, Range box,
                     const Fish *model, uint8_t *rgb, bool fin,uint32_t dna) {
    const Point *tmp;
    if (a->y > b->y) {
        tmp = a;
        a = b;
        b = tmp;
    }
    if (b->y > c->y) {
        tmp = b;
        b = c;
        c = tmp;
    }
    if (a->y > b->y) {
        tmp = a;
        a = b;
        b = tmp;
    }
    int y0 = max(top, (a->y + 7) >> 4), y1 = min(bottom, (c->y + 7) >> 4);
    for (int y = y0; y < y1; y++) {
        int sample = y * 16 + 8;
        Edge left = intersect(a, c, sample);
        Edge right = sample < b->y ? intersect(a, b, sample) : intersect(b, c, sample);
        span(left, right, y - top, box.left, box.right, model, rgb, fin,dna);
    }
}
// Each bit is a 16-pixel column in one 12-line DMA band.
static uint32_t previous[BANDS];
static bool was_tank;
void reset_damage(void) {
    memset(previous, 0, sizeof previous);
    was_tank = false;
}
static void scene(Draw *list, int count, bool tank, int pixels, WriteBand write) {
    uint32_t *history=previous;
#ifdef _WIN32
    // The simulator keeps a separate, persistent tank surface during previews.
    static uint32_t desktop_previous[BANDS];
    if (pixels==2) history=desktop_previous;
#endif
    uint32_t dirty[BANDS] = {0};
    int vertices = 0, faces = 0;
    for (int n = 0; n < count; n++) {
        Draw *d = list + n;
        const Fish *m = d->fish;
        d->vertex = vertices;
        d->face = faces;
        vertices += m->vertices;
        faces += m->triangles;
        assert(vertices <= POOL_VERTICES && faces <= POOL_FACES);
        project(d);
        const Point *base = points + d->vertex;
        for (int i = 0; i < m->triangles; i++) {
            const Face *f = m->faces + i;
            const Point *a = base + f->a, *b = base + f->b, *c = base + f->c;
            uint32_t mask = 0;
            bands[d->face + i] = 0;
            if (i < m->opaque && (b->x - a->x) * (c->y - a->y) <= (b->y - a->y) * (c->x - a->x))
                continue;
            int left = max(0, min(a->x, min(b->x, c->x)) >> 8);
            int right = min(WIDTH / 16 - 1, max(a->x, max(b->x, c->x)) >> 8);
            if (left > right)
                continue;
            uint32_t columns = (2u << right) - (1u << left);
            int first = max(0, min(a->y, min(b->y, c->y)) / (16 * BAND));
            int end = min(BANDS - 1, max(a->y, max(b->y, c->y)) / (16 * BAND));
            for (int j = first; j <= end; j++) {
                dirty[j] |= columns;
                mask |= 1u << j;
            }
            bands[d->face + i] = mask;
            d->visible |= mask;
        }
    }
    // Keep tile coverage in world coordinates, then rasterize at native resolution.
    if (pixels==2) {
        for (int i=0;i<vertices;i++) {
            points[i].x*=2;
            points[i].y*=2;
        }
    }
    for (int j = 0; j < BANDS; j++) {
        uint32_t columns = history[j] | dirty[j];
        history[j] = dirty[j];
        // Erase the single-fish label once on entry.
        if (pixels==1 && tank && !was_tank && (j + 1) * BAND > 282)
            columns |= 0x3fff00;
        while (columns) {
            int left = __builtin_ctz(columns), right = left + 1;
            while (columns & (1u << right))
                right++;
            columns &= ~((1u << right) - 1);
            Range box = {16 * pixels * left, 16 * pixels * right};
            int top = j * BAND, h = min(BAND, HEIGHT - top), w = box.right - box.left;
            top*=pixels;
            h*=pixels;
            uint8_t *rgb = buffers[frame_buffer++ & 1];
            memset(depth, 0, w * h * sizeof *depth);
            memset(rgb, 0, w * h * 3);
            for (int n = 0; n < count; n++) {
                const Draw *d = list + n;
                if (!(d->visible & (1u << j)))
                    continue;
                const Fish *m = d->fish;
                const Point *base = points + d->vertex;
                for (int i = 0; i < m->triangles; i++) {
                    if (!(bands[d->face + i] & (1u << j)))
                        continue;
                    const Face *f = m->faces + i;
                    triangle(base + f->a, base + f->b, base + f->c, top, top + h, box, m, rgb,
                             i >= m->opaque,d->dna);
                }
            }
            write(box.left, top, w, h, rgb);
        }
    }
    if (pixels==1) was_tank = tank;
}

void render_aquarium(const Aquarium *tank, WriteBand write) {
    render_feeding(tank,NULL,write);
}
static void render_tank(const Aquarium *tank,const int *jaw,int pixels,const uint32_t *dna,WriteBand write) {
    Draw list[TANK_CAPACITY];
    int count = 0;
    for (int i = 0; i < tank->count; i++) {
        const FishInstance *f = tank->fish + i;
        int x = (f->x - tank->camera.x) >> 4, y = (f->y - tank->camera.y) >> 4;
        int r = (f->radius + 12) * 16;
        if (x < -r || x > WIDTH * 16 + r || y < -r || y > HEIGHT * 16 + r)
            continue;
        int n = count++;
        while (n && list[n - 1].depth_base > f->z) {
            list[n] = list[n - 1];
            n--;
        }
        int open=jaw ? jaw[i] : 0;
        if (open && f->species!=3)
            x-=3*open*f->scale/4096*sine_mdeg(f->yaw+90000)/16384;
        list[n] = (Draw){.fish = (pixels==2 ? models : tank_models) + f->species,
                         .species = f->species, .jaw = open, .dna=dna?dna[i]:0,
                         .cx = x,
                         .cy = y,
                         .time = f->animation,
                         .clock = f->clock,
                         .bend = f->bend,
                         .lead = f->lead,
                         .trail = f->trail,
                         .effort = f->effort,
                         .scale = f->scale,
                         .angle = f->yaw,
                         .pitch = f->pitch,
                         .brightness = 245 + f->z / 5500,
                         .depth_base = f->z};
    }
    // Far to near for alpha blending. Keep separate depth intervals for each swimmer.
    for (int n = 0; n < count; n++)
        list[n].depth_base = 1024 + 2048 * n;
    scene(list,count,true,pixels,write);
}
void render_feeding(const Aquarium *tank,const int *jaw,WriteBand write) {
    render_tank(tank,jaw,1,NULL,write);
}
#ifdef _WIN32
void render_desktop(const Aquarium *tank,const int *jaw,WriteBand write) {
    render_tank(tank,jaw,2,NULL,write);
}
void tank_variants(const Aquarium *tank,const int *jaw,const uint32_t *dna,WriteBand write) {
    render_tank(tank,jaw,2,dna,write);
}
#endif

// Use the detailed showcase mesh with the aquarium spine and fin animation.
void render_swimmer(const FishInstance *pose, WriteBand write) {
    swim_variant(pose,0,write);
}
void swim_variant(const FishInstance *pose,uint32_t dna,WriteBand write) {
    Draw one = {.dna=dna,.fish = models + pose->species, .swimming = true,
                .angle = pose->yaw, .time = pose->animation, .clock = pose->clock,
                .bend = pose->bend, .lead = pose->lead, .trail = pose->trail,
                .effort = pose->effort, .pitch = pose->pitch,
                .brightness = 256, .scale = UNIT, .cx = WIDTH * 8,
                .cy = HEIGHT * 8, .depth_base = 4096};
    scene(&one, 1, false, 1, write);
}

void render_fish(int species, int angle, uint32_t ms, int brightness, WriteBand write) {
    render_variant(species,angle,ms,brightness,0,write);
}
void render_variant(int species,int angle,uint32_t ms,int brightness,uint32_t dna,WriteBand write) {
    assert(species >= 0 && species < SPECIES);
    const uint8_t *entry = catalog + offsets[species];
    Draw one = {.dna=dna,.fish = models + species,
                .angle = angle,
                .time = ms,
                .brightness = brightness,
                .scale = UNIT,
                .cx = WIDTH * 8,
                .cy = HEIGHT * 8,
                .depth_base = 4096};
    scene(&one, 1, false, 1, write);
    for (int y = 0; y < 28; y += BAND) {
        int rows = min(BAND, 28 - y);
        uint8_t *rgb = buffers[frame_buffer++ & 1];
        for (int i = 0; i < rows * 208; i++) {
            int alpha = entry[y * 208 + i] * brightness;
            for (int k = 0; k < 3; k++)
                rgb[3 * i + k] = alpha * 230 >> 16;
        }
        write(136, 282 + y, 208, rows, rgb);
    }
}
