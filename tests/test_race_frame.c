#include "mw_race_frame.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static MwPlayableRace race;
static MwRaceSession session;
static MwRaceProgress npc[3];
static bool knocked[4];
static MwRaceKnockoutParticipant roster[4];
static float current[4][3];
typedef struct {unsigned begins,commits,aborts,staged,published;int reject;} Effects;
static Effects effects;
static bool begin(void *p){Effects *e=p;e->begins++;e->staged=0;return true;}
static bool apply(void *p,uint32_t i,uintptr_t actor){
    Effects *e=p;assert(i<4&&actor==roster[i].actor);
    e->staged|=1u<<i;return e->reject!=(int)i;
}
static void commit(void *p){Effects *e=p;e->commits++;e->published|=e->staged;e->staged=0;}
static void abort_frame(void *p){Effects *e=p;e->aborts++;e->staged=0;}
static MwRaceKnockoutHooks hooks={begin,apply,commit,abort_frame,&effects};
static void word(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void real(unsigned char *p,float v){uint32_t bits;memcpy(&bits,&v,4);word(p,bits);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1));}return ~c;}
static void fixture(unsigned char data[405],MwEventCatalog *catalog){
    memset(data,0,405);memcpy(data,"NRE1",4);word(data+4,3);word(data+8,405);
    const uint32_t h[]={1,5,3,1,128,192,392,404};
    for(unsigned i=0;i<8;i++)word(data+16+i*4,h[i]);
    word(data+128,100);word(data+140,3);word(data+148,3);word(data+152,1);word(data+156,5);word(data+172,3);
    for(unsigned i=0;i<5;i++){
        unsigned char *p=data+192+i*40;word(p,i+1);word(p+4,i?7:3);real(p+8,(float)i*10);
        if(i){real(p+24,2);real(p+28,10);real(p+32,3);}
    }
    word(data+392,2);word(data+396,3);word(data+400,4);word(data+12,crc(data+16,389));
    assert(mw_event_catalog_open(catalog,data,405));
}
static void start(const MwEventCatalog *catalog){
    memset(&race,0,sizeof(race));memset(&session,0,sizeof(session));memset(npc,0,sizeof(npc));
    memset(knocked,0,sizeof(knocked));memset(current,0,sizeof(current));effects=(Effects){.reject=-1};
    MwAliasStore aliases={0};assert(mw_alias_create(&aliases,"FRAME"));
    MwRaceKnockoutParameters params={.event=100,.laps=3,.knockouts_per_lap=1,.opponent_count=3,.opponent_keys={201,202,203}};
    assert(mw_playable_race_prepare_knockout(&race,&session,catalog,&params,&aliases,1000,0));
    for(unsigned i=0;i<4;i++){
        if(i)assert(mw_race_begin(npc+i-1,&session.route));
        roster[i]=(MwRaceKnockoutParticipant){1000+i,i?200+i:0,i?npc+i-1:&session.progress,knocked+i,true};
    }
    assert(mw_race_session_knockout_admit(&session,roster,4));
    assert(mw_playable_race_admit(&race,true,true,true));
    assert(mw_playable_race_countdown(&race,0,current[0]));
}
static void motions(const float x[4],MwRaceFrameMotion m[4]){
    for(unsigned i=0;i<4;i++){
        m[i]=(MwRaceFrameMotion){.actor=1000+i,.to_source={x[i],0,0}};
        memcpy(m[i].from_source,current[i],12);
    }
}
static MwRaceFrameResult move(const float x[4]){
    MwRaceFrameMotion motion[4];motions(x,motion);MwRaceFrameResult out;
    assert(mw_race_frame_step(&race,1000,motion,4,1000000,roster,&hooks,&out));
    for(unsigned i=0;i<4;i++)memcpy(current[i],motion[i].to_source,12);
    return out;
}
int main(void){
    unsigned char bytes[405];MwEventCatalog catalog;fixture(bytes,&catalog);
    start(&catalog);
    MwRaceFrameResult out=move((float[4]){50,55,60,45});
    assert(out.lap_notifications==3&&out.eliminated==1&&!out.player_knocked_out&&!out.player_finished);
    assert(!knocked[0]&&!knocked[1]&&!knocked[2]&&knocked[3]);
    assert(session.progress.lap==2&&npc[0].lap==2&&npc[1].lap==2&&npc[2].lap==1);
    assert(npc[2].elapsed_us<1000000&&!npc[2].running);
    assert(effects.begins==1&&effects.commits==1&&!effects.aborts&&effects.published==8);
    uint64_t frozen=npc[2].elapsed_us;
    (void)move((float[4]){0,0,0,0});out=move((float[4]){50,55,60,45});
    assert(out.player_knocked_out&&!out.player_finished&&race.phase==MW_PLAYABLE_KNOCKED_OUT);
    assert(npc[2].elapsed_us==frozen);
    /* Faster player survives every round and wins only after final settlement. */
    start(&catalog);out=move((float[4]){80,60,55,50});assert(!out.player_finished&&knocked[3]);
    (void)move((float[4]){0,0,0,0});out=move((float[4]){80,60,55,50});assert(!out.player_finished&&knocked[2]);
    (void)move((float[4]){0,0,0,0});out=move((float[4]){80,60,55,50});
    assert(out.player_finished&&!out.player_knocked_out&&knocked[1]&&race.phase==MW_PLAYABLE_FINISHED);
    assert(session.progress.finished&&out.finish_fraction>0&&out.finish_fraction<1);
    /* Same-time entries deterministically retain source roster order. */
    start(&catalog);out=move((float[4]){50,50,50,50});assert(knocked[3]&&npc[2].lap==1);
    /* Rejection after earlier accepted gates rolls back the whole frame. */
    start(&catalog);effects.reject=3;
    MwRaceSession old_session=session;MwPlayableRace old_race=race;MwRaceProgress old_npc[3];memcpy(old_npc,npc,sizeof(npc));
    MwRaceFrameMotion motion[4];motions((float[4]){50,55,60,45},motion);
    MwRaceFrameResult result,sentinel;memset(&result,0x5a,sizeof(result));sentinel=result;
    assert(!mw_race_frame_step(&race,1000,motion,4,1000000,roster,&hooks,&result));
    assert(!memcmp(&session,&old_session,sizeof(session))&&!memcmp(&race,&old_race,sizeof(race)));
    assert(!memcmp(npc,old_npc,sizeof(npc))&&!memcmp(&result,&sentinel,sizeof(result)));
    assert(!knocked[3]&&effects.aborts==1&&!effects.commits&&!effects.published&&!effects.staged);
    puts("Race frame: chronological four-car gates, source elimination, ties, full win/loss, frozen clocks and whole-frame rollback PASS");
    return 0;
}
