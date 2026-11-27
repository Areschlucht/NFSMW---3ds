#include "mw_nis_vehicle_body.h"
#include "mw_driving_app.h"
#include "mw_nis_vehicle_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static MwDrivingBytes load(const char *path){FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0);rewind(f);void *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);return (MwDrivingBytes){p,(size_t)n};}
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool normal_miss(void *context,const float point[3],bool rigorous,bool source_bool,bool *hit,float *height){(void)context;(void)point;(void)rigorous;(void)source_bool;(void)height;*hit=false;return true;}
int main(int argc,char **argv){
    assert(argc==4);char path[1024],error[192];
    snprintf(path,sizeof(path),"%s/physics/body-bindings.ndb",argv[1]);MwDrivingBytes bindings=load(path),state=load(argv[3]);
    snprintf(path,sizeof(path),"%s/events.nre",argv[1]);MwDrivingBytes events=load(path);MwEventCatalog catalog;assert(mw_event_catalog_open(&catalog,events.data,events.bytes));
    MwWorldState activation;assert(mw_world_state_open(&activation,state.data,state.bytes));
    WorldCollisionRuntime *world=calloc(1,sizeof(*world));void *arena=malloc(8*1024*1024);assert(world&&arena);
    assert(!world_collision_runtime_open(world,argv[2],arena,8*1024*1024));assert(!world_collision_runtime_bind_groups(world,mw_world_state_group,&activation));
    uint16_t sections[WORLD_COLLISION_MAX_ASSOCIATIONS];for(unsigned i=0;i<world->association_count;i++)sections[i]=world->associations[i].section;
    assert(!world_collision_runtime_activate(world,sections,world->association_count,NULL));
    MwDrivingAppConfig config={.asset_root=argv[1],.physical_key=0x39dae0f8,.entity_id=1,.collision=world,.activation=&activation,.limits={16384,1024,4096,16384,256}};
    MwDrivingApp *app=NULL;assert(!mw_driving_app_open(&app,&config,error,sizeof(error)));
    MwEventDefinition event;MwEventNode start;assert(mw_event_catalog_find(&catalog,0xf7e4440a,&event)&&mw_event_catalog_node(&catalog,event.start,&start));
    float point[3]={-start.position[1],start.position[2],start.position[0]},s,c;
    assert(mw_player_source_sincos(start.rotation*.017453292519943295f,&s,&c));float forward[3]={-s,0,c};
    const unsigned char *b=bindings.data;assert(bindings.bytes>=16&&!memcmp(b,"NDB1",4));unsigned count=word(b+8);assert(count==69);
    for(unsigned i=0;i<count;i++){
        uint32_t key=word(b+16+i*104);MwNisVehicleBodyProfile profile;
        if(!mw_nis_vehicle_body_load(&profile,argv[1],key,error,sizeof(error))){fprintf(stderr,"%s\n",error);return 2;}
        assert(profile.physical_key==key&&profile.model_key==word(b+20+i*104));
        MwVehicleGroundPlacementHooks hooks;assert(mw_driving_app_placement_hooks(app,profile.body.halfextent[1],&hooks));
        MwOriginalRigidBody body;MwVehicleBodyInitialization init;
        assert(mw_nis_vehicle_body_reset(&profile,&hooks,point,forward,&body,&init));
        assert(body.position[1]>100&&body.inverse_mass==profile.body.inverse_mass&&init.dimension[1]==profile.body.halfextent[1]);
        for(unsigned j=0;j<3;j++)assert(isfinite(profile.model_offset[j])&&body.velocity[j]==0);
    }
    MwNisVehicleBodyProfile retry_profile;assert(mw_nis_vehicle_body_load(&retry_profile,argv[1],0x39dae0f8,error,sizeof(error)));
    MwOriginalRigidBody fallback;MwVehicleBodyInitialization fallback_init;bool source_ready=true;
    MwVehicleGroundPlacementHooks miss={normal_miss,NULL};
    assert(mw_nis_vehicle_body_reset_result(&retry_profile,&miss,point,forward,&fallback,&fallback_init,&source_ready));
    assert(!source_ready&&!memcmp(fallback.position,point,sizeof(point))&&fallback.velocity[0]==0&&fallback.velocity[1]==0&&fallback.velocity[2]==0);
    snprintf(path,sizeof(path),"%s/opening-nis-vehicles.nvb",argv[1]);MwDrivingBytes plan_bytes=load(path);MwNisVehiclePlan plan;assert(mw_nis_vehicle_plan_open(&plan,plan_bytes.data,plan_bytes.bytes));
    int32_t mode;unsigned special;assert(mw_nis_vehicle_plan_scene(&plan,0x0d0e5a9d,&mode,&special)&&mode==8&&special==8);
    MwNisVehiclePlanActor first,last;assert(mw_nis_vehicle_plan_actor(&plan,0x0d0e5a9d,0,&first)&&first.physical_key==0x5d6e3e54&&!strcmp(first.model,"COPMIDSIZE"));
    assert(mw_nis_vehicle_plan_actor(&plan,0xeeb8bc61,0,&first)&&first.physical_key==0x6f67f7f5&&!strcmp(first.model,"TRAFAMB"));
    assert(mw_nis_vehicle_plan_actor(&plan,0xeeb8bc61,7,&last)&&!strcmp(last.model,"TRAFPIZZA"));
    assert(!mw_nis_vehicle_plan_actor(&plan,0xeeb8bc61,8,&last));
    mw_driving_app_close(app);world_collision_runtime_close(world);free(world);free(arena);free((void*)bindings.data);free((void*)events.data);free((void*)state.data);free((void*)plan_bytes.data);
    printf("NIS body: all%u source profiles loaded without powertrain; actual shared original global terrain placement/reset and source special registry identities PASS\n",count);return 0;
}
