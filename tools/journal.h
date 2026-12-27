#pragma once
enum { CATALOG, FAMILY, MEDALS, MEMORIES, LOGBOOK };
static int section, leaf, child_page;
static uint32_t family_focus;
static uint64_t paid_at;
static int payout;
static const WCHAR *tails[]={L"标准",L"舒展",L"短尾",L"长尾"};
static const WCHAR *tones[]={L"原色",L"冰蓝",L"珊瑚",L"琥珀",L"薄荷",L"紫晶",L"桃红",L"珍珠"};
static int relatives(void) { return g.tank.count+g.stored+g.journal.memories; }
static Pet *relative(int i) {
    int n=g.tank.count+g.stored;
    return i<n?g.pet+i:g.journal.past+(i-n);
}
static int family_index(uint32_t id) {
    for (int i=0;i<relatives();i++) if (relative(i)->uid==id) return i;
    return -1;
}
static int leaves(void) {
    int n[]={SPECIES,relatives(),1,g.journal.memories,(g.journal.events+4)/5};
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
static void family_page(Pet *p) {
    portrait(p->species,p->genes,76,182);
    label(166,178,695,44,normal,white,false,L"%ls   #%04u    ·    Lv.%d    ·    %ls",name(p),p->uid,level(p),traits[p->trait]);
    label(166,221,700,34,small,muted,false,L"%ls    ·    相伴 %lld 天    ·    亲密 %d    ·    %ls",species[p->species],(long long)(p->age/DAY),p->bond,
        section==MEMORIES || leaf>=g.tank.count+g.stored?L"留在回忆中":leaf>=g.tank.count?L"收纳中":p->health==1?L"休眠中":L"在缸");
    feature_row(p->genes,80,287,270);
    for (int k=0;k<2;k++) {
        int x=80+k*408, i=family_index(p->parents[k]);
        rect(x,368,388,90,navy,16);
        if (i<0) {
            if (p->parents[k]) label(x+20,390,345,44,small,muted,false,L"亲代 #%04u    ·    暂无记录",p->parents[k]);
            else label(x+20,390,345,44,small,muted,false,L"亲代 %ls    ·    无记录",k?L"乙":L"甲");
        } else {
            Pet *a=relative(i);
            label(x+20,376,352,36,small,white,false,L"亲代 %ls    #%04u   %ls",k?L"乙":L"甲",a->uid,name(a));
            if (a->parents[0]) label(x+20,411,352,36,small,muted,false,L"祖代   #%04u    #%04u",a->parents[0],a->parents[1]);
            else label(x+20,411,352,36,small,muted,false,L"初代    ·    轻点查看");
            buttons[count].r=(RECT){x,368,x+388,458};
            buttons[count++].id=500+i;
        }
    }
    if (family_focus!=p->uid) { family_focus=p->uid; child_page=0; }
    int kids=0;
    int children[PETS+HISTORY];
    for (int i=0;i<relatives();i++) {
        Pet *c=relative(i);
        if (c->parents[0]!=p->uid && c->parents[1]!=p->uid) continue;
        children[kids++]=i;
    }
    int pages=max(1,(kids+4)/5);
    child_page%=pages;
    for (int k=0;k<5 && child_page*5+k<kids;k++) {
        int index=children[child_page*5+k];
        WCHAR number[24];
        swprintf(number,24,L"#%04u",relative(index)->uid);
        button(220+k*110,471,102,500+index,number,false);
    }
    if (pages>1) button(776,471,96,42,L"更多",false);
    label(80,471,140,54,small,muted,false,L"子代   %d",kids);
}
static void book_page(void) {
    const WCHAR *tabs[]={L"图鉴",L"族谱",L"成就",L"纪念",L"日志"};
    Journal *j=&g.journal;
    leaf=min(leaf,leaves()-1);
    rect(0,0,960,640,RGB(7,16,27),0);
    label(42,14,220,54,title,white,false,L"水族手记");
    int rate=0;
    for (int i=0;i<g.tank.count;i++) rate+=income(g.pet+i);
    label(290,18,410,46,small,muted,true,L"余额 %d    ·    当前 %.2f 金币 / 天",g.coins,rate/100.);
    WCHAR wallet[52];
    int gold=(int)(j->bank/BANK_UNIT);
    swprintf(wallet,52,L"领取  %d / %d",gold,BANK_LIMIT);
    button(704,16,218,32,wallet,gold>0);
    for (int i=0;i<5;i++) button(40+i*178,88,168,33+i,tabs[i],section==i);
    rect(40,160,880,382,RGB(13,32,48),22);
    if (section==CATALOG) catalog_page();
    else if (section==FAMILY && relatives()) family_page(relative(leaf));
    else if (section==MEMORIES && j->memories) family_page(j->past+leaf);
    else if (section==MEDALS) {
        const WCHAR *goals[]={L"收集 5 个品种",L"点亮全部品种",L"达到 15 级",L"达到 30 级",L"亲密度达到 100",L"首次孵化",L"发现遗传变体",L"陪伴满 30 天"};
        for (int i=0;i<8;i++) {
            int x=68+i%2*420,y=182+i/2*74;
            bool done=(j->awards>>i)&1;
            rect(x,y,400,60,done?RGB(19,67,77):navy,12);
            label(x+20,y,260,60,small,white,false,L"%ls",goals[i]);
            label(x+273,y,110,60,small,done?mint:muted,true,done?L"已达成":L"未达成");
        }
        label(70,478,820,44,small,muted,true,L"累计孵化 %d 只     ·     已领取 %d 金币",j->total,j->claimed);
    } else if (section==LOGBOOK && j->events) {
        const WCHAR *verbs[]={L"加入鱼缸",L"破壳而出",L"进入休眠",L"离开鱼缸",L"苏醒",L"领取收益",L"时间推进"};
        for (int k=0;k<5 && leaf*5+k<j->events;k++) {
            Event e=j->log[leaf*5+k];
            WCHAR date[32]; date_text(date,e.time);
            int y=178+70*k;
            label(76,y,270,56,small,muted,false,L"%ls",date);
            if (e.kind<=WOKEN) label(360,y,490,56,normal,white,false,L"%ls  #%04d    %ls",species[e.species],e.value,verbs[e.kind]);
            else label(360,y,490,56,normal,mint,false,L"%ls   %d %ls",verbs[e.kind],e.value,e.kind==AWAY?L"小时":L"金币");
        }
    } else label(70,305,820,62,normal,muted,true,L"暂时没有记录");
    if (leaves()>1) {
        button(40,562,112,38,L"〈",false);
        button(808,562,112,39,L"〉",false);
    }
    label(160,562,640,54,small,muted,true,L"%02d  /  %02d      ·      下滑返回展示台",leaf+1,leaves());
    if (paid_at>now) label(182,6+(int)(paid_at-now)/35,154,34,normal,RGB(255,205,104),true,L"+ %d 金币",payout);
}
static void book_action(int id) {
    if (id==32) {
        int amount=claim(&g);
        if (amount) { payout=amount; paid_at=now+1300; save(); }
        else notice("暂无可领取收益");
    } else if (id>=33 && id<=37) {
        section=id-33;
        leaf=section==FAMILY?selected:section==CATALOG && g.tank.count?g.pet[selected].species:0;
    } else if (id==38 || id==39) turn_leaf(id==38?-1:1);
    else if (id==42) child_page++;
    else if (id>=500 && id-500<relatives()) { section=FAMILY; leaf=id-500; }
}
