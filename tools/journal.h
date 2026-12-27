#pragma once
enum { CATALOG, MEDALS, MEMORIES, LOGBOOK, TAB_COUNT };
enum { MEDAL_BUTTON=60 };
static int section, leaf;
static uint64_t paid_at;
static int payout;
static const WCHAR *tails[]={L"标准",L"舒展",L"短尾",L"长尾"};
static const WCHAR *tones[]={L"原色",L"冰蓝",L"珊瑚",L"琥珀",L"薄荷",L"紫晶",L"桃红",L"珍珠"};
static int leaves(void) {
    int n[]={SPECIES,1,g.journal.memories,1};
    return max(1,n[section]);
}
static void turn_leaf(int dir) { leaf=(leaf+dir+leaves())%leaves(); }
static void date_text(WCHAR *text,int64_t when) {
    time_t t=when;
    struct tm *date=when?localtime(&t):NULL;
    if (date) wcsftime(text,32,L"%Y-%m-%d  %H:%M",date);
    else wcscpy(text,L"早期存档");
}
static void discoveries(int x,int y,const WCHAR *title_text,unsigned mask,const WCHAR **items,int n) {
    label(x,y,98,38,small,muted,false,L"%ls",title_text);
    for (int i=0;i<n;i++) {
        bool seen=(mask>>i)&1;
        rect(x+108+i*74,y,66,38,seen?RGB(22,63,74):navy,10);
        label(x+108+i*74,y,66,38,small,seen?mint:muted,true,L"%ls",seen?items[i]:L"·");
    }
}
static void catalog_page(void) {
    Discovery *d=g.journal.book+leaf;
    label(78,185,420,46,title,white,false,L"%02d    %ls",leaf+1,d->colors?species[leaf]:L"未发现");
    if (!d->colors) {
        label(80,286,800,68,title,muted,true,L"？");
        label(80,364,800,44,normal,muted,true,L"在水族商店购买后，点亮这个品种");
        return;
    }
    WCHAR date[32];
    date_text(date,d->first);
    portrait(leaf,0,792,181);
    label(80,236,700,40,small,muted,false,L"初遇   %ls    ·    成功孵化  %d 只",date,d->born);
    label(80,284,800,42,normal,white,false,L"最高 Lv.%d       最大体型 %d%%       最长陪伴 %lld 天",d->best,d->largest,(long long)(d->oldest/DAY));
    discoveries(80,345,L"体色",d->colors,tones,8);
    discoveries(80,406,L"鳍色",d->fins,tones,8);
    discoveries(80,467,L"尾型",d->tails,tails,4);
}
static void feature_row(uint32_t dna,int x,int y,int step) {
    static const WCHAR *keys[]={L"体色",L"鳍色",L"尾型"};
    const WCHAR *values[]={tones[gene(dna,BODY)],tones[gene(dna,FIN)],
                           tails[gene(dna,TAIL)&3]};
    for (int i=0;i<3;i++) {
        int left=x+i*step;
        rect(left,y,step-12,42,navy,12);
        int mid=left+(step-12)/2;
        label(mid-60,y,48,42,small,muted,true,L"%ls",keys[i]);
        label(mid+12,y,48,42,small,mint,true,L"%ls",values[i]);
    }
}
static void memory_page(Pet *p) {
    portrait(p->species,p->genes,82,204);
    label(178,202,690,44,normal,white,false,L"%ls   #%04u    ·    Lv.%d",name(p),p->uid,level(p));
    label(178,246,690,34,small,muted,false,L"%ls    ·    %ls",species[p->species],traits[p->trait]);
    label(80,318,800,44,normal,white,false,L"相伴 %lld 天 %lld 小时      ·      亲密 %d      ·      %lld XP",
          (long long)(p->age/DAY),(long long)(p->age/3600%24),p->bond,(long long)p->xp);
    feature_row(p->genes,80,413,270);
}
enum { LOG_TOP=172, LOG_ROW=50, LOG_ROWS=8, LOG_HEIGHT=LOG_ROWS*LOG_ROW };
static int log_offset, log_origin;
static void scroll_log(int offset) {
    log_offset=max(0,min(offset,g.journal.events*LOG_ROW-LOG_HEIGHT));
}
static void log_page(const Journal *j) {
    static const WCHAR *verbs[]={L"加入鱼缸",L"破壳而出",L"进入休眠",L"离开鱼缸",L"苏醒",L"领取收益",L"时间推进"};
    scroll_log(log_offset);
    int first=log_offset/LOG_ROW;
    int end=min(j->events,(log_offset+LOG_HEIGHT+LOG_ROW-1)/LOG_ROW);
    int state=SaveDC(screen);
    IntersectClipRect(screen,52,LOG_TOP,896,LOG_TOP+LOG_HEIGHT);
    for (int k=first;k<end;k++) {
        Event e=j->log[k];
        WCHAR date[32];
        date_text(date,e.time);
        int y=LOG_TOP+k*LOG_ROW-log_offset;
        if (k%2) rect(56,y,836,LOG_ROW,navy,8);
        label(76,y,260,LOG_ROW,small,muted,false,L"%ls",date);
        if (e.kind<=WOKEN) {
            label(348,y,270,LOG_ROW,normal,white,false,L"%ls  #%04d",species[e.species],e.value);
            label(627,y,245,LOG_ROW,small,white,true,L"%ls",verbs[e.kind]);
        } else {
            label(348,y,270,LOG_ROW,normal,white,false,L"%ls",verbs[e.kind]);
            label(627,y,245,LOG_ROW,small,mint,true,L"%d %ls",e.value,e.kind==AWAY?L"小时":L"金币");
        }
    }
    RestoreDC(screen,state);
    if (!j->events) label(70,330,820,62,normal,muted,true,L"暂时没有记录");
    if (j->events>LOG_ROWS) {
        int h=LOG_HEIGHT*LOG_ROWS/j->events;
        int top=log_offset*(LOG_HEIGHT-h)/(j->events*LOG_ROW-LOG_HEIGHT);
        rect(902,LOG_TOP,6,LOG_HEIGHT,navy,6);
        rect(902,LOG_TOP+top,6,h,mint,6);
    }
    label(40,584,880,52,small,muted,true,L"%d – %d / %d 条     ·     上下滑动浏览     ·     顶部下滑返回",
          j->events?first+1:0,end,j->events);
}
static void book_page(void) {
    const WCHAR *tabs[]={L"图鉴",L"成就",L"纪念",L"日志"};
    Journal *j=&g.journal;
    leaf=min(leaf,leaves()-1);
    rect(0,0,960,640,RGB(7,16,27),0);
    label(42,14,220,54,title,white,false,L"水族手记");
    int rate=0;
    for (int i=0;i<g.tank.count;i++) rate+=income(g.pet+i);
    label(290,18,410,46,small,muted,true,L"余额 %d    ·    当前 %.2f 金币 / 天",g.coins,rate/100.);
    int gold=(int)(j->bank/BANK_UNIT);
    label(704,16,218,54,small,gold?RGB(255,211,54):muted,true,L"缸底金币  %d / %d",gold,BANK_LIMIT);
    for (int i=0;i<TAB_COUNT;i++) button(40+i*223,88,211,33+i,tabs[i],section==i);
    if (pending_medals(j)) rect(455,94,10,10,RGB(255,205,104),10);
    rect(40,160,880,section==LOGBOOK?424:382,RGB(13,32,48),22);
    if (section==CATALOG) catalog_page();
    else if (section==MEMORIES && j->memories) memory_page(j->past+leaf);
    else if (section==MEDALS) {
        const WCHAR *goals[]={L"收集 5 个品种",L"点亮全部品种",L"达到 15 级",L"达到 30 级",L"亲密度达到 100",L"首次孵化",L"发现遗传变体",L"陪伴满 30 天"};
        unsigned pending=pending_medals(j);
        int paid=0,available=0;
        for (int i=0;i<MEDAL_COUNT;i++) {
            int x=68+i%2*420,y=182+i/2*74;
            bool done=j->awards&(1u<<i),ready=pending&(1u<<i);
            rect(x,y,400,60,ready?RGB(19,67,77):navy,12);
            label(x+16,y,165,60,small,white,false,L"%ls",goals[i]);
            label(x+175,y,104,60,small,RGB(255,205,104),true,L"%d 金币",medal_gold[i]);
            if (ready) {
                button(x+287,y+3,108,MEDAL_BUTTON+i,L"领取",true);
                available+=medal_gold[i];
            } else {
                label(x+287,y,108,60,small,done?mint:muted,true,done?L"已领取":L"未达成");
                if (done) paid+=medal_gold[i];
            }
        }
        label(70,478,820,44,small,muted,true,L"成就奖励    ·    已领取 %d 金币    ·    待领取 %d 金币",paid,available);
    } else if (section==LOGBOOK) {
        log_page(j);
    } else label(70,305,820,62,normal,muted,true,L"暂时没有记录");
    if (leaves()>1) {
        button(40,562,112,38,L"〈",false);
        button(808,562,112,39,L"〉",false);
    }
    if (section!=LOGBOOK) label(160,562,640,54,small,muted,true,L"%02d  /  %02d      ·      下滑返回展示台",leaf+1,leaves());
    if (paid_at>now) label(182,6+(int)(paid_at-now)/35,154,34,normal,RGB(255,205,104),true,L"+ %d 金币",payout);
}
static void book_action(int id) {
    if (section==MEDALS && id>=MEDAL_BUTTON && id<MEDAL_BUTTON+MEDAL_COUNT) {
        int index=id-MEDAL_BUTTON;
        if (!(pending_medals(&g.journal)&(1u<<index))) return;
        uint32_t previous=g.journal.awards;
        int amount=claim_medal(&g,index);
        if (!amount) { notice("金币已满"); return; }
        if (!write_save(&g)) {
            g.coins-=amount;
            g.journal.awards=previous;
            notice("保存失败，奖励尚未领取");
            return;
        }
        payout=amount;
        paid_at=now+1300;
    } else if (id>=33 && id<33+TAB_COUNT) {
        section=id-33;
        log_offset=0;
        leaf=section==CATALOG && g.tank.count?g.pet[selected].species:0;
    } else if (id==38 || id==39) turn_leaf(id==38?-1:1);
}
