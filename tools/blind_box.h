#pragma once
// Orthographic view of a three-piece case. For a column of parallel rays,
// the horizontal cross section of each chamfered prism is shared.
static DWORD case_badge(float u,float v,float light,float glint,int face) {
    float a=fabsf(u),b=fabsf(v),d=u*u+v*v;
    COLORREF gold=RGB(255,192,76),ink=RGB(23,20,64);
    COLORREF color=RGB(85,55,172);
    if (a>61 || b>54) color=RGB(42,32,98);
    if ((a>57 && a<60) || (b>50 && b<53) || (a+b>94 && a+b<98)) color=gold;
    if (a<11) color=RGB(227,146,46);
    if (a<7) color=gold;
    if (fabsf(a-47)+fabsf(b-39)*.72f<5) color=RGB(166,253,255);
    if (d<43*43) color=ink;
    if (d<40*40) color=gold;
    if (d<37*37) color=RGB(44,25,96);
    if (d<33*33) {
        color=RGB(35,49,117);
        if (face%2==0) {
            float y=v+10,arc=u*u+y*y;
            bool hook=arc<16*16 && arc>7*7 && (y<=0 || u>0);
            bool stem=(fabsf(u+.78f*v-4)<5 && v>=-3 && v<8);
            if (hook || stem || u*u+(v-18)*(v-18)<27)
                return bait_shade(RGB(255,226,121),.90f+.22f*light,glint+12);
        } else {
            if ((u+5)*(u+5)*.55f+v*v<148 || (u>9 && u<24 && b<(u-8)*.77f))
                color=RGB(100,244,227);
            if ((u+12)*(u+12)+(v+2)*(v+2)<8) color=ink;
            if ((u+21)*(u+21)+(v+15)*(v+15)<10) color=RGB(168,244,255);
        }
    }
    return bait_shade(color,light,glint);
}
static void draw_blind_box(DWORD pixels[][960],int cx,uint32_t ms,float scale,float open) {
    static const struct { float top,bottom,r; } parts[]={
        // Paint the lower ledge first so only its exposed lip remains.
        {73,82,84},{-54,73,81},{-84,-51,87}
    };
    float phase=ms*(6.2831853f/12000.f);
    float yaw=phase+.48f,tilt=.255f+.035f*sinf(phase*2);
    float sy=sinf(yaw),cy=cosf(yaw),st=sinf(tilt),ct=cosf(tilt);
    int middle=143+(int)lroundf(5*sinf(phase*3)+31*open);
    float nx[8],nz[8];
    for (int i=0;i<8;i++) {
        float angle=yaw+i*.78539816f;
        nx[i]=sinf(angle); nz[i]=cosf(angle);
    }
    int radius=(int)ceilf(124*scale);
    for (int x=max(-radius,-cx);x<=min(radius,959-cx);x++) {
        float u=x/scale;
        for (int k=0;k<3;k++) {
            float r=parts[k].r,top=parts[k].top,bottom=parts[k].bottom;
            float front=1000,back=-1000;
            int side=0;
            for (int i=0;i<8;i++) {
                float bound=(i%2?(2*r-10)*.70710678f:r)-nx[i]*u;
                if (fabsf(nz[i])<.00001f) {
                    if (bound<0) { back=2000; break; }
                } else {
                    float z=bound/nz[i];
                    if (nz[i]<0) back=max(back,z);
                    else if (z<front) { front=z; side=i; }
                }
            }
            if (back>=front) continue;
            float s=u*nz[side]-front*nx[side];
            float light=.54f+.54f*max(0.f,nz[side]*.85f-nx[side]*.53f);
            float shine=55*powf(max(0.f,nz[side]*.96f-nx[side]*.28f),24.f);
            int origin=middle-(k==2?(int)lroundf(54*open):0);
            int y0=(int)ceilf((top*ct+back*st)*scale);
            int y1=(int)ceilf((bottom*ct+front*st)*scale);
            for (int y=y0;y<y1;y++) {
                float h=(y/scale-front*st)/ct;
                COLORREF gold=RGB(255,196,79),color=gold;
                float gain=light,glint=shine;
                if (h<top) {
                    float z=(y/scale-top*ct)/st;
                    float a=fabsf(u*cy-z*sy),b=fabsf(u*sy+z*cy);
                    float edge=r-max(a,b);
                    if (edge>4 && min(a,b)>11) color=RGB(124,84,217);
                    if (edge>9 && edge<12) color=RGB(198,171,255);
                    if (a+b<31) color=RGB(32,31,93);
                    if (a+b<24) color=RGB(97,246,237);
                    if (k==0) color=gold;
                    gain=1.08f-u*.0018f;
                    glint=14;
                    if (k==1 && edge>5) {
                        color=RGB(71,229,244);
                        glint=20+open*(38+78*min(1.f,edge/50.f));
                    }
                } else if (side%2) {
                    gain+=.12f;
                } else if (k==1) {
                    pixels[origin+y][cx+x]=case_badge(s,h-10,light*(1.f-h*.003f),shine,side/2);
                    continue;
                } else if (k==2) {
                    if (h>top+4 && h<bottom-6 && fabsf(s)>11) color=RGB(105,66,198);
                    if (h>bottom-3) color=RGB(50,24,83);
                    if (fabsf(s)+fabsf(h+67)<10) color=RGB(116,255,246);
                } else if (h>bottom-3) color=RGB(117,59,23);
                pixels[origin+y][cx+x]=bait_shade(color,gain,glint);
            }
            // Light spills between the lifted cap and the body.
            if (k==1 && open>0) {
                int start=middle+y0;
                for (int v=1;v<=(int)(open*53);v++) {
                    DWORD *p=&pixels[start-v][cx+x];
                    int beam=(int)((open-v/54.f)*(160+50*cosf(u*.21f+phase*9)));
                    *p=(min(255,(int)(*p>>16)+beam/2)<<16) |
                       (min(255,(int)((*p>>8)&255)+beam)<<8) | min(255,(int)(*p&255)+beam);
                }
            }
        }
    }
}
