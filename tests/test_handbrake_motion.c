#include "mw_driving_app.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TICKS=540, PULL=240, RELEASE=300 };
static MwDrivingBytes read_file(const char *path){
    FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);
    void *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n);assert(!fclose(f));
    return (MwDrivingBytes){p,(size_t)n};
}
static MwVehicleRuntimeInput controls(unsigned tick,bool handbrake,float sign){
    MwVehicleRuntimeInput i={0};
    if(tick>=60&&tick<PULL)i.throttle=1;
    else if(tick>=PULL&&tick<RELEASE){i.throttle=.2f;i.steering=.35f*sign;i.handbrake=handbrake?1:0;}
    else if(tick>=RELEASE&&tick<420){i.throttle=.25f;i.steering=-.15f*sign;}
    else if(tick>=420)i.brake=1;
    return i;
}
static bool same_motion(const MwDrivingAppView *a,const MwDrivingAppView *b){
    return !memcmp(a->motion.body_matrix_native,b->motion.body_matrix_native,sizeof(a->motion.body_matrix_native))&&
        !memcmp(a->native_velocity,b->native_velocity,sizeof(a->native_velocity))&&
        !memcmp(a->native_angular_velocity,b->native_angular_velocity,sizeof(a->native_angular_velocity))&&
        !memcmp(a->wheel_angular_speed,b->wheel_angular_speed,sizeof(a->wheel_angular_speed))&&a->rpm==b->rpm&&a->gear_slot==b->gear_slot;
}
int main(int argc,char **argv){
    assert(argc==6);const char *root=argv[1];uint32_t key=(uint32_t)strtoul(argv[3],NULL,16);
    char path[1024];snprintf(path,sizeof(path),"%s/events.nre",root);MwDrivingBytes nre=read_file(path),nws=read_file(argv[2]);
    MwEventCatalog catalog;assert(mw_event_catalog_open(&catalog,nre.data,nre.bytes));
    MwWorldState activation;assert(mw_world_state_open(&activation,nws.data,nws.bytes));
    WorldCollisionRuntime *collision=calloc(1,sizeof(*collision));void *arena=malloc(8*1024*1024);assert(collision&&arena);
    snprintf(path,sizeof(path),"%s/world.nwc",root);assert(!world_collision_runtime_open(collision,path,arena,8*1024*1024));
    assert(!world_collision_runtime_bind_groups(collision,mw_world_state_group,&activation));
    uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];
    for(uint32_t i=0;i<collision->association_count;i++)sections[i]=collision->associations[i].section;
    assert(!world_collision_runtime_activate(collision,sections,collision->association_count,NULL));
    MwDrivingAppConfig config={.asset_root=root,.physical_key=key,.entity_id=1,.collision=collision,.activation=&activation,.limits={16384,1024,4096,16384,256}};
    MwDrivingAppView *trace=calloc(TICKS*3,sizeof(*trace));assert(trace);
    FILE *csv=fopen(argv[4],"wb");assert(csv);
    float sign=(float)strtod(argv[5],NULL);assert(sign==1||sign==-1);
    fprintf(csv,"variant,tick,speed,yaw_rate,lateral_speed,front0,front1,rear0,rear1,contacts,wall_contacts,x,y,z,rpm,gear,throttle\n");
    for(unsigned variant=0;variant<3;variant++){
        float integrated[4]={0};
        MwDrivingApp *app=NULL;char error[192];int opened=mw_driving_app_open(&app,&config,error,sizeof(error));
        if(opened){fprintf(stderr,"open: %s\n",error);return 2;}
        assert(mw_driving_app_spawn_event(app,&catalog,0xf7e4440a,0));
        for(unsigned tick=0;tick<TICKS;){
            unsigned batch=variant==2?4:1;
            MwVehicleRuntimeInput i=controls(tick,variant!=0,sign);
            MwDrivingAdvance result=mw_driving_app_advance(app,&i,mw_driving_backend_step_seconds()*batch,batch);
            if(result.status||result.completed_ticks!=batch){fprintf(stderr,"variant %u tick %u: %s\n",variant,tick,mw_driving_app_error(app));return 3;}
            unsigned frame=tick+batch-1;MwDrivingAppView *v=&trace[variant*TICKS+frame];assert(mw_driving_app_view(app,v));
            assert(isfinite(v->absolute_speed)&&isfinite(v->native_angular_velocity[1])&&isfinite(v->motion.drive.lateral_speed));
            for(unsigned wheel=0;wheel<4;wheel++)assert(isfinite(v->wheel_angular_speed[wheel]));
            if(batch==1)for(unsigned wheel=0;wheel<4;wheel++){
                integrated[wheel]=fmodf(integrated[wheel]+v->wheel_angular_speed[wheel]*mw_driving_backend_step_seconds(),6.283185307179586f);
                assert(integrated[wheel]==v->wheel_rotation_radians[wheel]);
            }
            if(frame==PULL-1){
                const float invalid[3]={NAN,0,0},forward[3]={0,0,1};MwDrivingAppView retained;
                assert(!mw_driving_app_spawn_native(app,invalid,forward,v->source_time));
                assert(mw_driving_app_view(app,&retained)&&same_motion(v,&retained));
                assert(!memcmp(v->wheel_rotation_radians,retained.wheel_rotation_radians,sizeof(v->wheel_rotation_radians)));
            }
            fprintf(csv,"%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%u,%llu,%.9g,%.9g,%.9g,%.9g,%u,%.9g\n",variant,frame,
                v->absolute_speed,v->native_angular_velocity[1],v->motion.drive.lateral_speed,
                v->wheel_angular_speed[0],v->wheel_angular_speed[1],v->wheel_angular_speed[2],v->wheel_angular_speed[3],v->contacts,
                (unsigned long long)v->world.wall_contacts,v->motion.body_matrix_native[12],v->motion.body_matrix_native[13],v->motion.body_matrix_native[14],v->rpm,v->gear_slot,v->engine_throttle);
            tick+=batch;
        }
        if(variant==1){
            assert(mw_driving_app_spawn_event(app,&catalog,0xf7e4440a,trace[2*TICKS-1].source_time));
            MwDrivingAppView reset;assert(mw_driving_app_view(app,&reset)&&reset.ticks==0);
            for(unsigned wheel=0;wheel<4;wheel++)assert(reset.wheel_rotation_radians[wheel]==0);
        }
        mw_driving_app_close(app);
    }
    assert(!fclose(csv));unsigned before_differences=0,pull_differences=0,rear_reduction_frames=0;
    float maximum_yaw_delta=0,maximum_lateral_delta=0,peak_rear_reduction=0,release_speed=0,ending_speed=0;
    unsigned collision_free_pull_frames=0,batched_equal_frames=0,released_rotating_frames=0,old_phase_differences=0;
    for(unsigned tick=0;tick<TICKS;tick++){
        const MwDrivingAppView *base=trace+tick,*hand=trace+TICKS+tick;
        bool different=!same_motion(base,hand);
        if(tick<PULL)before_differences+=different;
        if(tick>=PULL&&tick<RELEASE&&!base->world.wall_contacts&&!hand->world.wall_contacts){
            collision_free_pull_frames++;
            pull_differences+=different;
            float reduction=.5f*(fabsf(base->wheel_angular_speed[2])+fabsf(base->wheel_angular_speed[3])-fabsf(hand->wheel_angular_speed[2])-fabsf(hand->wheel_angular_speed[3]));
            rear_reduction_frames+=reduction>1;
            if(reduction>peak_rear_reduction)peak_rear_reduction=reduction;
            float yaw=fabsf(base->native_angular_velocity[1]-hand->native_angular_velocity[1]);
            float lateral=fabsf(base->motion.drive.lateral_speed-hand->motion.drive.lateral_speed);
            if(yaw>maximum_yaw_delta)maximum_yaw_delta=yaw;
            if(lateral>maximum_lateral_delta)maximum_lateral_delta=lateral;
        }
    }
    float old_phase[4]={0};
    for(unsigned tick=3;tick<TICKS;tick+=4){
        const MwDrivingAppView *single=trace+TICKS+tick,*batched=trace+2*TICKS+tick;
        assert(same_motion(single,batched));
        assert(!memcmp(single->wheel_rotation_radians,batched->wheel_rotation_radians,sizeof(single->wheel_rotation_radians)));
        for(unsigned wheel=0;wheel<4;wheel++)old_phase[wheel]=fmodf(old_phase[wheel]+
            batched->wheel_angular_speed[wheel]*4*mw_driving_backend_step_seconds(),6.283185307179586f);
        old_phase_differences+=memcmp(single->wheel_rotation_radians,old_phase,sizeof(old_phase))!=0;
        batched_equal_frames++;
    }
    for(unsigned tick=RELEASE;tick<420;tick++){
        const MwDrivingAppView *v=trace+TICKS+tick;
        if(!v->world.wall_contacts&&v->contacts>=2&&v->absolute_speed>1&&
           fabsf(v->wheel_angular_speed[2])+fabsf(v->wheel_angular_speed[3])>1)released_rotating_frames++;
    }
    release_speed=trace[TICKS+RELEASE].absolute_speed;ending_speed=trace[2*TICKS-1].absolute_speed;
    assert(before_differences==0);
    assert(old_phase_differences>0);
    printf("{\"ticks_per_variant\":%u,\"identical_prefix_ticks\":%u,\"pull_motion_differences\":%u,\"rear_reduction_frames\":%u,\"peak_rear_reduction_rad_s\":%.9g,\"peak_yaw_delta_rad_s\":%.9g,\"peak_lateral_delta_m_s\":%.9g,\"pull_entry_speed_m_s\":%.9g,\"release_speed_m_s\":%.9g,\"ending_speed_m_s\":%.9g,\"handbrake_wall_contacts\":%llu,\"collision_free_pull_frames\":%u,\"batched_equal_frames\":%u,\"released_rotating_frames_before_wall\":%u,\"old_phase_differences\":%u}\n",
        TICKS,PULL,pull_differences,rear_reduction_frames,(double)peak_rear_reduction,(double)maximum_yaw_delta,(double)maximum_lateral_delta,
        (double)trace[PULL-1].absolute_speed,(double)release_speed,(double)ending_speed,(unsigned long long)trace[2*TICKS-1].world.wall_contacts,collision_free_pull_frames,batched_equal_frames,released_rotating_frames,old_phase_differences);
    free(trace);world_collision_runtime_close(collision);free(collision);free(arena);free((void *)nre.data);free((void *)nws.data);
}
