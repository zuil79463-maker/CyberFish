// Persistent collection and economy. Monetary fractions are hundredths of a coin-day per second.
void log_event(Game *g,int64_t at,int kind,int value,int species) {
    Journal *j=&g->journal;
    int pos=0;
    while (pos<j->events && j->log[pos].time>at) pos++;
    if (pos==EVENTS) return;
    if (j->events<EVENTS) j->events++;
    memmove(j->log+pos+1,j->log+pos,(j->events-pos-1)*sizeof(Event));
    j->log[pos]=(Event){at,kind,value,species};
}
void record_pet(Game *g,const Pet *p,int64_t when) {
    Discovery *d=g->journal.book+p->species;
    if (!d->colors) d->first=when;
    d->colors|=1u<<gene(p->genes,BODY);
    d->tails|=1u<<(gene(p->genes,TAIL)&3);
    d->fins|=1u<<gene(p->genes,FIN);
    if (p->age>d->oldest) d->oldest=p->age;
    int size=growth(p),lv=level(p);
    if (lv>d->best) d->best=lv;
    if (size>d->largest) d->largest=size;
    int kinds=0;
    for (int i=0;i<SPECIES;i++) kinds+=!!g->journal.book[i].colors;
    g->journal.awards|=(kinds>=5) | ((kinds==SPECIES)<<1) | ((lv>=15)<<2) |
        ((lv==MAX_LEVEL)<<3) | ((p->bond>=100)<<4) |
        ((p->genes!=0)<<6) | ((p->age>=30*DAY)<<7);
}
void remember(Game *g,const Pet *p) {
    Journal *j=&g->journal;
    record_pet(g,p,0);
    if (j->memories<HISTORY) j->memories++;
    memmove(j->past+1,j->past,(j->memories-1)*sizeof(Pet));
    j->past[0]=*p;
}
void record_hatch(Game *g,const Pet *p) {
    uint8_t *seen=g->hatched[p->species];
    seen[BODY]|=1u<<gene(p->genes,BODY);
    seen[FIN]|=1u<<gene(p->genes,FIN);
}
// Uniform selection among the set bits of a nonempty mask.
static int pick_feature(unsigned mask) {
    int choice=0,n=0;
    for (int i=0;mask;i++,mask>>=1)
        if ((mask&1) && !(rand()%++n)) choice=i;
    return choice;
}
// Tenths of a percent. The older pair earns up to 20 extra percentage points.
int triple_per_mille(const Pet *a,const Pet *b) {
    int high=level(a)>level(b)?level(a):level(b);
    int64_t days=(a->age/2+b->age/2+(a->age%2+b->age%2)/2)/DAY;
    int extra=days>=BREED_AGE+40?40:clamp((int)days-BREED_AGE,0,40);
    return 100+20*clamp(high-BREED_LEVEL,0,MAX_LEVEL-BREED_LEVEL)+5*extra;
}
static void inherit_genes(Game *g,const Pet *a,const Pet *b) {
    const uint8_t *seen=g->hatched[a->species];
    unsigned missing[]={254u & ~seen[BODY],254u & ~seen[FIN]};
    int triple=triple_per_mille(a,b);
    // Reject the incomplete bucket at the end of the RNG range.
    int roll;
    do { roll=rand(); } while (roll>=RAND_MAX-RAND_MAX%1000);
    roll%=1000;
    int count=roll<triple?3:roll<triple+300?2:1;
    // Reserve one missing color within the rolled count, never as a bonus fourth roll.
    int forced=-1;
    if (missing[BODY] || missing[FIN])
        forced=!missing[BODY]?FIN:!missing[FIN]?BODY:rand()%2;
    unsigned slots=forced<0?0u:1u<<forced;
    for (int n=forced>=0;n<count;n++) slots|=1u<<pick_feature(7u&~slots);

    uint32_t dna=0;
    const int loci[]={BODY,FIN,TAIL};
    int high=level(a)>level(b)?level(a):level(b);
    for (int k=0;k<3;k++) {
        if (!(slots&(1u<<k))) continue;
        int i=loci[k];
        unsigned pool=i==TAIL?14u:254u;
        if (k==forced) pool=missing[k];
        unsigned parents=(1u<<gene(a->genes,i))|(1u<<gene(b->genes,i));
        unsigned inherited=pool&parents;
        if (inherited && rand()%100>=high-5) pool=inherited;
        else if (pool&~parents) pool&=~parents;
        dna|=(unsigned)pick_feature(pool)<<(3*i);
    }
    g->journal.egg=dna;
    g->trait=rand()%4 ? (rand()%2?a:b)->trait : rand()%TRAITS;
}
// Hundredths of a coin per day. Integrate before each hourly change in health/mood.
int income(const Pet *p) {
    return p->health<=1?0:2*(1+(level(p)-1)/5)*(p->health/2+clamp(p->mood,0,100)/4+25+clamp(p->bond,0,100)/4);
}
static void earn(Game *g,const Pet *p,int64_t seconds) {
    g->journal.bank+=income(p)*seconds;
    if (g->journal.bank>(int64_t)BANK_LIMIT*BANK_UNIT)
        g->journal.bank=(int64_t)BANK_LIMIT*BANK_UNIT;
}
// In the same order as the unlock bits in record_pet and the hatch event.
const int medal_gold[MEDAL_COUNT]={50,250,100,500,50,150,100,200};
int claim_medal(Game *g,int index) {
    if ((unsigned)index>=MEDAL_COUNT || !(pending_medals(&g->journal)&(1u<<index))) return 0;
    int gold=medal_gold[index];
    if (g->coins>INT_MAX-gold) return 0;
    g->journal.awards|=1u<<(MEDAL_COUNT+index);
    g->coins+=gold;
    return gold;
}
int claim(Game *g) {
    int amount=(int)(g->journal.bank/BANK_UNIT);
    if (!amount || g->coins>INT_MAX-amount) return 0;
    g->coins+=amount;
    g->journal.bank%=BANK_UNIT;
    g->journal.claimed+=amount;
    log_event(g,g->stamp,COLLECTED,amount,0);
    return amount;
}
