#pragma once
static void portrait(int kind,int x,int y);
enum { TEST_GOLD=1000 };
static bool upgrade_open;
static int quoted_cost;
static int memory_index=-1;
static struct {
    uint32_t pressed, pending;
    uint64_t deadline;
    int x,y,drop;
    bool double_tap;
} tap;
static int pet_by_id(uint32_t uid) {
    for (int i=0;i<g.tank.count;i++)
        if (g.pet[i].uid==uid) return i;
    return -1;
}
static bool advance_world(int64_t t) {
    if (t<=g.stamp) return false;
    int old=g.drops;
    uint32_t uid=g.tank.count ? g.pet[selected].uid : 0;
    bool changed=advance(&g,t);
    if (old!=g.drops) {
        int i=pet_by_id(uid);
        selected=i<0 ? 0 : i;
        count=down=0;
        tap.pending=0;
        if (page==PAIR) show(PAIR);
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
static POINT arrow_point(POINT target,bool sleeping) {
    float u=target.x-480, v=target.y-320;
    // Separate lanes allow a sleeping pet and a drop in the same direction.
    float inset=sleeping?62.f:26.f;
    float scale=1.f/max(fabsf(u)/(480.f-inset),fabsf(v)/(320.f-inset));
    return (POINT){480+lroundf(u*scale),320+lroundf(v*scale)};
}
static void edge_arrow(POINT at,POINT target,bool sleeping) {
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
        SetDCBrushColor(screen,sleeping ? (pass?RGB(82,178,255):RGB(15,54,108))
                                       : (pass?RGB(255,157,109):RGB(88,41,41)));
        Polygon(screen,points,4);
    }
    SelectObject(screen,brush);
    SelectObject(screen,pen);
}
static void mark_direction(POINT target,bool sleeping,POINT *arrows,int *used) {
    POINT at=arrow_point(target,sleeping);
    int spacing=sleeping?27:36;
    for (int j=0;j<*used;j++)
        if (abs(at.x-arrows[j].x)<spacing && abs(at.y-arrows[j].y)<spacing) return;
    arrows[(*used)++]=at;
    edge_arrow(at,target,sleeping);
}
static void aquarium_marks(void) {
    POINT sleepers[SPECIES];
    int sleeping_count=0;
    for (int i=0;i<g.tank.count;i++) {
        FishInstance *f=&g.tank.fish[i];
        if (g.pet[i].health!=1) continue;
        POINT center={2*(f->x-g.tank.camera.x)/UNIT,2*(f->y-g.tank.camera.y)/UNIT};
        if (center.x<0 || center.x>=960 || center.y<0 || center.y>=640) {
            mark_direction(center,true,sleepers,&sleeping_count);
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
            mark_direction(pt,false,arrows,&used);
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
static void care_window(void) {
    count=0;
    HDC shade=CreateCompatibleDC(screen);
    HBITMAP pixel=CreateCompatibleBitmap(screen,1,1);
    if (shade && pixel) {
        HGDIOBJ old=SelectObject(shade,pixel);
        SetPixel(shade,0,0,RGB(1,6,14));
        AlphaBlend(screen,0,0,960,640,shade,0,0,1,1,(BLENDFUNCTION){AC_SRC_OVER,0,178,0});
        SelectObject(shade,old);
    }
    if (pixel) DeleteObject(pixel);
    if (shade) DeleteDC(shade);
    rect(170,124,620,392,RGB(52,105,119),34);
    rect(172,126,616,388,RGB(13,32,48),32);
    if (memory_index>=0) {
        Pet *p=&g.drop[memory_index].pet;
        label(212,151,550,50,title,white,false,L"曾在这里游过");
        portrait(p->species,215,225);
        label(310,218,440,42,normal,mint,false,L"%.12ls   ·   Lv.%d",name(p),level(p));
        label(310,264,440,36,small,muted,false,L"#%04u    %ls    ·    %ls",p->uid,species[p->species],traits[p->trait]);
        label(216,324,530,38,normal,white,false,L"相伴 %lld 天 %lld 小时    ·    亲密 %d    ·    %lld XP",
              p->age/DAY,p->age/3600%24,p->bond,p->xp);
        label(215,418,530,40,small,mint,true,L"它将变成鱼饵继续陪伴你");
    } else {
        Pet *p=&g.pet[selected];
        Experience xp=experience(p);
        label(214,159,525,48,title,white,false,L"金币升级");
        portrait(p->species,215,232);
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
    down=0;
    if (dragged || abs(x-dx)>=10 || abs(y-swipe_y)>=10) return;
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
    } else if (!tap.pressed && i<0) menu=!menu;
}
