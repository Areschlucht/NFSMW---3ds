#include "mw_opening_cinema.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static MwOpeningCinema cinema;
static MwNisVehicleConsumer consumers[16],old_consumers[16];
static MwOriginalRigidBody bodies[16],old_bodies[16];
static MwVehicleBodyInitialization initialization[16];
static unsigned resets,queries,fail_query;
static int reset_ready=1;
static int reset(void *ctx,const float p[3],const float forward[3],MwOriginalRigidBody *b,MwVehicleBodyInitialization *init){
    (void)ctx;(void)init;resets++;
    /* Explicit test interface fixture: ordinary source reset placement's
       matrix producer and body setter. No production ground behavior claimed. */
    float matrix[16];if(!mw_vehicle_spawn_matrix(forward,NULL,matrix))return -1;
    memcpy(b->position,p,12);b->position[1]=2;
    return mw_original_rigid_body_set_orientation(b,matrix)?reset_ready:-1;
}
static bool ground(void *ctx,const float p[3],float *h){(void)ctx;(void)p;*h=0;return true;}
static bool rigorous(void *ctx,const float p[3],bool *hit,float *height){
    (void)ctx;queries++;assert(isfinite(p[0])&&isfinite(p[1])&&isfinite(p[2]));
    if(fail_query&&queries==fail_query)return false;
    *hit=true;*height=0;return true;
}
static bool player(void *ctx,uintptr_t actor,float source[16]){
    assert(actor==102);unsigned *calls=ctx;(*calls)++;
    return mw_nis_vehicle_render(bodies+2,(float[3]){0},NULL,source);
}
int main(int argc,char **argv){
    assert(argc==4);assert(mw_opening_cinema_open(&cinema,argv[1],argv[2],argv[3]));
    const char *names[]={"GenericStart","IntroNis04","IntroNis05","IntroNis10","IntroNisDD","EndingNis03"};
    float subject[16],origin[3]={123,456,0};assert(mw_nis_director_scene_frame(subject,origin,0,0));
    unsigned frames=0,animated=0,cameras=0;
    for(unsigned scene=0;scene<6;scene++){
        assert(mw_opening_cinema_begin(&cinema,names[scene],subject,origin,0,ground,NULL,NULL,NULL));
        assert(!cinema.vehicles_bound);
        MwOpeningNisVehicleBinding bindings[16];memset(bindings,0,sizeof(bindings));
        for(unsigned i=0;i<16;i++){
            assert(mw_nis_vehicle_consumer_init(consumers+i,60));
            memset(bodies+i,0,sizeof(*bodies));bodies[i].inertia[0]=1;bodies[i].inertia[1]=2;bodies[i].inertia[2]=3;
            assert(mw_original_rigid_body_set_orientation(bodies+i,(float[16]){1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}));
            bodies[i].position[1]=2;
            bindings[i]=(MwOpeningNisVehicleBinding){.actor=100+i,.consumer=consumers+i,.body=bodies+i,.initialization=initialization+i,.reset={reset,NULL}};
            assert(mw_vehicle_model_offset((int16_t[3]){4,621,175},bindings[i].model_offset));
        }
        /* Local player deliberately slot2; registry identity/order is supplied,
           never inferred from Car1 or sorted by source opponent key. */
        assert(!mw_opening_cinema_bind_vehicles(&cinema,bindings,8,bindings+8,8,999));
        assert(mw_opening_cinema_bind_vehicles(&cinema,bindings,8,bindings+8,8,102));
        unsigned expected=0;for(unsigned i=0;i<16;i++)expected+=cinema.actors[i].present;
        assert(mw_opening_cinema_apply_vehicles(&cinema,0,rigorous,NULL));animated+=expected;
        for(unsigned i=0;i<16;i++)if(cinema.actors[i].present){
            assert(cinema.resolved_vehicles[i].present&&cinema.resolved_vehicles[i].actor==100+i);
            assert(consumers[i].previous_nis[13]==5&&bodies[i].position[1]==2);
            assert(cinema.resolved_vehicles[i].body_source[14]==2);
            assert(memcmp(cinema.resolved_vehicles[i].body_source,cinema.resolved_vehicles[i].model_source,64));
        }
        for(unsigned frame=0;frame<32;frame++){
            assert(mw_opening_cinema_step(&cinema,1.f/60,NULL,NULL));
            assert(mw_opening_cinema_apply_vehicles(&cinema,1.f/60,rigorous,NULL));
            for(unsigned i=0;i<16;i++)if(cinema.actors[i].present)assert(bodies[i].position[1]==2&&bodies[i].velocity[1]==0);
            MwNisCamera camera;assert(mw_opening_cinema_bound_camera(&cinema,player,&cameras,&camera));frames++;
        }
        memcpy(old_bodies,bodies,sizeof(bodies));memcpy(old_consumers,consumers,sizeof(consumers));
        queries=0;fail_query=expected>1?2:1;
        MwOpeningNisVehiclePose old_poses[16];memcpy(old_poses,cinema.resolved_vehicles,sizeof(old_poses));
        assert(!mw_opening_cinema_apply_vehicles(&cinema,1.f/60,rigorous,NULL));
        assert(!memcmp(old_bodies,bodies,sizeof(bodies))&&!memcmp(old_consumers,consumers,sizeof(consumers))&&!memcmp(old_poses,cinema.resolved_vehicles,sizeof(old_poses)));
        fail_query=0;
    }
    MwNisVehicleConsumer previous=consumers[0];
    assert(mw_nis_vehicle_constraint(consumers,100)&&consumers[0].constraint_angle_degrees==80);
    previous.constraint_angle_degrees=80;assert(!memcmp(&previous,consumers,sizeof(previous)));
    assert(!mw_nis_vehicle_constraint(consumers,NAN)&&!memcmp(&previous,consumers,sizeof(previous)));
    MwOriginalRigidBody old_body=bodies[0];MwVehicleBodyInitialization old_init=initialization[0];
    float bad_matrix[16];memcpy(bad_matrix,previous.previous_nis,sizeof(bad_matrix));bad_matrix[5]=NAN;
    assert(!mw_nis_vehicle_consume(consumers,bodies,initialization,bad_matrix,false,1.f/60,NULL));
    assert(!memcmp(&previous,consumers,sizeof(previous))&&!memcmp(&old_body,bodies,sizeof(old_body))&&!memcmp(&old_init,initialization,sizeof(old_init)));
    assert(resets==animated&&cameras==frames);
    MwNisVehicleConsumer retry;assert(mw_nis_vehicle_consumer_init(&retry,60));
    MwNisVehicleReset reset_hooks={reset,NULL};
    float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,1,5,2,1};
    reset_ready=0;assert(mw_nis_vehicle_consume(&retry,bodies,initialization,identity,true,0,&reset_hooks));
    assert(!retry.has_position&&!memcmp(retry.previous_nis,identity,sizeof(identity))&&bodies[0].velocity[1]==0);
    reset_ready=1;assert(mw_nis_vehicle_consume(&retry,bodies,initialization,identity,!retry.has_position,0,&reset_hooks));assert(retry.has_position);
    mw_opening_cinema_close(&cinema);
    printf("NIS consumer: six source scenes, %u bound actors, %u physical-frame/local-player camera updates, ground+5 separated from retained body height, actual model origin and whole-registry failure rollback PASS\n",animated,frames);
    return 0;
}
