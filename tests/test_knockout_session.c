#include "mw_playable_race.h"
#include "mw_race_ai.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MwRaceAI ai;
static MwRaceSession session;
static MwPlayableRace race;
static MwRaceKnockoutParticipant participants[4];
static bool player_knocked;
typedef struct {
    MwRaceAIActor saved_ai[3];MwRaceKnockoutRacer source[4],saved_source[4];
    DriveState player,saved_player;bool locked,saved_locked;
    int fail_index;bool fail_begin;unsigned begins,commits,aborts,requests;
} Effects;
static Effects effects;
static void put(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void real(unsigned char *p,float f){uint32_t u;memcpy(&u,&f,4);put(p,u);}
static uint32_t crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static void fixture(unsigned char data[405],MwEventCatalog *catalog){
    memset(data,0,405);memcpy(data,"NRE1",4);put(data+4,3);put(data+8,405);
    const uint32_t h[]={1,5,3,1,128,192,392,404};for(unsigned i=0;i<8;i++)put(data+16+i*4,h[i]);
    put(data+128,100);put(data+140,3);put(data+148,3);put(data+152,1);put(data+156,5);put(data+172,3);
    for(unsigned i=0;i<5;i++){unsigned char *p=data+192+i*40;put(p,i+1);put(p+4,i?7:3);real(p+8,(float)i*10);
        if(i){real(p+24,2);real(p+28,10);real(p+32,3);}}
    put(data+392,2);put(data+396,3);put(data+400,4);put(data+12,crc(data+16,389));
    assert(mw_event_catalog_open(catalog,data,405));
}
static bool begin(void *ctx){Effects *e=ctx;e->begins++;memcpy(e->saved_ai,ai.actors,sizeof(e->saved_ai));
    memcpy(e->saved_source,e->source,sizeof(e->source));e->saved_player=e->player;e->saved_locked=e->locked;return !e->fail_begin;}
static bool apply(void *ctx,uint32_t index,uintptr_t actor){
    Effects *e=ctx;assert(index<4&&participants[index].actor==actor);e->requests++;
    MwRaceProgress *p=participants[index].progress;
    e->source[index].completed_laps=p->finished?(int32_t)p->route.laps:(int32_t)p->lap-1;
    e->source[index].finished_racing=p->finished;
    bool recalculate;assert(mw_race_knockout_apply(&e->source[index],(float[3]){10,10,10},&recalculate));
    if(recalculate){if(index==0){e->player.speed=0;e->player.lateral_speed=0;e->locked=true;}
        else assert(mw_race_ai_knockout(&ai,index-1));}
    return (int)index!=e->fail_index;
}
static void commit(void *ctx){((Effects*)ctx)->commits++;}
static void abort_effects(void *ctx){Effects *e=ctx;e->aborts++;memcpy(ai.actors,e->saved_ai,sizeof(e->saved_ai));
    memcpy(e->source,e->saved_source,sizeof(e->source));e->player=e->saved_player;e->locked=e->saved_locked;}
static MwRaceKnockoutHooks hooks={begin,apply,commit,abort_effects,&effects};
static void start(const MwEventCatalog *catalog,const MwAliasStore *aliases){
    memset(&session,0,sizeof(session));memset(&race,0,sizeof(race));memset(&ai,0,sizeof(ai));
    memset(&effects,0,sizeof(effects));effects.fail_index=-1;effects.player.speed=20;player_knocked=false;
    MwRaceKnockoutParameters params={.event=100,.laps=3,.knockouts_per_lap=1,.opponent_count=3,.opponent_keys={11,12,13}};
    assert(!mw_playable_race_prepare(&race,&session,catalog,100,aliases,1,0));
    assert(mw_playable_race_prepare_knockout(&race,&session,catalog,&params,aliases,1,0));
    assert(mw_playable_race_admit(&race,true,true,true));
    assert(!mw_race_session_start(&session)); /* Real NPC roster is mandatory. */
    ai.count=3;ai.running=true;ai.step_ready=true;ai.catalog=catalog;ai.route=session.route;
    memcpy(ai.checkpoints,session.checkpoint_keys,session.route.count*sizeof(uint32_t));ai.route.checkpoints=ai.checkpoints;
    participants[0]=(MwRaceKnockoutParticipant){1,0,&session.progress,&player_knocked,true};
    for(unsigned i=0;i<3;i++){
        ai.actors[i].admitted=true;ai.actors[i].motion.speed=20;assert(mw_race_begin(&ai.actors[i].progress,&ai.route));
        participants[i+1]=(MwRaceKnockoutParticipant){(uintptr_t)&ai.actors[i],11+i,&ai.actors[i].progress,&ai.actors[i].knocked_out,true};
    }
    participants[3].admitted=false;assert(!mw_race_session_knockout_admit(&session,participants,4));participants[3].admitted=true;
    participants[2].source_key=999;assert(!mw_race_session_knockout_admit(&session,participants,4));participants[2].source_key=12;
    assert(mw_race_session_knockout_admit(&session,participants,4));
    assert(mw_playable_race_countdown(&race,0,(float[3]){0}));
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<3;j++)effects.source[i].timers[j]=(MwRaceKnockoutTimer){1,2,1};
}
static void npc_lap(unsigned i,unsigned lap,MwRaceKnockoutOutcome *out){
    MwRaceProgress *p=&ai.actors[i].progress;
    for(size_t j=0;j<p->route.count;j++)assert(mw_race_gate(p,p->route.checkpoints[j])==MW_RACE_CHECKPOINT);
    assert(mw_race_gate(p,p->route.finish)==(lap==3?MW_RACE_FINISHED:MW_RACE_LAP));
    assert(mw_playable_race_knockout_lap(&race,participants[i+1].actor,lap,participants,4,&hooks,out));
}
static MwPlayableRaceUpdate player_lap(unsigned lap){
    assert(mw_playable_race_relocate(&race,1,(float[3]){0}));MwPlayableRaceUpdate update;
    assert(mw_playable_race_update(&race,1,(float[3]){50,0,0},1000000,&update));
    assert(update.knockout_pending&&!update.finished&&race.phase==MW_PLAYABLE_KNOCKOUT_PENDING);
    assert(session.knockout_pending_lap==lap&&session.phase==MW_SESSION_KNOCKOUT_PENDING);
    assert(update.event==(lap==3?MW_RACE_FINISH_PENDING:MW_RACE_LAP));
    return update;
}
static int never_drive(void *c,DriveState *m,float *h,DriveInput i,float dt){(void)c;(void)m;(void)h;(void)i;(void)dt;assert(0);return -1;}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char pack_bytes[4096];size_t bytes=fread(pack_bytes,1,sizeof(pack_bytes),f);assert(!ferror(f)&&feof(f));fclose(f);
    MwRaceKnockoutPack pack;assert(mw_race_knockout_pack_open(&pack,pack_bytes,bytes)&&pack.count==20);
    MwRaceKnockoutParameters original;assert(mw_race_knockout_parameters(&pack,0xfb37e4ed,&original));
    assert(original.laps==3&&original.knockouts_per_lap==1&&original.opponent_count==3);
    assert(original.opponent_keys[0]==0x653c0870&&original.opponent_keys[1]==0x20a03163&&original.opponent_keys[2]==0x0cbded38);
    MwRaceKnockoutPack sentinel=pack;for(size_t i=0;i<bytes;i++){pack_bytes[i]^=1;assert(!mw_race_knockout_pack_open(&pack,pack_bytes,bytes));assert(!memcmp(&pack,&sentinel,sizeof(pack)));pack_bytes[i]^=1;}
    unsigned char data[405];MwEventCatalog catalog;fixture(data,&catalog);MwAliasStore aliases={0};assert(mw_alias_create(&aliases,"Driver"));
    start(&catalog,&aliases);MwRaceKnockoutOutcome out;
    npc_lap(0,1,&out);assert(!out.plan.count);npc_lap(1,1,&out);assert(!out.plan.count);player_lap(1);
    /* A stable actor identity cannot be rebound to a fabricated progress
       snapshot after startup admission. */
    MwRaceProgress forged=ai.actors[2].progress;participants[3].progress=&forged;
    assert(!mw_playable_race_knockout_lap(&race,1,1,participants,4,&hooks,&out));
    participants[3].progress=&ai.actors[2].progress;
    effects.fail_begin=true;assert(!mw_playable_race_knockout_lap(&race,1,1,participants,4,&hooks,&out));
    assert(race.phase==MW_PLAYABLE_KNOCKOUT_PENDING&&!ai.actors[2].knocked_out);effects.fail_begin=false;
    effects.fail_index=3;MwRaceProgress player_before=session.progress,npc_before=ai.actors[2].progress;
    memset(&out,0xa5,sizeof(out));MwRaceKnockoutOutcome unchanged=out;
    assert(!mw_playable_race_knockout_lap(&race,1,1,participants,4,&hooks,&out));
    assert(!memcmp(&out,&unchanged,sizeof(out))&&!memcmp(&player_before,&session.progress,sizeof(player_before)));
    assert(!memcmp(&npc_before,&ai.actors[2].progress,sizeof(npc_before))&&!ai.actors[2].knocked_out&&ai.actors[2].motion.speed==20);
    assert(race.phase==MW_PLAYABLE_KNOCKOUT_PENDING&&session.phase==MW_SESSION_KNOCKOUT_PENDING);
    effects.fail_index=-1;assert(mw_playable_race_knockout_lap(&race,1,1,participants,4,&hooks,&out));
    assert(out.plan.count==1&&out.plan.racer_indices[0]==3&&ai.actors[2].knocked_out&&!ai.actors[2].progress.running);
    assert(ai.actors[2].motion.speed==0&&effects.source[3].timers[0].total_time==11);
    npc_lap(0,2,&out);player_lap(2);assert(mw_playable_race_knockout_lap(&race,1,2,participants,4,&hooks,&out));
    assert(out.plan.count==1&&out.plan.racer_indices[0]==2&&ai.actors[1].knocked_out);
    player_lap(3);assert(!session.progress.running&&session.progress.finished&&race.phase!=MW_PLAYABLE_FINISHED);
    assert(mw_playable_race_knockout_lap(&race,1,3,participants,4,&hooks,&out));
    assert(out.player_finished&&!out.player_knocked_out&&out.survivors==1&&race.phase==MW_PLAYABLE_FINISHED);
    assert(ai.actors[0].knocked_out);MwRaceAIActor frozen[3];memcpy(frozen,ai.actors,sizeof(frozen));
    MwRaceAIWork work={0};assert(mw_race_ai_step(&ai,1.f/30,never_drive,NULL,&work)&&!work.drive_calls);
    assert(!memcmp(frozen,ai.actors,sizeof(frozen)));unsigned rank=99;
    assert(mw_race_ai_rank(&ai,&session.progress,(float[3]){0},&rank)&&rank==1);
    start(&catalog,&aliases);npc_lap(0,1,&out);npc_lap(1,1,&out);npc_lap(2,1,&out);
    assert(out.player_knocked_out&&!out.player_finished&&player_knocked&&effects.locked&&effects.player.speed==0);
    assert(race.phase==MW_PLAYABLE_KNOCKED_OUT&&session.phase==MW_SESSION_KNOCKED_OUT&&!session.progress.running&&!session.progress.finished);
    puts("20 source knockout packs; real player/NPC elimination, timers, rank, final settlement and rollback: PASS");return 0;
}
