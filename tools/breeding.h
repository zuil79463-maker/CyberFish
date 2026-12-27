#pragma once
// All coordinates are in the simulator's 960 x 640 logical viewport.
enum { BOX_TOP=152, LIST_TOP=388, LIST_END=620, CARD_W=286, CARD_H=108, ROW_H=120 };
static int candidate_count(void) {
    return page==FUSION && pairing.stored ? g.stored : g.tank.count;
}
static int candidate_index(int position) {
    return position+(page==FUSION && pairing.stored?g.tank.count:0);
}
static int scroll_limit(void) {
    return max(0, ((candidate_count()+2)/3)*ROW_H-12-(LIST_END-LIST_TOP));
}
static void scroll_cards(int offset) {
    pairing.scroll=max(0,min(scroll_limit(),offset));
}
static int slot_at(int x,int y) {
    if (page==FUSION) {
        if (x<36 || x>=922 || y<112 || y>=224) return -1;
        return (x-36)%300<CARD_W?(x-36)/300:-1;
    }
    if (x<112 || x>=364) return -1;
    for (int k=0;k<2;k++)
        if (y>=132+k*110 && y<222+k*110) return k;
    return -1;
}
static int card_at(int x,int y) {
    if (x<36 || y<LIST_TOP || y>=LIST_END) return -1;
    int col=(x-36)/300, v=y-LIST_TOP+pairing.scroll;
    int i=v/ROW_H*3+col;
    if (col>=3 || (x-36)%300>=CARD_W || v%ROW_H>=CARD_H || i>=candidate_count()) return -1;
    return candidate_index(i);
}

enum { ICON=72 };
enum { ICON_SLOTS=TANK_CAPACITY+SPECIES+1 };
static DWORD icons[ICON_SLOTS][ICON][ICON];
static int cache_icon(int kind,uint32_t dna) {
    static int next;
    static uint64_t keys[ICON_SLOTS];
    uint64_t key=((uint64_t)dna<<8)+kind+1;
    for (int i=0;i<ICON_SLOTS;i++) if (keys[i]==key) return i;
    int slot=next;
    next=(next+1)%ICON_SLOTS;
    keys[slot]=key;
    {
        memset(preview_mesh,0,sizeof preview_mesh);
        render_target=preview_mesh;
        reset_damage();
        render_variant(kind,0,420,256,dna,gallery_band);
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
                icons[slot][j][i]=pixel;
            }
    }
    return slot;
}

static void portrait(int kind,uint32_t dna,int x,int y) {
    int slot=cache_icon(kind,dna);
    DWORD face[ICON][ICON];
    for (int j=0;j<ICON;j++)
        for (int i=0;i<ICON;i++) {
            int u=i-36,v=j-36;
            DWORD pixel=icons[slot][j][i];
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
static void pet_card(int index,int x,int y,bool chosen) {
    Pet *p=&g.pet[index];
    rect(x,y,CARD_W,CARD_H,chosen?mint:RGB(33,57,76),22);
    rect(x+2,y+2,CARD_W-4,CARD_H-4,chosen?RGB(14,49,55):RGB(15,32,48),20);
    portrait(p->species,p->genes,x+10,y+18);
    label(x+96,y+18,111,34,normal,white,false,L"%ls",name(p));
    label(x+208,y+18,70,34,small,chosen?mint:muted,true,L"Lv.%d",level(p));
    if (index>=g.tank.count) {
        label(x+96,y+56,85,32,small,muted,false,L"#%04u",p->uid);
        label(x+184,y+56,94,32,small,muted,false,L"健康 %d",p->health);
    } else if (p->cooldown>g.stamp)
        label(x+96,y+56,180,32,small,RGB(255,203,120),false,L"冷却剩余 %lld 小时",(p->cooldown-g.stamp+3599)/3600);
    else
        label(x+96,y+56,180,32,small,muted,false,L"%lld 天    ·    健康 %d",p->age/DAY,p->health);
}
static int box_limit(void) {
    return max(0,((g.stored+2)/3)*ROW_H-(ROW_H-CARD_H)-(LIST_END-BOX_TOP));
}
static void scroll_box(int offset) {
    box_scroll=max(0,min(box_limit(),offset));
}
static const RECT sale_zone={458,84,732,138};
static bool sale_target(int x,int y) {
    return PtInRect(&sale_zone,(POINT){x,y});
}
static void draw_box(void) {
    label(182,24,140,54,normal,mint,false,L"%d / %d",g.stored,BOX);
    if (g.stored) {
        bool hover=box_drag.held && sale_target(box_drag.x,box_drag.y);
        COLORREF gold=RGB(255,203,120);
        label(38,91,414,42,small,muted,false,swapping
              ? L"轻点与 #%04u 交换    ·    长按拖动售卖"
              : L"轻点放回鱼缸    ·    长按拖动售卖",
              g.tank.count?g.pet[selected].uid:0);
        int x=sale_zone.left,y=sale_zone.top,w=sale_zone.right-x,h=sale_zone.bottom-y;
        rect(x,y,w,h,box_drag.held?gold:RGB(115,87,55),16);
        if (!hover) rect(x+2,y+2,w-4,h-4,RGB(45,37,33),14);
        label(x,y,w,h,normal,hover?navy:gold,true,
              hover?L"松开确认  ·  %d 金币":L"拖入售卖  ·  %d 金币",SALE_PRICE);
    }
    if (g.stored && g.tank.count)
        button(750,84,174,6,swapping?L"单独放回鱼缸":L"交换宠物",false);
    if (!g.stored) {
        label(38,260,880,80,title,muted,true,L"收纳箱为空");
        return;
    }
    scroll_box(box_scroll);
    int state=SaveDC(screen);
    IntersectClipRect(screen,0,BOX_TOP,960,LIST_END);
    for (int i=0;i<g.stored;i++) {
        int x=36+300*(i%3),y=BOX_TOP+i/3*ROW_H-box_scroll;
        if (y>=LIST_END || y+CARD_H<=BOX_TOP) continue;
        pet_card(g.tank.count+i,x,y,box_drag.held && g.pet[g.tank.count+i].uid==box_drag.uid);
        buttons[count].r=(RECT){x,max(y,BOX_TOP),x+CARD_W,min(y+CARD_H,LIST_END)};
        buttons[count++].id=100+i;
    }
    RestoreDC(screen,state);
    int limit=box_limit();
    if (limit) {
        int h=LIST_END-BOX_TOP,thumb=h*h/(limit+h);
        rect(932,BOX_TOP,6,h,navy,6);
        rect(932,BOX_TOP+box_scroll*(h-thumb)/limit,6,thumb,mint,6);
    }
    if (box_drag.held) {
        int i=sale_index(&g,box_drag.uid);
        bool hover=sale_target(box_drag.x,box_drag.y);
        int x=hover?(sale_zone.left+sale_zone.right)/2-36:max(0,min(888,box_drag.x-36));
        int y=hover?sale_zone.top-78:max(0,min(568,box_drag.y-82));
        if (i>=0) portrait(g.pet[i].species,g.pet[i].genes,x,y);
    }
}
static void fusion_card(int i,int x,int y,bool chosen);
static void draw_candidates(bool busy);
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
            portrait(p->species,p->genes,121,y+9);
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
    if (paired && !error) {
        int odds=triple_per_mille(g.pet+pairing.slot[0],g.pet+pairing.slot[1]);
        label(394,293,200,34,small,mint,true,L"三项非基础  %d.%d%%",odds/10,odds%10);
    }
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
        int phase=(int)(3*seconds/max(1,g.incubation));
        if (phase<=1) {
            rect(651,211+bob,25,25,RGB(48,147,145),25);
            rect(655,215+bob,7,7,navy,7);
        }
        if (!phase) label(626,172+bob,76,88,title,white,true,L"ϟ");
        label(712,175,170,42,normal,mint,false,phase>=2?L"胚胎发育":phase?L"幼鱼成形":L"即将破壳");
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
    draw_candidates(busy);
}
static void draw_candidates(bool busy) {
    int state=SaveDC(screen);
    IntersectClipRect(screen,0,LIST_TOP,960,LIST_END);
    for (int pos=0;pos<candidate_count();pos++) {
        int i=candidate_index(pos);
        int y=LIST_TOP+pos/3*ROW_H-pairing.scroll;
        if (y>=LIST_END || y+CARD_H<=LIST_TOP) continue;
        bool selected_card=busy ? (g.pet[i].uid==g.parents[0] || g.pet[i].uid==g.parents[1])
                                : (pairing.slot[0]==i || pairing.slot[1]==i);
        if (page==FUSION)
            fusion_card(i,36+300*(pos%3),y,selected_card || pairing.slot[2]==i);
        else pet_card(i,36+300*(i%3),y,selected_card);
    }
    RestoreDC(screen,state);
    int limit=scroll_limit();
    if (limit) {
        int h=LIST_END-LIST_TOP, thumb=h*h/(limit+h);
        rect(932,LIST_TOP,6,h,navy,6);
        rect(932,LIST_TOP+pairing.scroll*(h-thumb)/limit,6,thumb,mint,6);
    }
    if (pairing.drag>=0)
        portrait(g.pet[pairing.drag].species,g.pet[pairing.drag].genes,pairing.x-36,pairing.y-36);
}

static void pair_press(int x,int y) {
    down=1;
    dragged=false;
    pairing.drag=-1;
    pairing.candidate=page==PAIR && g.hatch?-1:card_at(x,y);
    pairing.start_scroll=pairing.scroll;
    pairing.start_y=pairing.y=y;
    pairing.start_x=pairing.x=x;
    pairing.pressed=GetTickCount64();
}
static void pair_hold(uint64_t tick) {
    if (!dragged && (page==FUSION || !g.hatch) && pairing.candidate>=0 && tick-pairing.pressed>=HOLD_MS)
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
static int button_at(int x,int y);
static void action(int id);
static void pair_release(int x,int y) {
    pair_move(x,y);
    int k=slot_at(x,y), i=pairing.drag;
    pairing.drag=-1;
    down=0;
    if (pairing.start_y<LIST_TOP) {
        int dy=y-pairing.start_y;
        if (dy>=64 && dy>abs(x-pairing.start_x)) action(1);
        else if (!dragged && (page==FUSION || !g.hatch)) {
            if (page==FUSION && pressed_button && button_at(x,y)==pressed_button)
                action(pressed_button);
            else if (pressed_button==24) action(24);
            else if (k>=0 && k==slot_at(pairing.start_x,pairing.start_y)) {
                pairing.slot[k]=-1;
                until=0;
            }
        }
    } else if ((page==FUSION || !g.hatch) && i>=0 && k>=0) {
        until=0;
        pairing.slot[k]=i;
    }
}
