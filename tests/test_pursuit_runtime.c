#define SAVE_ROOT ROOT
#include <unistd.h>
#include "mw_pursuit_progress.h"
#include "mw_career_profile.h"
#include "driving_controller.h"
#include <assert.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static MwCareerProfile career_profile;
static bool career_profile_blocked,profile_racing,fail_publish;
static const char *frontend_notice;
static unsigned publish_count,busts,escapes;
static struct {unsigned bin;} world_state={15};
static struct {float origin[3];} road;
static bool career_selected_recipe(MwCareerGarageCar *out){memset(out,0,sizeof(*out));return career_profile.ledger.alias_id!=0;}
static unsigned career_current_bin(void){return career_profile.ledger.current_bin;}
/* Atomic NPS publisher is an explicit owner boundary. These tests exercise the
   actual PPT staging/recovery files and source PPS consumers around it. */
static bool career_publish_source_progress(unsigned bin,uint32_t count,uint32_t bounty,int event){
    if(fail_publish)return false;
    if(!mw_impound_event(&career_profile,event))return false;
    if(event==MW_IMPOUND_BUST)busts++;
    else if(event==MW_IMPOUND_ESCAPE)escapes++;
    else assert(event==MW_IMPOUND_NONE);
    career_profile.ledger.completed_challenges[bin-1]=count;career_profile.ledger.total_bounty=bounty;career_profile.generation++;publish_count++;return true;
}
static uint8_t *read_file(const char *path,size_t *bytes){
    FILE *f=fopen(path,"rb");if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long size=ftell(f);if(size<0){fclose(f);return NULL;}rewind(f);
    uint8_t *p=malloc((size_t)size);if(!p){fclose(f);return NULL;}if(fread(p,1,(size_t)size,f)!=(size_t)size){free(p);fclose(f);return NULL;}
    fclose(f);*bytes=(size_t)size;return p;
}
static bool race_active(void){return false;}
#include "mw_alias_files.h"
/* Exercise filesystems that refuse to replace an existing backup. */
static bool no_replace;
static int sd_rename(const char *from,const char *to){
    struct stat st;
    if(no_replace&&!stat(to,&st)){errno=EEXIST;return -1;}
    return rename(from,to);
}
#define rename sd_rename
#include "../source_rockport/mw_pursuit_runtime.inc"
#undef rename
static void reset_alias(unsigned alias){
    memset(&career_profile,0,sizeof(career_profile));career_profile.ledger.alias_id=alias;career_profile.ledger.current_bin=15;career_profile.generation=1;
    pursuit_bound_alias=0;pursuit_progress_loaded=pursuit_progress_blocked=false;fail_publish=false;frontend_notice=NULL;
}
static void reload(void){pursuit_bound_alias=0;pursuit_progress_loaded=pursuit_progress_blocked=false;assert(pursuit_prepare_runtime());}
static void cross_first(void){
    MwPursuitSpeedTrapDefinition trap={0};bool found=false;
    for(unsigned i=0;i<pursuit_progress_pack.traps;i++){assert(mw_pursuit_progress_speedtrap(&pursuit_progress_pack,i,&trap));if(trap.key==0xa3d3f573){found=true;break;}}
    assert(found);
    DriveState from={.x=trap.position[0]-trap.radius-10,.z=-trap.position[1],.speed=131.0f/3.6f};
    DriveState to=from;to.x=trap.position[0]+trap.radius+10;
    pursuit_runtime_motion(&from,trap.position[2],&to,trap.position[2]);
}
static void outcome(bool escaped){
    uint64_t run;
    MwPursuitProgressChange change;
    pursuit_progress_trial=pursuit_progress;
    assert(mw_pursuit_progress_begin(&pursuit_progress_trial,&run));
    assert(mw_pursuit_progress_end(&pursuit_progress_trial,&pursuit_progress_pack,run,
        pursuit_progress_trial.last_event+1,escaped,0,true,&change));
}
int main(void){
    reset_alias(1);assert(pursuit_prepare_runtime());assert(publish_count==1&&career_profile.generation==2);
    cross_first();assert(!pursuit_progress_blocked&&career_profile.ledger.total_bounty==4000&&career_profile.ledger.completed_challenges[14]==1&&publish_count==2);
    unsigned published=publish_count;reload();cross_first();assert(career_profile.ledger.total_bounty==4000&&publish_count==published);
    /* Actual car rebind preserves Alias-wide completion/bounty. */
    career_profile.garage.selected=1;assert(pursuit_prepare_runtime());assert(pursuit_progress.car_key==2&&pursuit_progress.total_bounty==4000&&career_profile.ledger.completed_challenges[14]==1);
    reload();assert(pursuit_progress.car_key==2&&pursuit_progress.total_bounty==4000);
    /* Failed NPS publisher leaves the new journal inadmissible; the old actual
       source state recovers with no bounty increment or cleared trap. */
    reset_alias(2);assert(pursuit_prepare_runtime());fail_publish=true;cross_first();assert(pursuit_progress_blocked&&!career_profile.ledger.total_bounty);
    fail_publish=false;reload();assert(!pursuit_progress.total_bounty);cross_first();assert(career_profile.ledger.total_bounty==4000);
    /* A failure after NPS publication but before PPS rename recovers the staged
       future-generation journal; restart must not publish its award twice. */
    reset_alias(3);assert(pursuit_prepare_runtime());char backup[176];pursuit_path(backup,sizeof(backup),".bak");assert(!mkdir(backup,0700));
    cross_first();assert(pursuit_progress_blocked&&career_profile.ledger.total_bounty==4000);published=publish_count;reload();cross_first();assert(career_profile.ledger.total_bounty==4000&&publish_count==published);
    /* The pending award is the sole matching copy. A second failed publish
       during a car change must leave it recoverable. */
    career_profile.garage.selected=1;
    assert(!pursuit_prepare_runtime());
    career_profile.garage.selected=0;reload();
    assert(pursuit_progress.total_bounty==4000&&publish_count==published);
    assert(!rmdir(backup));
    career_profile.garage.selected=1;fail_publish=true;
    assert(!pursuit_prepare_runtime());
    fail_publish=false;career_profile.garage.selected=0;reload();
    assert(pursuit_progress.total_bounty==4000&&publish_count==published);
    cross_first();assert(publish_count==published);
    reset_alias(4);no_replace=true;
    assert(pursuit_prepare_runtime());
    cross_first();
    career_profile.garage.selected=1;
    assert(pursuit_prepare_runtime());
    reload();assert(pursuit_progress.car_key==2&&pursuit_progress.total_bounty==4000);
    reset_alias(5);
    career_profile.garage.cars[0].kind=career_profile.garage.cars[1].kind=MW_GARAGE_FACTORY;
    assert(pursuit_prepare_runtime());
    outcome(false);
    career_profile.garage.selected=1;
    assert(!pursuit_commit_runtime(&pursuit_progress_trial));
    career_profile.garage.selected=0;
    fail_publish=true;
    assert(!pursuit_commit_runtime(&pursuit_progress_trial));
    fail_publish=false;
    career_profile.generation++; /* unrelated garage save */
    reload();assert(!pursuit_progress.busted_count&&!busts);
    outcome(false);assert(pursuit_commit_runtime(&pursuit_progress_trial));
    reload();assert(pursuit_progress.busted_count==1&&busts==1);
    career_profile.garage.selected=1;assert(pursuit_prepare_runtime());
    assert(!pursuit_progress.busted_count);
    outcome(true);assert(pursuit_commit_runtime(&pursuit_progress_trial));
    reload();assert(pursuit_progress.evaded_count==1&&escapes==1);
    career_profile.garage.selected=0;assert(pursuit_prepare_runtime());
    reload();assert(pursuit_progress.busted_count==1&&!pursuit_progress.evaded_count);
    assert(busts==1&&escapes==1);
    assert(mw_impound_strikes(&career_profile,0)==1&&!mw_impound_strikes(&career_profile,1));
    for(unsigned i=1;i<MW_IMPOUND_LIMIT;i++){
        outcome(false);assert(pursuit_commit_runtime(&pursuit_progress_trial));reload();
        assert(mw_impound_strikes(&career_profile,0)==i+1);
    }
    assert(mw_impound_locked(&career_profile,0)&&!mw_impound_locked(&career_profile,1));
    outcome(false);assert(!pursuit_commit_runtime(&pursuit_progress_trial));
    reload();assert(pursuit_progress.busted_count==MW_IMPOUND_LIMIT);
    career_profile.garage.selected=1;assert(pursuit_prepare_runtime());
    unsigned wait=career_profile.garage.impound[0].wait;
    outcome(true);assert(pursuit_commit_runtime(&pursuit_progress_trial));reload();
    assert(wait&&career_profile.garage.impound[0].wait==wait-1);
    assert(busts==MW_IMPOUND_LIMIT&&escapes==2);
    free(pursuit_progress_bytes);
    puts("actual source trap -> staged PPT -> NPS snapshot -> recovery/no replay/car binding: PASS");return 0;
}
