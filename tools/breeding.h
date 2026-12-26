#pragma once
// All coordinates are in the simulator's 960 x 640 logical viewport.
enum { LIST_TOP=388, LIST_END=620, CARD_W=286, CARD_H=108, ROW_H=120 };
static int scroll_limit(void) {
    return max(0, ((g.tank.count+2)/3)*ROW_H-12-(LIST_END-LIST_TOP));
}
static void scroll_cards(int offset) {
    pairing.scroll=max(0,min(scroll_limit(),offset));
}
static int slot_at(int x,int y) {
    if (x<112 || x>=364) return -1;
    for (int k=0;k<2;k++)
        if (y>=132+k*110 && y<222+k*110) return k;
    return -1;
}
static int card_at(int x,int y) {
    if (x<36 || y<LIST_TOP || y>=LIST_END) return -1;
    int col=(x-36)/300, v=y-LIST_TOP+pairing.scroll;
    int i=v/ROW_H*3+col;
    if (col>=3 || (x-36)%300>=CARD_W || v%ROW_H>=CARD_H || i>=g.tank.count) return -1;
    return i;
}

enum { ICON=72 };
static DWORD icons[SPECIES][ICON][ICON];
static void cache_icon(int kind) {
    static bool ready[SPECIES];
    if (!ready[kind]) {
        memset(preview_mesh,0,sizeof preview_mesh);
        render_target=preview_mesh;
        reset_damage();
        render_fish(kind,0,420,256,gallery_band);
        render_target=image;
        reset_damage();
        int l=WIDTH, r=0, t=HEIGHT, b=0;
        for (int j=0;j<HEIGHT;j++)
            for (int i=0;i<WIDTH;i++)
                if (preview_mesh[j][i]) {
                    l=min(l,i); r=max(r,i); t=min(t,j); b=max(b,j);
                }
        float scale=max(r-l+1,b-t+1)/62.f;
        for (int j=0;j<ICON;j++)
            for (int i=0;i<ICON;i++) {
                int u=i-36,v=j-36;
                int sx=(int)lroundf((l+r)*.5f+u*scale), sy=(int)lroundf((t+b)*.5f+v*scale);
                DWORD pixel=(unsigned)sx<WIDTH && (unsigned)sy<HEIGHT ? preview_mesh[sy][sx] : 0;
                icons[kind][j][i]=pixel;
            }
        ready[kind]=true;
    }
}

static void portrait(int kind,int x,int y) {
    cache_icon(kind);
    DWORD face[ICON][ICON];
    for (int j=0;j<ICON;j++)
        for (int i=0;i<ICON;i++) {
            int u=i-36,v=j-36;
            DWORD pixel=icons[kind][j][i];
            face[j][i]=pixel ? pixel : (u*u+v*v>1156 ? 0x275065 : 0x091e30);
        }
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=ICON,.biHeight=-ICON,
                               .biPlanes=1,.biBitCount=32}};
    int state=SaveDC(screen);
    HRGN circle=CreateEllipticRgn(x,y,x+ICON,y+ICON);
    ExtSelectClipRgn(screen,circle,RGN_AND);
    SetDIBitsToDevice(screen,x,y,ICON,ICON,0,0,0,ICON,face,&bi,DIB_RGB_COLORS);
    RestoreDC(screen,state);
    DeleteObject(circle);
}
static void pair_line(int x,int y,int x2,int y2,COLORREF color) {
    HPEN pen=CreatePen(PS_SOLID,3,color);
    HGDIOBJ old=SelectObject(screen,pen);
    MoveToEx(screen,x,y,NULL);
    LineTo(screen,x2,y2);
    SelectObject(screen,old);
    DeleteObject(pen);
}
static void pair_card(int index,int x,int y,bool chosen) {
    Pet *p=&g.pet[index];
    rect(x,y,CARD_W,CARD_H,chosen?mint:RGB(33,57,76),22);
    rect(x+2,y+2,CARD_W-4,CARD_H-4,chosen?RGB(14,49,55):RGB(15,32,48),20);
    portrait(p->species,x+10,y+18);
    label(x+96,y+18,111,34,normal,white,false,L"%ls",name(p));
    label(x+208,y+18,70,34,small,chosen?mint:muted,true,L"Lv.%d",level(p));
    if (p->cooldown>g.stamp)
        label(x+96,y+56,180,32,small,RGB(255,203,120),false,L"冷却剩余 %lld 小时",(p->cooldown-g.stamp+3599)/3600);
    else
        label(x+96,y+56,180,32,small,muted,false,L"%lld 天    ·    健康 %d",p->age/DAY,p->health);
}
static void draw_pairing(void) {
    bool busy=g.hatch!=0;
    bool paired=!busy && pairing.slot[0]>=0 && pairing.slot[1]>=0;
    const char *error=paired ? breeding_error(&g,pairing.slot[0],pairing.slot[1]) : NULL;
    BreedRule rule=paired ? breed_rule(g.pet+pairing.slot[0],g.pet+pairing.slot[1]) : (BreedRule){0};
    COLORREF warning=RGB(255,177,114);
    COLORREF link=RGB(49,91,110), panel=RGB(13,29,43);
    label(38,84,890,35,small,muted,false,
          L"同种两只    ·    %d 级且满 %d 天    ·    健康至少 70    ·    按较高等级计费",BREED_LEVEL,BREED_AGE);
    rect(36,122,886,220,panel,24);
    int hover=pairing.drag>=0 ? slot_at(pairing.x,pairing.y) : -1;
    for (int k=0;k<2;k++) {
        int y=132+110*k, index=pairing.slot[k];
        if (busy) {
            index=-1;
            for (int i=0;i<g.tank.count+g.stored;i++)
                if (g.pet[i].uid==g.parents[k]) index=i;
        }
        bool filled=index>=0;
        COLORREF edge=hover==k || filled ? mint : link;
        label(40,y,70,90,small,muted,true,L"亲代%lc",k?L'乙':L'甲');
        rect(112,y,252,90,edge,20);
        rect(114,y+2,248,86,hover==k?RGB(21,74,77):RGB(17,39,57),18);
        if (filled) {
            Pet *p=&g.pet[index];
            portrait(p->species,121,y+9);
            label(203,y+9,151,36,normal,white,false,L"%.6ls",name(p));
            label(203,y+45,155,32,small,mint,false,L"#%u   Lv.%d",p->uid,level(p));
        } else {
            label(121,y,50,90,title,edge,true,L"+");
            label(165,y,184,90,normal,hover==k?mint:muted,true,hover==k?L"松开放入":L"拖入宠物");
        }
        pair_line(364,y+45,408,y+45,edge);
        pair_line(408,y+45,466,232,edge);
    }
    pair_line(466,232,594,232,busy?mint:link);
    rect(459,225,14,14,busy?mint:muted,14);
    label(410,141,181,36,small,muted,true,busy?L"剩余时间":L"孵化时间");
    int64_t seconds=busy?max(0LL,g.hatch-g.stamp):rule.hours*3600;
    if (error)
        label(412,173,177,42,normal,warning,true,L"无法孵化");
    else if (!busy && !paired)
        label(412,173,177,42,normal,muted,true,L"—");
    else
        label(412,173,177,42,normal,mint,true,L"%02lld:%02lld:%02lld",seconds/3600,seconds/60%60,seconds%60);
    if (paired)
        label(419,255,170,42,normal,RGB(255,205,104),true,L"%d 金币",rule.fee);
    rect(596,139,298,186,RGB(18,42,57),22);
    // The spotted egg brightens once both parents are accepted.
    int bob=busy?(int)(3*sinf((float)(now%3000)*.0020944f)):0;
    rect(619,272,90,13,RGB(9,28,41),14);
    rect(626,178+bob,76,91,busy?RGB(49,179,175):RGB(53,92,113),78);
    rect(630,178+bob,66,82,busy?RGB(145,247,221):RGB(108,149,168),68);
    rect(643,192+bob,16,11,white,12);
    rect(669,206+bob,17,18,busy?RGB(27,154,160):link,18);
    rect(641,231+bob,13,14,busy?RGB(27,154,160):link,14);
    rect(672,243+bob,9,9,link,10);
    if (error) {
        WCHAR reason[64];
        MultiByteToWideChar(CP_UTF8,0,error,-1,reason,64);
        RECT area={712,164,888,221};
        SelectObject(screen,small);
        SetTextColor(screen,warning);
        DrawTextW(screen,reason,-1,&area,DT_WORDBREAK|DT_NOPREFIX);
    } else if (busy) {
        label(712,175,170,42,normal,mint,false,L"孵化中");
        label(712,219,170,38,small,muted,false,L"%ls",species[g.embryo]);
        rect(713,270,149,7,navy,6);
        int duration=max(1,g.incubation);
        int progress=(int)((duration-seconds)*149/duration);
        if (progress>0) rect(713,270,min(progress,149),7,mint,6);
    } else {
        label(712,168,174,42,normal,paired?mint:white,true,paired?L"配对成功":L"等待配对");
    }
    if (!busy) {
        if (paired && !error) button(712,229,166,24,L"开始繁殖",true);
        else {
            rect(712,229,166,54,RGB(26,48,68),16);
            label(712,229,166,54,normal,muted,true,L"开始繁殖");
        }
    }
    label(38,344,210,40,normal,white,false,L"在缸宠物   %d",g.tank.count);
    label(243,344,676,40,small,muted,false,busy?L"孵化完成后，幼体会自动进入鱼缸":
          L"长按后拖入槽位    ·    轻点槽位移除    ·    上下滑动浏览");
    int state=SaveDC(screen);
    IntersectClipRect(screen,0,LIST_TOP,960,LIST_END);
    for (int i=0;i<g.tank.count;i++) {
        int y=LIST_TOP+i/3*ROW_H-pairing.scroll;
        if (y>=LIST_END || y+CARD_H<=LIST_TOP) continue;
        bool selected_card=busy ? (g.pet[i].uid==g.parents[0] || g.pet[i].uid==g.parents[1])
                                : (pairing.slot[0]==i || pairing.slot[1]==i);
        pair_card(i,36+300*(i%3),y,selected_card);
    }
    RestoreDC(screen,state);
    int limit=scroll_limit();
    if (limit) {
        int h=LIST_END-LIST_TOP, thumb=h*h/(limit+h);
        rect(932,LIST_TOP,6,h,navy,6);
        rect(932,LIST_TOP+pairing.scroll*(h-thumb)/limit,6,thumb,mint,6);
    }
    if (pairing.drag>=0)
        portrait(g.pet[pairing.drag].species,pairing.x-36,pairing.y-36);
}

static void pair_press(int x,int y) {
    down=1;
    dragged=false;
    pairing.drag=-1;
    pairing.candidate=g.hatch?-1:card_at(x,y);
    pairing.start_scroll=pairing.scroll;
    pairing.start_y=pairing.y=y;
    pairing.start_x=pairing.x=x;
    pairing.pressed=GetTickCount64();
}
static void pair_hold(uint64_t tick) {
    if (!dragged && !g.hatch && pairing.candidate>=0 && tick-pairing.pressed>=HOLD_MS)
        pairing.drag=pairing.candidate;
}
static void pair_move(int x,int y) {
    pair_hold(GetTickCount64());
    pairing.x=x;
    pairing.y=y;
    int delta=y-pairing.start_y;
    if (abs(delta)>=8 || abs(x-pairing.start_x)>=8) dragged=true;
    // The gesture is owned by its starting region for its entire lifetime.
    if (dragged && pairing.start_y>=LIST_TOP && pairing.drag<0)
        scroll_cards(pairing.start_scroll-delta);
}
static void action(int id);
static void pair_release(int x,int y) {
    pair_move(x,y);
    int k=slot_at(x,y), i=pairing.drag;
    pairing.drag=-1;
    down=0;
    if (pairing.start_y<LIST_TOP) {
        int dy=y-pairing.start_y;
        if (dy>=64 && dy>abs(x-pairing.start_x)) action(1);
        else if (!dragged && !g.hatch) {
            if (pressed_button==24) action(24);
            else if (k>=0 && k==slot_at(pairing.start_x,pairing.start_y)) {
                pairing.slot[k]=-1;
                until=0;
            }
        }
    } else if (!g.hatch && i>=0 && k>=0) {
        until=0;
        pairing.slot[k]=i;
    }
}
