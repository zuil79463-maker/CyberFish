#define LAB_TEST
#include "fishlab.c"
static void click(HWND w,int x,int y) {
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(x,y));
}
static int bottom(void) {
    for (int y=HEIGHT-1;y>=0;y--) for (int x=0;x<WIDTH;x++)
        if (mesh[y][x]) return y;
    return -1;
}
static void check_pigments(void) {
    static DWORD natural[HEIGHT][WIDTH];
    const int kinds[]={5,11,1,12};
    for (int k=0;k<4;k++) {
        render(kinds[k],0,0,0);
        memcpy(natural,mesh,sizeof mesh);
        for (int tone=1;tone<=7;tone++) {
            render(kinds[k],0,0,tone|(tone<<3));
            int white=0,unchanged=0,dyed=0;
            for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) {
                DWORD src=natural[y][x],dst=mesh[y][x];
                int r=src>>16,g=(src>>8)&255,b=src&255;
                if (min(r,min(g,b))>=185) {
                    white++;
                    unchanged+=src==dst;
                }
                if (src && g<80 && src!=dst) dyed++;
            }
            assert(white>100 && unchanged*100>=white*95 && dyed>100);
            if (tone==2) printf("Species %d: %d/%d white pixels intact, %d dark pixels recolored\n",
                                kinds[k],unchanged,white,dyed);
        }
    }
    puts("PASS: light bands preserved and dark pigment changed across seven colors");
}
static void check_jelly(void) {
    static DWORD original[HEIGHT][WIDTH];
    render(3,0,800,1);
    memcpy(original,mesh,sizeof mesh);
    render(3,0,800,1|(2<<3));
    int changed=0;
    for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) {
        if (mesh[y][x]==original[y][x]) continue;
        assert(y>=90);
        if (y>=160) changed++;
    }
    assert(changed>100);
    // Amber bell and pearl arms should match solid pearl below the root,
    // including the upper half of the fine peripheral strands.
    render(3,0,800,7|(7<<3)|(3<<12));
    memcpy(original,mesh,sizeof mesh);
    render(3,0,800,3|(7<<3)|(3<<12));
    int outer=0,inner=0;
    for (int y=156;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) {
        if (!original[y][x]) continue;
        assert(mesh[y][x]==original[y][x]);
        if (y<206) {
            if (abs(x-240)>50) outer++;
            else inner++;
        }
    }
    assert(outer>20 && inner>100);
    for (int i=0;i<24;i++) {
        int end[4];
        for (int k=0;k<4;k++) {
            render(3,i*15000,i*149,k<<12);
            end[k]=bottom();
        }
        assert(end[2]<end[0] && end[0]<end[1] && end[1]<end[3] && end[3]<HEIGHT-1);
    }
    printf("PASS: jellyfish tentacle color (%d pixels) and length at 24 angles\n",changed);
}
// Test for a strip of background separating a caudal fin from the body.
static int widest_gap(void) {
    // Exclude isolated pixels from thin spines at the silhouette. A detached
    // tail leaves substantial visible geometry on both sides of the gap.
    int columns[WIDTH]={0},total=0;
    for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) if (mesh[y][x]) {
        columns[x]++;
        total++;
    }
    int gap=0,run=0,left=0;
    for (int x=0;x<WIDTH;x++) {
        left+=columns[x];
        if (columns[x]) run=0;
        else if (left>=32 && total-left>=32) { run++; gap=max(gap,run); }
    }
    return gap;
}
static void check_special_lengths(void) {
    static DWORD original[HEIGHT][WIDTH];
    render(8,0,800,0);
    memcpy(original,mesh,sizeof mesh);
    render(8,0,800,5<<3);
    int fore=0,hind=0,tail=0;
    for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) {
        if (mesh[y][x]==original[y][x]) continue;
        assert(y>120);
        if (x<WIDTH/2) fore++;
        else if (x<WIDTH/2+75) hind++;
        else tail++;
    }
    printf("Turtle pigment: fore %d hind %d tail %d\n",fore,hind,tail);
    assert(fore>100 && hind>50 && tail>10);
    for (int k=8;k<=9;k++) {
        assert(models[k].stretch && tank_models[k].stretch);
        for (int angle=0;angle<360;angle+=15) {
            for (int tail=0;tail<4;tail++) {
                render(k,angle*1000,angle*21,(5<<3)|(tail<<12));
                assert(!widest_gap() && bottom()<HEIGHT-1);
            }
        }
        int last=0;
        const int order[]={2,0,1,3};
        for (int i=0;i<4;i++) {
            render(k,0,800,order[i]<<12);
            int extent=bottom();
            if (k==8) {
                extent=0;
                for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++)
                    if (mesh[y][x]) extent=max(extent,x);
            }
            printf("Species %d length setting %d extent %d\n",k,order[i],extent);
            assert(extent>last);
            last=extent;
        }
    }
}
static void check_tails(void) {
    int tested=0,failures=0;
    for (int k=0;k<SPECIES;k++) {
        assert(models[k].tail_root==tank_models[k].tail_root);
        if (!models[k].tail_root) continue;
        int worst=0;
        int standard=0;
        int delta[]={0,0,0,0};
        int max_x=0,max_y=0;
        for (int i=0;i<36;i++) for (int tail=0;tail<4;tail++) {
            uint32_t dna=2|(1<<3)|(tail<<12);
            render(k,i*10000,i*117,dna);
            for (int y=0;y<HEIGHT;y++) for (int x=0;x<WIDTH;x++) {
                if (i==0) {
                    if (!tail) standard+=!!mesh[y][x];
                    else delta[tail]+=!!mesh[y][x];
                }
                if (mesh[y][x]) {
                    max_x=max(max_x,abs(x-WIDTH/2));
                    max_y=max(max_y,abs(y-HEIGHT/2));
                }
            }
            worst=max(worst,widest_gap());
            FishInstance pose={.species=k,.yaw=i*10000,.animation=i*117,
                .clock=i*117,.effort=140,.bend=(i%5-2)*32};
            memset(mesh,0,sizeof mesh);
            reset_damage();
            swim_variant(&pose,dna,band);
            worst=max(worst,widest_gap());
        }
        printf("Species %d: widest gap %d px\n",k,worst);
        for (int j=1;j<=3;j++) delta[j]=abs(delta[j]-standard);
        printf("Silhouette changes %d %d %d, extents %d %d\n",delta[1],delta[2],delta[3],max_x,max_y);
        assert(delta[1]>100 && delta[2]>100 && delta[3]>100);
        assert(max_x<196 && max_y<130);
        if (worst) failures++;
        tested++;
    }
    assert(tested==10 && !failures);
}
int main(void) {
    assert(init());
    check_special_lengths();
    check_tails();
    check_jelly();
    check_pigments();
    HWND w=create_window(GetModuleHandleW(NULL));
    assert(w);
    SendMessageW(w,WM_SIZE,0,MAKELPARAM(W,H));
    draw(800);
    FILE *f=fopen("build-host/lab-preview.bgra","wb");
    assert(f && fwrite(pixels,4,W*H,f)==W*H);
    fclose(f);
    click(w,735,220); click(w,930,333); click(w,1030,504);
    assert(genes()==(4|(2<<3)|(3<<12)));
    click(w,50,630);
    assert(look.kind==0 && look.body==4 && look.fin==2 && look.tail==3);
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(730,45));
    assert(press==COMPARE);
    draw(800);
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(730,45));
    assert(!press && genes()==(4|(2<<3)|(3<<12)));
    click(w,530,525);
    assert(look.spin);
    SendMessageW(w,WM_LBUTTONDOWN,0,MAKELPARAM(200,300));
    SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(410,300));
    SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(410,300));
    assert(!look.spin && look.angle==105000);
    click(w,870,40);
    assert(!genes() && !look.angle);
    click(w,1020,40);
    assert(genes());
    for (int k=0;k<SPECIES;k++) {
        click(w,62+1078*k/SPECIES,630);
        assert(look.kind==k);
        for (int i=0;i<256;i++) {
            choose(BODY+(i&7)); choose(FIN+((i>>3)&7)); choose(TAIL+(i>>6));
            assert(genes()==(uint32_t)((i&63)|((i>>6)<<12)));
            if (!(i%17)) draw(i*32);
        }
    }
    choose(KIND+3);
    choose(BODY+3);
    choose(FIN+7);
    choose(TAIL+3);
    draw(800);
    f=fopen("build-host/lab-jelly.bgra","wb");
    assert(f && fwrite(pixels,4,W*H,f)==W*H);
    fclose(f);
    choose(KIND+5);
    choose(BODY+2);
    choose(FIN+1);
    draw(800);
    f=fopen("build-host/lab-tail.bgra","wb");
    assert(f && fwrite(pixels,4,W*H,f)==W*H);
    fclose(f);
    for (int k=8;k<=9;k++) {
        choose(KIND+k);
        choose(BODY+0);
        choose(FIN+5);
        draw(800);
        f=fopen(k==8?"build-host/lab-turtle.bgra":"build-host/lab-horse.bgra","wb");
        assert(f && fwrite(pixels,4,W*H,f)==W*H);
        fclose(f);
    }
    DestroyWindow(w);
    cleanup();
    puts("PASS: FishLab independent window, 3328 combinations, species, drag, comparison, random and reset");
    return 0;
}
