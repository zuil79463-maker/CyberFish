#pragma once

static const WCHAR *fusion_value(uint32_t dna,int k) {
    if (k==2) return tails[gene(dna,TAIL)&3];
    return tones[gene(dna,k==0?BODY:FIN)];
}
static void fusion_card(int i,int x,int y,bool chosen) {
    Pet *p=g.pet+i;
    rect(x,y,CARD_W,CARD_H,chosen?mint:RGB(33,58,75),18);
    rect(x+2,y+2,CARD_W-4,CARD_H-4,chosen?RGB(15,46,60):RGB(15,32,48),16);
    portrait(p->species,p->genes,x+10,y+18);
    label(x+90,y+14,120,36,normal,white,false,L"%.5ls",name(p));
    label(x+207,y+14,74,36,small,chosen?mint:muted,true,L"#%u",p->uid);
    label(x+90,y+56,194,36,small,muted,false,L"%ls · %ls · %ls",
          fusion_value(p->genes,0),fusion_value(p->genes,1),fusion_value(p->genes,2));
}
static void draw_fusion(void) {
    const WCHAR *keys[]={L"体色",L"鳍色",L"尾型"};
    int *slots=pairing.slot;
    const char *error=fusion_error(&g,slots);
    int hover=pairing.drag>=0?slot_at(pairing.x,pairing.y):-1;
    rect(0,0,960,640,RGB(7,16,27),0);
    label(36,16,380,56,title,white,false,L"特征合成");
    label(536,18,210,52,normal,mint,true,L"%d 金币",g.coins);
    label(768,18,156,52,small,muted,true,L"上区下滑返回");
    label(38,66,884,36,small,muted,false,L"三只同种宠物各提供一项特征    ·    原鱼保留    ·    新鱼 Lv.1");
    for (int k=0;k<3;k++) {
        int x=36+300*k;
        Pet *p=slots[k]>=0 && slots[k]<g.tank.count+g.stored?g.pet+slots[k]:NULL;
        rect(x,112,CARD_W,112,p || hover==k?mint:RGB(46,88,106),20);
        rect(x+2,114,CARD_W-4,108,hover==k?RGB(22,73,85):RGB(16,38,54),18);
        if (p) portrait(p->species,p->genes,x+12,132);
        else label(x+12,132,72,72,title,muted,true,L"＋");
        label(x+96,128,68,34,small,muted,false,L"%ls",keys[k]);
        if (p) label(x+151,128,129,34,small,muted,true,
                     slots[k]>=g.tank.count?L"收纳 #%u":L"在缸 #%u",p->uid);
        label(x+96,164,176,42,normal,p?mint:white,false,L"%ls",p?fusion_value(p->genes,k):L"拖入宠物");
    }
    rect(36,230,886,90,RGB(13,29,43),20);
    if (!error) {
        uint32_t dna=fusion_genes(&g,slots);
        portrait(g.pet[slots[0]].species,dna,48,239);
        label(136,248,384,54,normal,mint,false,L"%ls  ·  %ls  ·  %ls",
              fusion_value(dna,0),fusion_value(dna,1),fusion_value(dna,2));
        button(672,248,250,44,L"确认合成",true);
    } else {
        WCHAR reason[80]={0};
        MultiByteToWideChar(CP_UTF8,0,error,-1,reason,80);
        label(56,248,444,54,normal,muted,false,L"%ls",reason);
        rect(672,248,250,54,navy,16);
        label(672,248,250,54,normal,muted,true,L"确认合成");
    }
    label(502,248,162,54,normal,RGB(255,207,103),true,L"%d 金币",FUSION_COST);
    WCHAR tank[32],box[32];
    swprintf(tank,32,L"在缸  %d",g.tank.count);
    swprintf(box,32,L"收纳箱  %d",g.stored);
    button(36,327,148,47,tank,!pairing.stored);
    button(194,327,164,48,box,pairing.stored);
    label(374,327,548,54,small,muted,true,L"可混选    ·    长按拖入槽位    ·    轻点槽位移除");
    if (!candidate_count())
        label(36,456,886,70,normal,muted,true,pairing.stored?L"收纳箱为空":L"鱼缸为空");
    draw_candidates(false);
}
