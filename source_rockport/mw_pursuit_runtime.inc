/* Career owner adapter. Included after career save and race owner helpers.
   Scoring is source code/data recovered in mw_pursuit_progress. The controlled
   point swept through authored Radius spheres is an explicit native trigger
   admission adapter, not a claim to original actor OBB narrowphase. */
static MwPursuitProgressPack pursuit_progress_pack;
static unsigned char *pursuit_progress_bytes;
static MwPursuitProgress pursuit_progress,pursuit_progress_trial,pursuit_progress_candidate;
static unsigned char pursuit_progress_image[160+MW_PURSUIT_PROGRESS_SAVE_BYTES];
static uint32_t pursuit_car_counts[MW_CAREER_GARAGE_CARS];
static uint32_t pursuit_bound_alias;
static bool pursuit_progress_loaded,pursuit_progress_blocked;
static uint32_t pursuit_word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void pursuit_put(unsigned char *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(x>>(i*8));}
static uint32_t pursuit_crc(const unsigned char *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool pursuit_matches_profile(const MwPursuitProgress *s)
{
    if(s->alias_id!=career_profile.ledger.alias_id||s->total_bounty!=career_profile.ledger.total_bounty)return false;
    for(unsigned bin=1;bin<=15;bin++){
        uint32_t done,bounty;
        if(!mw_pursuit_progress_summary(s,bin,&done,&bounty)||done!=career_profile.ledger.completed_challenges[bin-1])return false;
    }
    return true;
}
static bool pursuit_decode_runtime(const void *data,size_t bytes)
{
    const unsigned char *b=data;
    if(!b||bytes!=sizeof(pursuit_progress_image)||memcmp(b,"PPT1",4)||pursuit_word(b+4)!=1||pursuit_word(b+8)!=bytes||
       pursuit_word(b+12)!=pursuit_crc(b+16,bytes-16)||pursuit_word(b+16)!=career_profile.ledger.alias_id)return false;
    uint64_t generation=(uint64_t)pursuit_word(b+20)|((uint64_t)pursuit_word(b+24)<<32);
    if(!generation||generation>career_profile.generation||pursuit_word(b+28))return false;
    for(unsigned at=132;at<160;at++)if(b[at])return false;
    if(!mw_pursuit_progress_load(&pursuit_progress_candidate,&pursuit_progress_pack,career_profile.ledger.alias_id,b+160,MW_PURSUIT_PROGRESS_SAVE_BYTES)||
       !pursuit_matches_profile(&pursuit_progress_candidate)||pursuit_progress_candidate.car_key<1||pursuit_progress_candidate.car_key>MW_CAREER_GARAGE_CARS)return false;
    uint32_t selected=pursuit_word(b+32+(pursuit_progress_candidate.car_key-1)*4);
    return (uint16_t)selected==pursuit_progress_candidate.evaded_count&&(uint16_t)(selected>>16)==pursuit_progress_candidate.busted_count;
}
static void pursuit_path(char *out,size_t bytes,const char *suffix){snprintf(out,bytes,SAVE_ROOT "career-%08lx.pps%s",(unsigned long)career_profile.ledger.alias_id,suffix);}
/* A recovered .pending can be the only journal matching the career save.
   Move it out of the staging slot before opening that slot for another event. */
static bool pursuit_needs_promotion;
static bool pursuit_promote(const char *path,const char *pending,const char *backup)
{
    struct stat st;
    bool previous=!stat(path,&st);
    if(!previous&&errno!=ENOENT)return false;
    if(previous&&rename(path,backup)){
        /* Some SD filesystems cannot replace an existing destination. Use
           the profile writer's non-overwriting rotation for regular files. */
        if(errno!=EEXIST||stat(backup,&st)||!S_ISREG(st.st_mode))return false;
        return mw_alias_files_publish(path,pending,backup)==MW_ALIAS_FILES_OK;
    }
    if(rename(pending,path)){if(previous)(void)rename(backup,path);return false;}
    return true;
}
static bool pursuit_commit_runtime(MwPursuitProgress *next)
{
    /* Impound events apply to the selected garage slot. Reject a stale
       result before touching either save, including regressed counters. */
    if(!next||next->active||next->alias_id!=career_profile.ledger.alias_id||
       next->car_key!=career_profile.garage.selected+1||
       next->last_event<pursuit_progress.last_event||next->car_key<1||next->car_key>MW_CAREER_GARAGE_CARS||career_profile.generation==UINT64_MAX)return false;
    uint32_t old=pursuit_car_counts[next->car_key-1];
    unsigned busts=old>>16,escapes=old&65535u;
    if((next->busted_count!=busts||next->evaded_count!=escapes)&&
       next->last_event==pursuit_progress.last_event)return false;
    if(next->busted_count<busts||next->evaded_count<escapes||
       (next->busted_count-busts)+(next->evaded_count-escapes)>1)return false;
    unsigned bin=career_current_bin();uint32_t done,bounty;
    if(!mw_pursuit_progress_summary(next,bin,&done,&bounty))return false;
    memset(pursuit_progress_image,0,sizeof(pursuit_progress_image));unsigned char *b=pursuit_progress_image;
    memcpy(b,"PPT1",4);pursuit_put(b+4,1);pursuit_put(b+8,sizeof(pursuit_progress_image));pursuit_put(b+16,next->alias_id);
    uint64_t generation=career_profile.generation+1;pursuit_put(b+20,(uint32_t)generation);pursuit_put(b+24,(uint32_t)(generation>>32));
    for(unsigned i=0;i<MW_CAREER_GARAGE_CARS;i++)pursuit_put(b+32+i*4,pursuit_car_counts[i]);
    uint32_t counts=next->evaded_count|((uint32_t)next->busted_count<<16);pursuit_put(b+32+(next->car_key-1)*4,counts);
    if(!mw_pursuit_progress_save(next,b+160,MW_PURSUIT_PROGRESS_SAVE_BYTES))return false;
    pursuit_put(b+12,pursuit_crc(b+16,sizeof(pursuit_progress_image)-16));
    char pending[176],path[176],backup[176];pursuit_path(pending,sizeof(pending),".pending");pursuit_path(path,sizeof(path),"");pursuit_path(backup,sizeof(backup),".bak");
    if(pursuit_needs_promotion){
        if(!pursuit_promote(path,pending,backup))return false;
        pursuit_needs_promotion=false;
    }
    FILE *f=fopen(pending,"wb");if(!f)return false;
    bool ok=fwrite(b,1,sizeof(pursuit_progress_image),f)==sizeof(pursuit_progress_image);if(fflush(f))ok=false;if(fclose(f))ok=false;
    if(!ok){(void)remove(pending);return false;}
    /* PPS is staged with the exact future NPS generation. Before the NPS
       publish it cannot load; after publish it recovers even if rename fails.
       Exact aggregate bounty and all15 challenge counts prevent delta replay. */
    int event=next->busted_count>(old>>16)?MW_IMPOUND_BUST:
        next->evaded_count>(old&65535u)?MW_IMPOUND_ESCAPE:MW_IMPOUND_NONE;
    if(!career_publish_source_progress(bin,done,bounty,event)){
        /* A bust can leave bounty and challenge counts unchanged. Do not
           let an unrelated later save admit this unpublished generation. */
        (void)remove(pending);
        return false;
    }
    pursuit_progress=*next;pursuit_car_counts[next->car_key-1]=counts;
    pursuit_needs_promotion=true;
    if(!pursuit_promote(path,pending,backup))return false;
    pursuit_needs_promotion=false;
    return true;
}
static bool pursuit_prepare_runtime(void)
{
    MwCareerGarageCar owned;
    if(!career_selected_recipe(&owned)||career_profile.ledger.phase!=MW_LEDGER_ROAM||career_profile_blocked)return false;
    uint32_t alias=career_profile.ledger.alias_id,car=career_profile.garage.selected+1;
    if(pursuit_bound_alias!=alias){pursuit_bound_alias=alias;pursuit_progress_loaded=false;pursuit_progress_blocked=false;memset(pursuit_car_counts,0,sizeof(pursuit_car_counts));}
    if(pursuit_progress_blocked)return false;
    if(!pursuit_progress_pack.data){
        size_t size=0;pursuit_progress_bytes=read_file(ROOT "pursuit-progress.npm",&size);
        if(!pursuit_progress_bytes||!mw_pursuit_progress_pack_open(&pursuit_progress_pack,pursuit_progress_bytes,size)){pursuit_progress_blocked=true;frontend_notice="PURSUIT DATA COULD NOT BE LOADED";return false;}
    }
    if(!pursuit_progress_loaded){
        pursuit_needs_promotion=false;
        bool found=false,seen=false;const char *suffixes[]={".pending","",".bak"};
        for(unsigned i=0;i<3;i++){
            char path[176];pursuit_path(path,sizeof(path),suffixes[i]);struct stat st;
            if(stat(path,&st)){if(errno!=ENOENT)seen=true;continue;}seen=true;
            size_t bytes=0;unsigned char *raw=read_file(path,&bytes);bool valid=pursuit_decode_runtime(raw,bytes);
            if(valid&&(!found||pursuit_progress_candidate.last_event>pursuit_progress.last_event)){
                pursuit_needs_promotion=(i==0);
                pursuit_progress=pursuit_progress_candidate;
                for(unsigned j=0;j<MW_CAREER_GARAGE_CARS;j++)pursuit_car_counts[j]=pursuit_word(raw+32+j*4);
                found=true;
            }free(raw);
        }
        if(!found){
            if(seen||!mw_pursuit_progress_start(&pursuit_progress,&pursuit_progress_pack,alias,car,career_profile.ledger.total_bounty)||!pursuit_matches_profile(&pursuit_progress)){
                pursuit_progress_blocked=true;frontend_notice="PURSUIT SAVE DOES NOT MATCH CAREER";return false;
            }
        }
        pursuit_progress_loaded=true;
        /* An actual live pursuit cannot resume from scoring state without its
           original police/perception owner. No synthetic escape or bust. */
        if(pursuit_progress.active){pursuit_progress_blocked=true;frontend_notice="SAVED PURSUIT NEEDS ITS WORLD STATE";return false;}
    }
    bool changed=false;pursuit_progress_trial=pursuit_progress;
    if(pursuit_progress_trial.car_key!=car){
        uint32_t counters=pursuit_car_counts[car-1];
        if(!mw_pursuit_progress_bind_car(&pursuit_progress_trial,car,(uint16_t)counters,(uint16_t)(counters>>16)))return false;
        changed=true;
    }
    unsigned bin=career_current_bin();bool enable=false;
    for(unsigned i=0;i<pursuit_progress_trial.milestone_count;i++)if(pursuit_progress_trial.milestones[i].bin==bin&&pursuit_progress_trial.milestones[i].state==1)enable=true;
    if(enable){if(!mw_pursuit_progress_enable_bin(&pursuit_progress_trial,bin))return false;changed=true;}
    if(changed&&!pursuit_commit_runtime(&pursuit_progress_trial)){pursuit_progress_blocked=true;frontend_notice="PURSUIT PROGRESS COULD NOT BE SAVED";return false;}
    return true;
}
static bool pursuit_native_trigger_entry(const float from[3],const float to[3],const MwPursuitSpeedTrapDefinition *trap)
{
    float offset[3],step[3],square=0,distance=0,dot=0;
    for(unsigned i=0;i<3;i++){offset[i]=from[i]-trap->position[i];step[i]=to[i]-from[i];distance+=offset[i]*offset[i];square+=step[i]*step[i];dot+=offset[i]*step[i];}
    float radius=trap->radius*trap->radius;
    if(distance<=radius||square<=0)return false;
    float along=fmaxf(0,fminf(1,-dot/square)),closest=0;
    for(unsigned i=0;i<3;i++){float d=offset[i]+step[i]*along;closest+=d*d;}
    return closest<=radius;
}
static void pursuit_runtime_motion(const DriveState *before,float before_height,const DriveState *after,float after_height)
{
    if(race_active()||profile_racing||world_state.bin!=career_current_bin()||!pursuit_prepare_runtime()||pursuit_progress.active)return;
    float from[3]={before->x+road.origin[0],-(before->z+road.origin[2]),before_height+road.origin[1]};
    float to[3]={after->x+road.origin[0],-(after->z+road.origin[2]),after_height+road.origin[1]};
    float speed=hypotf(after->speed,after->lateral_speed)*3.6f;
    for(unsigned i=0;i<pursuit_progress.trap_count;i++){
        if((pursuit_progress.traps[i].flags&3)!=3)continue;
        MwPursuitSpeedTrapDefinition trap;
        if(!mw_pursuit_progress_speedtrap(&pursuit_progress_pack,i,&trap)||!pursuit_native_trigger_entry(from,to,&trap))continue;
        if(pursuit_progress.last_event==UINT64_MAX){pursuit_progress_blocked=true;return;}
        pursuit_progress_trial=pursuit_progress;MwPursuitProgressChange change;
        if(!mw_pursuit_progress_trigger_speedtrap(&pursuit_progress_trial,&pursuit_progress_pack,pursuit_progress.last_event+1,trap.key,speed,true,true,&change)||!change.bounty_awarded)continue;
        if(!pursuit_commit_runtime(&pursuit_progress_trial)){pursuit_progress_blocked=true;frontend_notice="PURSUIT PROGRESS COULD NOT BE SAVED";return;}
        frontend_notice="SPEEDTRAP MILESTONE COMPLETE";
    }
}
