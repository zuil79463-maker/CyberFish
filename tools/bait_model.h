#pragma once
// A single revolved food tin. Intersect each view ray with the lid, neck,
// enamel body and foot in local space, then shade the nearest surface.
static const COLORREF bait_color[] = {RGB(30,139,255), RGB(164,78,255), RGB(252,57,76)};
static const int bait_price[] = {1,10,20};
static DWORD bait_shade(COLORREF c, float gain, float shine) {
    int r = (int)(GetRValue(c)*gain+shine);
    int g = (int)(GetGValue(c)*gain+shine);
    int b = (int)(GetBValue(c)*gain+shine);
    return (min(255,r)<<16) | (min(255,g)<<8) | min(255,b);
}

static void draw_bait_model(DWORD pixels[][960], int cx, int tier, uint32_t ms) {
    enum { LID, RIM, NECK, BODY, FOOT };
    static const struct { int top, bottom, radius; } parts[] = {
        {-98,-73,78}, {-73,-67,77}, {-67,-59,67}, {-59,87,79}, {87,96,77}
    };
    float phase = ms * (6.2831853f/12000.f);
    float tilt = .23f+.06f*sinf(phase*2), roll = -.11f+.07f*cosf(phase*2);
    float st=sinf(tilt), ct=cosf(tilt), sr=sinf(roll), cr=cosf(roll);
    float yaw = .64f*sinf(phase*2), cs=cosf(yaw), sn=sinf(yaw);
    int cy=141+(int)lroundf(5.f*sinf(phase*3));
    COLORREF enamel=bait_color[tier], silver=RGB(181,216,232);
    for (int y=-128; y<=128; ++y) {
        for (int x=-112; x<=112; ++x) {
            if ((unsigned)(cx+x)>=960) continue;
            float u=x*cr+y*sr, v=y*cr-x*sr;
            float nearest=-1000, z=0, h=0;
            int part=-1;
            bool top=false;
            for (int i=LID; i<=FOOT; ++i) {
                float r=parts[i].radius, d=r*r-u*u;
                if (d<0) continue;
                float front=sqrtf(d), local_y=(v-front*st)/ct;
                if (local_y>parts[i].bottom) continue;
                bool cap=local_y<parts[i].top;
                if (cap) {
                    local_y=parts[i].top;
                    float depth=(v-local_y*ct)/st;
                    if (depth < -front) continue;
                    front=depth;
                }
                float distance=front*ct-local_y*st;
                if (distance>nearest) {
                    nearest=distance; part=i; z=front; h=local_y; top=cap;
                }
            }
            if (part<0) continue;
            float r=parts[part].radius, nx=u/r, nz=z/r;
            float light=.32f+.69f*max(0.f,.85f*nz-.53f*nx);
            float spec=powf(max(0.f,.95f*nz-.31f*nx),75.f);
            float edge=1.f-nz;
            float shine=42*spec+62*edge*edge*edge;
            COLORREF color=enamel;
            if (top) {
                float inset=r-sqrtf(u*u+z*z);
                color=inset<3 || (inset>8 && inset<10) ? silver : enamel;
                light=1.02f-.26f*nx;
                shine=26.f;
            } else if (part==LID) {
                float grip=cosf(64.f*(atan2f(u,z)-yaw));
                light*=.79f+.17f*grip;
                if (h < -95 || h > -76) color=silver;
            } else if (part!=BODY) {
                color=part==NECK ? RGB(32,58,82) : silver;
                shine+=70*spec;
            } else {
                float a=u*cs-z*sn, b=u*sn+z*cs;
                float t=h-11.f;
                if (h < -55 || h > 82) color=silver;
                else if (h < -46 || h > 73) light*=.52f;
                else if (h < -43 || h > 70) color=RGB(144,230,255);
                else if (b>0) {
                    // Enamel badge and a fish stamped onto the cylindrical label.
                    float d=a*a+t*t;
                    if (d < 46*46) color=RGB(207,244,255);
                    if (d < 43*43) color=RGB(14,37,61);
                    if (d < 39*39) { color=enamel; light*=.64f; }
                    bool fish=(a+6)*(a+6)*.41f+t*t<217 ||
                              (a>12 && a<31 && fabsf(t)<.84f*(a-10));
                    if (fish) { color=RGB(240,253,255); light+=.33f; }
                    if ((a+17)*(a+17)+(t+3)*(t+3)<10) color=RGB(9,34,58);
                    if ((a+32)*(a+32)+(t+19)*(t+19)<12 ||
                        (a+23)*(a+23)+(t+28)*(t+28)<6) color=RGB(211,250,255);
                }
                light*=1.f-.17f*(h+59)/146.f;
            }
            pixels[cy+y][cx+x]=bait_shade(color,light,shine);
        }
    }
}
