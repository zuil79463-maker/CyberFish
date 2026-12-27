#pragma once
static void portrait(int kind,uint32_t dna,int x,int y);
enum { TEST_GOLD=1000 };
static bool upgrade_open;
static int quoted_cost;
static int memory_index=-1;
// One persistent pile represents all whole coins in the bank. Its centre
// falls between the meat columns at x=480 and 520, including in old saves.
static struct {
    uint64_t landed, collected;
    int amount;
    POINT pickup;
} gold_fx;

static struct {
    uint32_t pressed, pending;
    uint64_t deadline;
    int x,y,drop;
    bool double_tap, coin;
} tap;
static int pet_by_id(uint32_t uid) {
    for (int i=0;i<g.tank.count;i++)
        if (g.pet[i].uid==uid) return i;
    return -1;
}
static struct {
    uint64_t start, reward, heart, last_move, fright;
    int x,y;
    bool held, bond_gain;
} touch;
typedef struct {
    uint64_t born;
    int x,y,mode,life;
} Wave;
static Wave waves[10];
static int wave_slot;
static void emit_wave(int mode) {
    uint64_t tick=GetTickCount64();
    Wave *last_wave=waves+wave_slot;
    int x=g.tank.camera.x*2/UNIT+max(0,min(959,touch.x));
    int y=g.tank.camera.y*2/UNIT+max(0,min(639,touch.y));
    int gap=mode<0?140:mode==2?195:470;
    if (mode==last_wave->mode && last_wave->life && tick-last_wave->born<(unsigned)gap) return;
    wave_slot=(wave_slot+1)%10;
    waves[wave_slot]=(Wave){tick,x,y,mode,mode<0?810:mode?1440:650};
}
static void attract(int mode) {
    emit_wave(mode);
    food.pointer_x=g.tank.camera.x/UNIT+max(0,min(959,touch.x))/2;
    food.pointer_y=g.tank.camera.y/UNIT+max(0,min(639,touch.y))/2;
    food.gesture=mode;
    food.attention=mode<0?750:mode?220:500;
}
static bool interact(void) {
    if (!down || page!=TANK || tap.coin || tap.drop>=0 || tap.pressed || preview.active) return false;
    if (now<touch.fright) { attract(-1); return false; }
    if (now-touch.start<420 && !dragged) return false;
    touch.held=true;
    attract(dragged?2:1);
    if (now<touch.reward || now-touch.start<650) return false;
    for (int i=0;i<g.tank.count;i++) {
        Pet *p=g.pet+i;
        FishInstance *f=g.tank.fish+i;
        if (!f->pace || abs(f->x/UNIT-food.pointer_x)+abs(f->y/UNIT-food.pointer_y)>62) continue;
        if (p->bond>=100 && p->mood>=100) continue;
        touch.bond_gain=p->bond<100;
        p->bond=min(100,p->bond+1);
        p->mood=min(100,p->mood+(p->bond>=60?5:2));
        record_pet(&g,p,g.stamp);
        touch.reward=now+30000;
        touch.heart=now+1100;
        return true;
    }
    return false;
}
// Composite on a separate surface so the renderer's clean tiles never retain a wave.
static DWORD (*water_frame(void))[WIDTH*2] {
    static DWORD water[HEIGHT*2][WIDTH*2];
    bool active=false;
    for (int k=0;k<10;k++) {
        Wave w=waves[k];
        if (!w.life || now<w.born || now-w.born>=(unsigned)w.life) continue;
        float t=(float)(now-w.born)/w.life;
        bool startled=w.mode<0;
        float radius=4.f+(startled?152.f:w.mode?83.f:38.f)*t*(1.7f-.7f*t);
        float fade=(1.f-t)*(1.f-t)*min(1.f,t*12.f);
        int cx=w.x-g.tank.camera.x*2/UNIT,cy=w.y-g.tank.camera.y*2/UNIT;
        int bound=(int)radius+10;
        if (cx+bound<0 || cx-bound>=960 || cy+bound<0 || cy-bound>=640) continue;
        if (!active) { memcpy(water,tank_image,sizeof water); active=true; }
        for (int y=max(0,cy-bound);y<=min(639,cy+bound);y++) {
            float dy=(y-cy)*1.19f;
            for (int x=max(0,cx-bound);x<=min(959,cx+bound);x++) {
                float dx=x-cx,d2=dx*dx+dy*dy;
                float inner=max(0.f,radius-21.f);
                if (d2<inner*inner || d2>(radius+9.f)*(radius+9.f)) continue;
                float dist=sqrtf(d2),d=dist-radius;
                float crest=max(0.f,1.f-fabsf(d)*.49f);
                float glow=max(0.f,1.f-fabsf(d)*.12f);
                float echo=max(0.f,1.f-fabsf(d+11.f)*.32f);
                float light=fade*(crest*.65f+glow*glow*.29f+echo*.38f);
                if (light<.004f) continue;
                float shift=fade*(glow*d-echo*2.f)/max(1.f,dist);
                int sx=max(0,min(959,x+(int)roundf(dx*shift)));
                int sy=max(0,min(639,y+(int)roundf(dy*shift)));
                DWORD c=(sx==x && sy==y)?water[y][x]:tank_image[sy][sx];
                unsigned red=((c>>16)&255)+(unsigned)(light*(startled?255:89));
                unsigned green=((c>>8)&255)+(unsigned)(light*(startled?161:215));
                unsigned blue=(c&255)+(unsigned)(light*(startled?90:245));
                water[y][x]=(min(255u,red)<<16)|(min(255u,green)<<8)|min(255u,blue);
            }
        }
    }
    return active?water:tank_image;
}
static void ripple(void) {
    int x=2*(food.pointer_x-g.tank.camera.x/UNIT),y=2*(food.pointer_y-g.tank.camera.y/UNIT);
    if (now<touch.heart) label(x-60,y-110+(int)(touch.heart-now)/16,120,38,normal,mint,true,touch.bond_gain?L"亲密 +1":L"心情提升");
}
static bool advance_world(int64_t t) {
    if (t<=g.stamp) return false;
    int old=g.drops, before=g.tank.count;
    uint32_t uid=g.tank.count ? g.pet[selected].uid : 0;
    bool was_empty=g.journal.bank<BANK_UNIT;
    bool changed=advance(&g,t);
    if (was_empty && g.journal.bank>=BANK_UNIT) gold_fx.landed=now+740;
    // A hatch inserts a new active pet immediately before all stored donors.
    if (page==FUSION && old==g.drops && g.tank.count>before) {
        int added=g.tank.count-before;
        for (int k=0;k<3;k++)
            if (pairing.slot[k]>=before) pairing.slot[k]+=added;
        if (pairing.drag>=before) pairing.drag+=added;
        if (pairing.candidate>=before) pairing.candidate+=added;
    }
    if (old!=g.drops) {
        int i=pet_by_id(uid);
        selected=i<0 ? 0 : i;
        count=down=0;
        box_drag.held=false;
        sale_uid=0;
        tap.pending=0;
        if (page==PAIR || page==FUSION) show(page);
        if (preview.active || (i<0 && page!=SHOP && page!=BAIT && page!=PAIR)) {
            upgrade_open=false;
            show(TANK);
        }
        notice("有宠物离世了，轻点缸底的肉块查看回忆");
    }
    return changed;
}
static int fish_at(int x,int y) {
    int best=-1, depth=-1;
    for (int i=0;i<g.tank.count;i++) {
        FishInstance *f=&g.tank.fish[i];
        int u=(f->x-g.tank.camera.x)/UNIT-x/2;
        int v=(f->y-g.tank.camera.y)/UNIT-y/2;
        if (abs(u)<=f->margin_x && abs(v)<=f->margin_y && f->z>depth) {
            best=i;
            depth=f->z;
        }
    }
    return best;
}
static POINT drop_point(int k) {
    return (POINT){2*(g.drop[k].x-g.tank.camera.x/UNIT),2*(g.drop[k].y-g.tank.camera.y/UNIT)};
}
static int drop_at(int x,int y) {
    for (int k=g.drops-1;k>=0;k--) {
        POINT pos=drop_point(k);
        if (abs(x-pos.x)<=32 && abs(y-pos.y)<=27) return k;
    }
    return -1;
}
// Intersect a ray from the viewport centre with the inset screen edge.
enum Guide { MEAT_GUIDE, SLEEP_GUIDE, GOLD_GUIDE };
static POINT arrow_point(POINT target,enum Guide guide) {
    float u=target.x-480, v=target.y-320;
    float inset=guide==GOLD_GUIDE?96.f:guide==SLEEP_GUIDE?62.f:26.f;
    float scale=1.f/max(fabsf(u)/(480.f-inset),fabsf(v)/(320.f-inset));
    return (POINT){480+lroundf(u*scale),320+lroundf(v*scale)};
}
static void edge_arrow(POINT at,POINT target,enum Guide guide) {
    bool sleeping=guide==SLEEP_GUIDE;
    float a=atan2f(target.y-320,target.x-480), c=cosf(a), s=sinf(a);
    POINT points[4];
    int shape[][2]={{15,0},{-11,-11},{-6,0},{-11,11}};
    HGDIOBJ pen=SelectObject(screen,GetStockObject(NULL_PEN));
    HGDIOBJ brush=SelectObject(screen,GetStockObject(DC_BRUSH));
    for (int pass=0;pass<2;pass++) {
        float scale=(pass?1.f:1.3f)*(sleeping?.75f:1.f);
        for (int i=0;i<4;i++) {
            int u=shape[i][0],v=shape[i][1];
            points[i]=(POINT){at.x+lroundf(scale*(u*c-v*s)),at.y+lroundf(scale*(u*s+v*c))};
        }
        SetDCBrushColor(screen,guide==GOLD_GUIDE ? (pass?RGB(255,211,54):RGB(114,68,4)) : sleeping ? (pass?RGB(82,178,255):RGB(15,54,108))
                                       : (pass?RGB(255,157,109):RGB(88,41,41)));
        Polygon(screen,points,4);
    }
    SelectObject(screen,brush);
    SelectObject(screen,pen);
}
static void mark_direction(POINT target,enum Guide guide,POINT *arrows,int *used) {
    POINT at=arrow_point(target,guide);
    int spacing=guide==SLEEP_GUIDE?27:36;
    for (int j=0;j<*used;j++)
        if (abs(at.x-arrows[j].x)<spacing && abs(at.y-arrows[j].y)<spacing) return;
    arrows[(*used)++]=at;
    edge_arrow(at,target,guide);
}
static POINT gold_point(void) {
    return (POINT){2*(TANK_W/2+20-g.tank.camera.x/UNIT),2*(TANK_H-26-g.tank.camera.y/UNIT)};
}
static bool gold_visible(POINT p) {
    return p.x>=16 && p.x<=944 && p.y>=16 && p.y<=624;
}
static bool gold_at(int x,int y) {
    POINT p=gold_point();
    return g.journal.bank>=BANK_UNIT && now>=gold_fx.landed && gold_visible(p)
        && abs(x-p.x)<=24 && abs(y-p.y)<=26;
}
static void take_gold(void) {
    // Commit the balance, remainder and log together before showing success.
    Game next=g;
    int amount=claim(&next);
    if (!amount) { notice("金币已满"); return; }
    if (!write_save(&next)) { notice("保存失败，金币仍在缸底"); return; }
    g=next;
    gold_fx.amount=amount;
    gold_fx.collected=now;
    gold_fx.pickup=gold_point();
    gold_fx.landed=0;
}
static void draw_gold(void) {
    const COLORREF gold=RGB(255,211,54);
    if (gold_fx.amount && now-gold_fx.collected<1200) {
        int x=gold_fx.pickup.x,y=gold_fx.pickup.y-(int)(now-gold_fx.collected)/15;
        label(max(0,min(800,x-80)),y-42,160,36,normal,gold,true,L"+ %d 金币",gold_fx.amount);
    }
    int amount=(int)(g.journal.bank/BANK_UNIT);
    if (!amount) return;
    POINT pt=gold_point();
    if (!gold_visible(pt)) {
        POINT at=arrow_point(pt,MEAT_GUIDE);
        for (int k=0;k<g.drops;k++) {
            POINT meat=drop_point(k);
            if (meat.x>=0 && meat.x<960 && meat.y>=0 && meat.y<640) continue;
            POINT other=arrow_point(meat,MEAT_GUIDE);
            if (abs(at.x-other.x)<36 && abs(at.y-other.y)<36) {
                at=arrow_point(pt,GOLD_GUIDE);
                break;
            }
        }
        edge_arrow(at,pt,GOLD_GUIDE);
        return;
    }
    int x=pt.x,y=pt.y;
    if (now<gold_fx.landed) {
        float t=1.f-(gold_fx.landed-now)/740.f;
        y-=(int)(146*(1-t*t));
        x+=(int)(9*sinf(t*6.283185f));
    }
    halo(x,y,29,29,RGB(137,88,15));
    rect(x-20,y-17,40,40,RGB(164,86,9),40);
    rect(x-20,y-20,40,40,RGB(255,237,133),40);
    rect(x-17,y-17,34,34,RGB(223,137,12),34);
    rect(x-14,y-14,28,28,gold,28);
    label(x-14,y-15,28,30,normal,RGB(136,71,2),true,L"¥");
    sparkle(x+15,y-16,5+(int)(2*sinf(now*.006f)),RGB(255,250,192));
    int left=max(2,min(894,x-32));
    rect(left,y-55,64,26,RGB(54,37,8),12);
    label(left,y-55,64,26,small,gold,true,L"×%d",amount);
}
static void aquarium_marks(void) {
    POINT sleepers[TANK_CAPACITY];
    int sleeping_count=0;
    for (int i=0;i<g.tank.count;i++) {
        FishInstance *f=&g.tank.fish[i];
        if (g.pet[i].health!=1) continue;
        POINT center={2*(f->x-g.tank.camera.x)/UNIT,2*(f->y-g.tank.camera.y)/UNIT};
        if (center.x<0 || center.x>=960 || center.y<0 || center.y>=640) {
            mark_direction(center,SLEEP_GUIDE,sleepers,&sleeping_count);
            continue;
        }
        // Distance from the mouth to the crown in each mesh's local pixels.
        static const int crown[SPECIES]={48,42,49,133,50,36,26,42,36,32,34,57,49};
        int mx,my;
        mouth_position(f,0,&mx,&my);
        int x=2*(f->x+(mx*UNIT-f->x)*5/6-g.tank.camera.x)/UNIT;
        int y=2*(my*UNIT-crown[f->species]*f->scale-g.tank.camera.y)/UNIT;
        int dir=mx*UNIT<f->x?-1:1;
        for (int k=0;k<3;k++) {
            float u=((now+600*k)%1800)/1800.f;
            int c=(int)(145+100*sinf(3.14159f*u));
            label(x-18+dir*(int)(21*u),y-30-(int)(60*u),36,32,
                  u>.55f?normal:small,RGB(c-60,c,255),true,L"Z");
        }
    }
    POINT arrows[MAX_DROPS];
    int used=0;
    for (int k=0;k<g.drops;k++) {
        POINT pt=drop_point(k);
        int x=pt.x,y=pt.y;
        if (x<0 || x>=960 || y<0 || y>=640) {
            mark_direction(pt,MEAT_GUIDE,arrows,&used);
            continue;
        }
        halo(x,y,28,23,RGB(117,71,66));
        rect(x-19,y-13,38,27,RGB(251,178,147),22);
        rect(x-17,y-12,33,22,RGB(208,72,78),20);
        rect(x-12,y-9,20,7,RGB(255,127,112),8);
        rect(x+3,y-5,9,9,RGB(255,221,177),9);
        sparkle(x+18,y-15,6+(int)(2*sinf(now*.005f)),RGB(255,211,133));
    }
}
static void dim_overlay(BYTE opacity) {
    HDC shade=CreateCompatibleDC(screen);
    HBITMAP pixel=CreateCompatibleBitmap(screen,1,1);
    if (shade && pixel) {
        HGDIOBJ old=SelectObject(shade,pixel);
        SetPixel(shade,0,0,RGB(1,6,14));
        AlphaBlend(screen,0,0,960,640,shade,0,0,1,1,(BLENDFUNCTION){AC_SRC_OVER,0,opacity,0});
        SelectObject(shade,old);
    }
    if (pixel) DeleteObject(pixel);
    if (shade) DeleteDC(shade);
}
static void care_window(void) {
    count=0;
    dim_overlay(178);
    rect(170,124,620,392,RGB(52,105,119),34);
    rect(172,126,616,388,RGB(13,32,48),32);
    if (sale_uid) {
        int i=sale_index(&g,sale_uid);
        if (i<0) { sale_uid=0; return; }
        Pet *p=g.pet+i;
        label(214,159,525,48,title,white,false,L"售卖宠物");
        portrait(p->species,p->genes,215,232);
        label(312,221,434,44,normal,mint,false,L"%.11ls   ·   Lv.%d",name(p),level(p));
        label(312,269,434,35,small,muted,false,L"#%04u    ·    %ls    ·    %lld 天",p->uid,species[p->species],p->age/DAY);
        label(216,336,526,42,normal,RGB(255,205,104),false,L"获得 %d 金币    ·    售出后无法找回",SALE_PRICE);
        button(216,416,206,26,L"取消",false);
        button(438,416,306,46,L"确认售卖",true);
    } else if (memory_index>=0) {
        Pet *p=&g.drop[memory_index].pet;
        label(212,151,550,50,title,white,false,L"曾在这里游过");
        portrait(p->species,p->genes,215,225);
        label(310,218,440,42,normal,mint,false,L"%.12ls   ·   Lv.%d",name(p),level(p));
        label(310,264,440,36,small,muted,false,L"#%04u    %ls    ·    %ls",p->uid,species[p->species],traits[p->trait]);
        label(216,324,530,38,normal,white,false,L"相伴 %lld 天 %lld 小时    ·    亲密 %d    ·    %lld XP",
              p->age/DAY,p->age/3600%24,p->bond,p->xp);
        label(215,418,530,40,small,mint,true,L"它将变成鱼饵继续陪伴你");
    } else {
        Pet *p=&g.pet[selected];
        Experience xp=experience(p);
        label(214,159,525,48,title,white,false,L"金币升级");
        portrait(p->species,p->genes,215,232);
        label(312,222,420,44,normal,mint,false,L"%.9ls   ·   Lv.%d → Lv.%d",name(p),xp.level,xp.level+1);
        label(312,271,424,35,small,muted,false,L"补足 %lld XP    ·    每 25 XP 收 1 金币",xp.required-xp.earned);
        label(216,337,526,40,normal,RGB(255,205,104),false,L"花费 %d 金币    ·    当前余额 %d",quoted_cost,g.coins);
        button(216,416,206,26,L"取消",false);
        button(438,416,306,27,g.coins>=quoted_cost?L"确认升级":L"金币不足",g.coins>=quoted_cost);
    }
}
static void finish_memory(void) {
    if (collect_drop(&g,memory_index)) {
        notice("已转化为健康鱼饵  +1 份");
        save();
    } else notice("库存已满，肉块已保留");
    memory_index=-1;
}
static void care_tick(void) {
    if (upgrade_open && (upgrade_price(&g.pet[selected])!=quoted_cost || g.pet[selected].health==1)) {
        upgrade_open=false;
        count=0;
        notice("宠物状态已变化，请重新确认");
    }
    if (page==TANK && tap.pending && now>=tap.deadline) {
        int i=pet_by_id(tap.pending);
        tap.pending=0;
        if (i>=0) {
            selected=i;
            start_preview(GALLERY);
        }
    }
}
static void tank_double(int x,int y) {
    tap.pending=0;
    int index=fish_at(x,y);
    if (index>=0 && g.pet[index].health==1) {
        int old=level(&g.pet[index]);
        if (!revive(&g,index)) notice("需要 1 份健康鱼饵才能唤醒");
        else {
            if (level(&g.pet[index])>old) record_level(index,0);
            notice("宠物已苏醒   ·   健康鱼饵 −1 份");
            save();
        }
        return;
    }
    if (!g.stock[g.meal]) notice("鱼饵已用完，请在宠物展示台购买或切换");
    else if (feed(&g,&food,g.tank.camera.x/UNIT+x/2,g.tank.camera.y/UNIT+y/2,g.meal)) {
        if (g.meal && !g.stock[g.meal] && g.stock[0]) g.meal=0;
        menu=false;
        save();
    } else notice("投喂间隔为 3 秒");
}
static void tank_release(int x,int y) {
    bool coin=tap.coin;
    tap.coin=false;
    down=0;
    if (touch.held) { touch.held=false; return; }
    if (dragged || abs(x-dx)>=10 || abs(y-swipe_y)>=10) return;
    if (coin) {
        if (gold_at(x,y)) take_gold();
        return;
    }
    if (tap.drop>=0) {
        if (drop_at(x,y)==tap.drop) {
            memory_index=tap.drop;
            count=0;
            until=0;
        }
        return;
    }
    int i=fish_at(x,y);
    if (i>=0 && g.pet[i].uid==tap.pressed) {
        tap.pending=tap.pressed;
        tap.deadline=GetTickCount64()+GetDoubleClickTime();
        tap.x=x; tap.y=y;
    } else if (!tap.pressed && i<0) { menu=!menu; attract(0); }
}
