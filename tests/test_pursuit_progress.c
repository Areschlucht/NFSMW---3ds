#include "mw_pursuit_progress.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MwPursuitProgress progress,copy;
static unsigned index_type(const MwPursuitProgress *s,uint32_t key){for(unsigned i=0;i<s->type_count;i++)if(s->types[i].key==key)return i;assert(0);return 0;}
static unsigned index_goal(const MwPursuitProgress *s,uint32_t key){for(unsigned i=0;i<s->milestone_count;i++)if(s->milestones[i].challenge_key==key)return i;assert(0);return 0;}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char pack_data[32768];size_t bytes=fread(pack_data,1,sizeof(pack_data),f);assert(feof(f)&&!ferror(f));fclose(f);
    MwPursuitProgressPack pack;assert(mw_pursuit_progress_pack_open(&pack,pack_data,bytes));
    assert(pack.types==30&&pack.milestones==55&&pack.traps==39&&pack.cops==12&&pack.levels==21);
    assert(mw_pursuit_progress_start(&progress,&pack,1,0x1234,0));assert(mw_pursuit_progress_enable_bin(&progress,15));
    for(unsigned i=0;i<progress.trap_count;i++)if(progress.traps[i].bin==15)assert((progress.traps[i].flags&3)==3);
    unsigned damaged=index_goal(&progress,0x462e0490),length=index_goal(&progress,0x0bda7649),evasion=index_goal(&progress,0x256eb1b0);
    assert(progress.milestones[damaged].required==2&&progress.milestones[length].required==120&&progress.milestones[evasion].required==240);
    uint64_t run,seq=0;assert(mw_pursuit_progress_begin(&progress,&run));
    MwPursuitProgressChange change;
    assert(mw_pursuit_progress_cop_damaged(&progress,run,++seq,100,true,true,&change));
    assert(progress.milestones[damaged].state==2&&progress.total_bounty==0);
    copy=progress;assert(!mw_pursuit_progress_cop_damaged(&progress,run,seq+1,100,true,true,&change));assert(!memcmp(&copy,&progress,sizeof(copy)));
    assert(mw_pursuit_progress_cop_damaged(&progress,run,++seq,101,true,true,&change));
    assert(progress.milestones[damaged].state==3&&progress.total_bounty==0);
    /* Real freeworld heat1 profileE1A5CE21 pays100 per actual ten-second boundary. */
    for(unsigned i=0;i<1201;i++)assert(mw_pursuit_progress_tick(&progress,&pack,run,++seq,.1f,0xe1a5ce21,0,true,true,0,&change));
    assert(progress.milestones[length].state==3&&progress.milestones[evasion].state==2&&progress.pending_normal==1200);
    float duration=progress.duration;int32_t pending=progress.pending_normal;
    assert(mw_pursuit_progress_tick(&progress,&pack,run,++seq,.1f,0xe1a5ce21,2,true,true,0,&change));
    assert(progress.duration==duration&&progress.pending_normal==pending); /* Cooldown never earns extra time bounty. */
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,200,0xbb9b2938,1,0xe1a5ce21,true,true,0,&change));
    assert(progress.pending_cop==250&&progress.cop_bonus_multiplier==1&&progress.cop_bonus_timer==10);
    copy=progress;assert(!mw_pursuit_progress_cop_destroyed(&progress,&pack,run,seq+1,200,0xbb9b2938,1,0xe1a5ce21,true,true,0,&change));assert(!memcmp(&copy,&progress,sizeof(copy)));
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,201,0xbb9b2938,1,0xe1a5ce21,true,true,0,&change));
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,202,0xbb9b2938,1,0xe1a5ce21,true,true,0,&change));
    assert(progress.pending_cop==1500&&progress.cop_bonus_multiplier==3&&progress.total_bounty==0);
    /* Source manager observes actual owner counters, then its internally
       accumulated pending bounty; observing neither awards nor completes. */
    MwPursuitCostCounters counters={.cops_destroyed=3,.cops_damaged=2,.cop_cars_deployed=4};
    assert(mw_pursuit_progress_observe(&progress,run,++seq,&counters,20000,true,&change));
    assert(progress.types[index_type(&progress,0xfd989a3a)].current==16500);
    assert(progress.types[index_type(&progress,0xdcfc0710)].current==20000);
    assert(progress.types[index_type(&progress,0x2377e50d)].current==2700&&!change.bounty_awarded);
    assert(mw_pursuit_progress_activate_speedtrap(&progress,0xa3d3f573));
    assert(!mw_pursuit_progress_trigger_speedtrap(&progress,&pack,seq+1,0xa3d3f573,200,true,true,&change)); /* Real pursuit blocks standalone traps. */
    unsigned char save[MW_PURSUIT_PROGRESS_SAVE_BYTES];assert(mw_pursuit_progress_save(&progress,save,sizeof(save)));
    assert(mw_pursuit_progress_load(&copy,&pack,1,save,sizeof(save))&&!memcmp(&copy,&progress,sizeof(copy)));
    assert(!mw_pursuit_progress_load(&copy,&pack,2,save,sizeof(save)));
    for(unsigned i=0;i<1024;i++){unsigned at=(i*7919u)%sizeof(save);save[at]^=1;assert(!mw_pursuit_progress_load(&copy,&pack,1,save,sizeof(save)));save[at]^=1;}
    assert(mw_pursuit_progress_end(&progress,&pack,run,++seq,true,progress.duration,true,&change));
    assert(change.bounty_awarded==17700&&progress.total_bounty==17700&&!progress.pending_normal&&!progress.pending_cop&&progress.evaded_count==1);
    uint32_t challenges,bounty;assert(mw_pursuit_progress_summary(&progress,15,&challenges,&bounty)&&challenges==3&&bounty==17700);
    copy=progress;assert(!mw_pursuit_progress_end(&progress,&pack,run,seq+1,true,duration,true,&change));assert(!memcmp(&copy,&progress,sizeof(copy)));
    assert(mw_pursuit_progress_trigger_speedtrap(&progress,&pack,++seq,0xa3d3f573,130,true,true,&change)&&!change.bounty_awarded);
    assert(mw_pursuit_progress_trigger_speedtrap(&progress,&pack,++seq,0xa3d3f573,130.01f,true,true,&change)&&change.bounty_awarded==4000);
    assert(mw_pursuit_progress_summary(&progress,15,&challenges,&bounty)&&challenges==4&&bounty==21700);
    assert(mw_pursuit_progress_trigger_speedtrap(&progress,&pack,++seq,0xa3d3f573,200,true,true,&change)&&!change.bounty_awarded&&progress.total_bounty==21700);
    assert(mw_pursuit_progress_save(&progress,save,sizeof(save))&&mw_pursuit_progress_load(&copy,&pack,1,save,sizeof(save))&&!memcmp(&copy,&progress,sizeof(copy)));

    /* A busted attempt retains neither at-stake completion nor pending bounty. */
    assert(mw_pursuit_progress_start(&progress,&pack,1,0x1234,0)&&mw_pursuit_progress_enable_bin(&progress,15));seq=0;
    assert(mw_pursuit_progress_begin(&progress,&run));
    assert(mw_pursuit_progress_cop_damaged(&progress,run,++seq,1000,true,true,&change)&&mw_pursuit_progress_cop_damaged(&progress,run,++seq,1001,true,true,&change));
    assert(mw_pursuit_progress_tick(&progress,&pack,run,++seq,120,0xe1a5ce21,0,true,true,0,&change));
    assert(progress.pending_normal==100); /* Long frame still gives only one source bucket award. */
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,1002,0xbb9b2938,1,0xe1a5ce21,true,true,0,&change));
    assert(mw_pursuit_progress_end(&progress,&pack,run,++seq,false,120,true,&change));
    assert(!change.bounty_awarded&&!progress.total_bounty&&!progress.pending_cop&&!progress.pending_normal&&progress.busted_count==1);
    assert(progress.milestones[damaged].state==2&&progress.milestones[length].state==2&&progress.milestones[evasion].state==2);
    assert(mw_pursuit_progress_begin(&progress,&run));
    assert(progress.types[index_type(&progress,0x850a64bc)].current==-1&&progress.types[index_type(&progress,0x850a64bc)].best==-1);
    copy=progress;assert(!mw_pursuit_progress_cop_destroyed(&progress,&pack,run,seq+1,1003,0xdeadbeef,0,0xe1a5ce21,true,true,0,&change)&&!memcmp(&copy,&progress,sizeof(copy)));
    assert(!mw_pursuit_progress_tick(&progress,&pack,run,seq+1,NAN,0xe1a5ce21,0,true,true,0,&change)&&!memcmp(&copy,&progress,sizeof(copy)));
    /* Source stats admission and pending-bounty admission are distinct.
       Ordinary non-pursuit races cannot accumulate future freeworld goals. */
    assert(mw_pursuit_progress_start(&progress,&pack,1,0x1234,0)&&mw_pursuit_progress_enable_bin(&progress,15));seq=0;
    assert(mw_pursuit_progress_begin(&progress,&run));
    assert(mw_pursuit_progress_cop_damaged(&progress,run,++seq,2000,false,false,&change));
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,2001,0xbb9b2938,1,0xe1a5ce21,false,false,0,&change));
    assert(mw_pursuit_progress_tick(&progress,&pack,run,++seq,120,0xe1a5ce21,0,false,false,0,&change));
    assert(!progress.duration&&!progress.cops_destroyed&&!progress.damaged_count&&!progress.pending_cop&&!progress.pending_normal);
    assert(progress.types[index_type(&progress,0x033fa23a)].current==-1&&progress.types[index_type(&progress,0x850a64bc)].current==-1);
    /* IsPursuitRace true admits stats even for another original race type;
       pending credit remains source freeworld OR actual type8, independently. */
    assert(mw_pursuit_progress_tick(&progress,&pack,run,++seq,120,0xe1a5ce21,0,true,false,0,&change));
    assert(mw_pursuit_progress_cop_destroyed(&progress,&pack,run,++seq,2002,0xbb9b2938,1,0xe1a5ce21,true,false,0,&change));
    assert(progress.duration==120&&progress.cops_destroyed==1&&!progress.pending_normal&&!progress.pending_cop);
    assert(progress.milestones[length].state==2); /* Source freeworld notification gate remains closed. */
    puts("source pursuit goals/actual cop profiles/pending bounty/escape-bust/latches/save/strict speedtrap/legitimate21700: PASS");return 0;
}
