#include "mw_driving_session.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Explicit world getter/transaction fixtures, not a replacement playable map.
   The task-tail arithmetic below is the real recovered numerical consumer. */
typedef struct {
    unsigned begins,ends,getters,tails,commits,aborts;
    bool fail_begin,fail_end,fail_world,fail_tail,omit_final_clear,grounded;
    MwVehicleWorldActor *actor;
    MwWheelWorldTriangle triangles[2][1];
} World;
static bool begin(void *p,MwVehicleWorldActor *actor,const MwVehicleRuntimeState *state,
    MwDrivingSessionFrame *frame){
    World *w=p;(void)state;w->begins++;w->actor=actor;
    frame->source.staging=true;
    frame->wheels.triangles=w->triangles[1];frame->wheels.triangle_count=1;
    return !w->fail_begin;
}
static bool end_body(void *p,MwVehicleWorldActor *actor,const MwOriginalRigidBody *previous,
    MwOriginalRigidBody *body,float seconds,const MwVehicleBodySpec *spec,
    MwDrivingSessionFrame *frame){
    World *w=p;(void)previous;w->ends++;
    assert(actor==w->actor&&seconds>0&&spec->gravity==-9);
    assert(body->force[1]==-18&&body->torque[0]==0);
    assert(frame->body.status_previous==(0x400u|4u));
    if(!w->omit_final_clear)body->flags&=~0x400u;
    frame->body.levers_in_contact=3;
    return !w->fail_end;
}
static bool tail_world(void *p,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeProduced *produced,const MwDrivingSessionFrame *frame,
    MwDrivingSessionWorldTail *out){
    World *w=p;(void)produced;w->getters++;
    assert(frame->wheels.wheels[0].surface_stick<1);
    assert(state->collision.wall_nose_turn==0&&state->collision.wall_side_turn==0);
    *out=(MwDrivingSessionWorldTail){.ground_plane={0,1,0,-3},
        .collision_body_present=true,.is_in_ground_contact=w->grounded};
    return !w->fail_world;
}
static bool after_tail(void *p,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeOutput *out,const MwDrivingSessionFrame *frame,
    const MwChassisTailOutput *tail){
    World *w=p;w->tails++;
    assert(isfinite(frame->tire_heat));
    if(w->grounded){
        assert(frame->jump.jump_time==0&&frame->jump.jump_altitude==0);
        assert(tail->sleep.source_result==1);
        assert(state->wheels.wheels[3].tire.brake.angular_speed==0);
        /* Common-state speed=.1 makes original Damp retain only speed*. */
        assert(fabsf(state->body.velocity[0]-4.2f)<.00001f);
    }else{
        assert(frame->tire_heat>.25f&&frame->jump.jump_time==.1f&&frame->jump.jump_altitude==3);
        assert(state->body.force[1]==-24&&state->body.torque[0]<0);
        /* The body was changed after ComputeState. Tail must use its original
           snapshot for speed/orientation, not these mutable body velocities. */
        assert(state->body.velocity[0]==42&&state->body.velocity[1]==100);
        assert(tail->jump.wrench_present&&tail->sleep.source_result==0);
        assert(out->wake_event&&out->body_force_calls==1);
    }
    return !w->fail_tail;
}
static void commit(void *p,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeOutput *output,const MwDrivingSessionFrame *frame){
    World *w=p;(void)state;(void)output;w->commits++;
    assert(frame->body.levers_in_contact==3);
    assert(w->grounded?frame->jump.jump_time==0:frame->jump.jump_time==.1f);
}
static void abort_world(void *p){World *w=p;w->aborts++;w->actor=NULL;}
static bool source_owner(void *p,const MwVehicleRuntimeParams *params,
    const MwVehicleRuntimeState *state,const MwVehicleRuntimeInput *input,
    MwVehicleSourceContext *source){
    (void)p;(void)params;(void)state;(void)input;(void)source;
    /* This contract fixture does not execute source owner scheduling. Refuse
       actual producer admission, rather than mark a fabricated cache ready. */
    return false;
}
static void init_trial(MwVehicleRuntimeState *state,const MwOriginalRigidBody *body){
    memset(state,0,sizeof(*state));state->body=*body;state->body.flags|=2;
    state->body.inverse_mass=.5f;state->body.velocity[0]=42;state->body.velocity[1]=100;
    for(unsigned i=0;i<4;i++){
        state->body.orientation[i*5]=state->body.world_inverse_inertia[i*5]=1;
        state->wheels.wheels[i].tire.brake.angular_speed=(float)i+1;
        state->wheels.wheels[i].tire.longitudinal_slip=.75f;
    }
    state->body.quaternion[3]=1;
    state->body.inertia[0]=state->body.inertia[1]=state->body.inertia[2]=1;
    state->collision.wall_nose_turn=state->collision.wall_side_turn=1;
}
int main(void){
    MwDrivingBackend backend={.loaded=true,.started=true};
    backend.params.wheels.physical_key=1;backend.params.wheels.chassis_key=2;
    backend.params.body.mass=2;
    backend.params.body.inertia[0]=backend.params.body.inertia[1]=backend.params.body.inertia[2]=1;
    MwVehicleBodySpec spec={.physical_key=1,.gravity=-9};
    MwWheelWorldSurface surfaces[]={{11,1,1,1,0},{12,.5f,.5f,2,1}};
    MwDrivingSessionFrame seed={.tire_heat=.25f};
    seed.source.chassis.physical_key=1;seed.source.chassis.chassis_key=2;
    seed.body.radius=2;seed.body.dimension[0]=1;seed.body.dimension[1]=1;seed.body.dimension[2]=1;
    seed.wheels.surfaces=surfaces;seed.wheels.surface_count=2;seed.wheels.unknown_surface_key=11;
    seed.wheels.original_cache_order=true;seed.wheels.wheels[0].surface_stick=1;
    World world={0};seed.wheels.triangles=world.triangles[0];seed.wheels.triangle_count=1;
    MwDrivingSessionHooks hooks={.begin=begin,.end_body=end_body,.tail_world=tail_world,
        .commit=commit,.abort=abort_world,.context=&world,.after_tail=after_tail,
        .source_owner=source_owner};
    MwDrivingSession session={0};MwDrivingCallbacks callbacks;
    assert(!mw_driving_session_callbacks(&session,&callbacks));
    MwDrivingSessionHooks incomplete=hooks;incomplete.end_body=NULL;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&incomplete));
    incomplete=hooks;incomplete.tail_world=NULL;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&incomplete));
    seed.wheels.original_cache_order=false;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    seed.wheels.original_cache_order=true;
    seed.body.dimension[1]=0;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    seed.body.dimension[1]=1;
    seed.jump.jump_time=NAN;assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    seed.jump.jump_time=0;
    surfaces[1].key=11;assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    surfaces[1].key=12;
    assert(mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    assert(mw_driving_session_callbacks(&session,&callbacks));
    assert(session.committed.wheels.surfaces==session.surfaces);
    assert(session.trial.wheels.surfaces==session.surfaces);
    surfaces[0].drive_grip=99;assert(session.surfaces[0].drive_grip==1);
    MwDrivingSessionFrame initial=session.committed;
    MwVehicleWorldActor actor={0};MwVehicleRuntimeState state={0};
    world.fail_begin=true;
    assert(!callbacks.begin(callbacks.runtime.context,&actor,&state));
    assert(session.trial_active&&session.trial.source.staging&&!session.committed.source.staging);
    callbacks.abort(callbacks.runtime.context);assert(world.aborts==1&&!session.trial_active);
    assert(!memcmp(&initial,&session.committed,sizeof(initial)));
    assert(session.trial.wheels.surfaces==session.surfaces);
    world.fail_begin=false;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));
    assert(!callbacks.begin(callbacks.runtime.context,&actor,&state));
    MwOriginalRigidBody body={.flags=4,.force={123,456,789},.torque={12,34,56}};
    assert(callbacks.runtime.before_body_tick(callbacks.runtime.context,&body,.1f));
    assert(body.flags==(0x400u|4u));MwOriginalRigidBody previous=body;
    world.omit_final_clear=true;
    assert(!callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    callbacks.abort(callbacks.runtime.context);assert(world.aborts==2);
    assert(!memcmp(&initial,&session.committed,sizeof(initial)));
    world.omit_final_clear=false;world.fail_tail=true;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));body=previous;
    assert(callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    MwVehicleRuntimeInput input={.seconds=.1f};MwVehicleRuntimeProduced produced={0};MwVehicleRuntimeOutput output={0};
    for(unsigned i=0;i<4;i++)produced.wheels.body_matrix[i*5]=1;
    produced.wheels.speed_mps=10;produced.wheels.linear_velocity.y=-1;
    produced.wheels.angular_velocity.x=.2f;produced.assists.routing.flags_c4=1;
    init_trial(&state,&body);
    assert(!callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    assert(session.trial.wheels.wheels[0].surface_stick<1&&session.trial.jump.jump_time==.1f);
    callbacks.abort(callbacks.runtime.context);assert(world.aborts==3);
    assert(!memcmp(&initial,&session.committed,sizeof(initial)));
    world.fail_tail=false;world.fail_world=true;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));init_trial(&state,&body);
    assert(!callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    callbacks.abort(callbacks.runtime.context);assert(world.aborts==4);
    assert(!memcmp(&initial,&session.committed,sizeof(initial)));
    world.fail_world=false;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));body=previous;
    assert(callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    init_trial(&state,&body);memset(&output,0,sizeof(output));
    assert(callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    assert(!callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    callbacks.commit(callbacks.runtime.context,&state,&output);
    assert(world.commits==1&&!session.trial_active&&!session.trial_actor);
    assert(session.committed.jump.jump_time==.1f&&session.committed.source.staging);
    assert(session.committed.wheels.triangles==world.triangles[1]);
    assert(session.committed.wheels.surfaces==session.surfaces);
    /* Next original grounded phase resets the persistent jump accumulators
       and applies real DoSleep damp/wheelzero commands. */
    world.grounded=true;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));body=previous;
    assert(callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    init_trial(&state,&body);state.previous_contact_count=4;
    state.body.angular_velocity[0]=state.body.angular_velocity[1]=state.body.angular_velocity[2]=0;
    produced.wheels.speed_mps=.1f;produced.wheels.angular_velocity.x=0;
    produced.assists.routing.flags_c4=0;produced.steering.brake=1;
    assert(callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    callbacks.commit(callbacks.runtime.context,&state,&output);
    assert(world.commits==2&&session.committed.jump.jump_time==0&&session.committed.jump.jump_altitude==0);
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));
    mw_driving_session_close(&session);
    assert(world.aborts==5&&!session.opened&&backend.loaded&&backend.started);
    /* Original GetSpeed is a cached owner scalar. A body projection must not
       silently replace it at the source InputPlayer producer boundary. */
    MwVehicleSourceParams source_params={1,2,50,0};MwVehicleSourceContext source;
    assert(mw_vehicle_source_context_init(&source,&source_params));
    assert(source.signed_speed_cache_present&&source.signed_speed_cache==0&&source.absolute_speed_cache==0);
    assert(source.physics_mode==MW_VEHICLE_PHYSICS_SIMULATED);
    MwVehicleRuntimeParams params={0};params.wheels.physical_key=1;params.wheels.chassis_key=2;
    params.wheels.front_axle=1;params.wheels.wheel_base=2;params.body.halfextent[1]=1;
    params.wheels.dimensions=(MwPhysicsTireDimensions){{205,205},{55,55},{16,16}};
    float ratios[3]={-3,0,3};params.powertrain.mechanical.ratios=ratios;
    params.powertrain.mechanical.gear_count=3;params.powertrain.mechanical.final_gear=3;
    params.powertrain.mechanical.torque.idle_rpm=800;
    params.powertrain.mechanical.torque.red_line_rpm=8000;
    memset(&state,0,sizeof(state));state.engine.mechanical.gear_slot=2;
    MwVehicleRuntimeProduced saved_output;memset(&saved_output,0x5a,sizeof(saved_output));
    produced=saved_output;input=(MwVehicleRuntimeInput){.seconds=.1f};
    source.signed_speed_cache_present=false;
    assert(!mw_vehicle_source_produce(&source,&params,&state,&input,&produced));
    assert(!memcmp(&produced,&saved_output,sizeof(produced)));
    /* Actual source owner stage: full 3D speed signed by the forward dot,
       local velocity and slip cache; inactive mode retains prior cache. */
    assert(mw_vehicle_source_context_init(&source,&source_params));
    MwOriginalRigidBody cache_body={.velocity={3,4,-12}};
    for(unsigned i=0;i<4;i++)cache_body.orientation[i*5]=1;
    assert(mw_vehicle_source_owner_tick(&source,&cache_body,true));
    assert(source.signed_speed_cache==-13&&source.absolute_speed_cache==13);
    assert(source.owner_local_velocity[0]==3&&source.owner_local_velocity[1]==4&&source.owner_local_velocity[2]==-12);
    assert(source.owner_slip_angle>0&&source.owner_slip_angle<.25f);
    source.physics_mode=MW_VEHICLE_PHYSICS_INACTIVE;
    MwVehicleSourceContext retained=source;cache_body.velocity[0]=NAN;
    assert(mw_vehicle_source_owner_tick(&source,&cache_body,true));
    assert(!memcmp(&retained,&source,sizeof(source)));
    source.physics_mode=MW_VEHICLE_PHYSICS_SIMULATED;retained=source;
    assert(!mw_vehicle_source_owner_tick(&source,&cache_body,true));
    assert(!memcmp(&retained,&source,sizeof(source)));
    assert(mw_vehicle_source_owner_tick(&source,&cache_body,false));
    assert(source.signed_speed_cache==0&&source.absolute_speed_cache==0&&source.owner_slip_angle==0);
    assert(source.owner_local_velocity[0]==0&&source.owner_local_velocity[1]==0&&source.owner_local_velocity[2]==0);
    source.physics_mode=MW_VEHICLE_PHYSICS_EMULATED;retained=source;
    assert(!mw_vehicle_source_owner_tick(&source,&cache_body,true));
    assert(!memcmp(&retained,&source,sizeof(source)));
    /* A session now runs the real cache producer at the original owner-before-
       behavior boundary without an abstract required owner success callback. */
    backend.params=params;assert(mw_vehicle_source_context_init(&seed.source,&source_params));
    hooks.source_owner=NULL;world.grounded=false;
    assert(mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    assert(mw_driving_session_callbacks(&session,&callbacks));
    memset(&state,0,sizeof(state));state.engine.mechanical.gear_slot=2;
    for(unsigned i=0;i<4;i++)state.body.orientation[i*5]=1;
    state.body.velocity[2]=8;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));
    input=(MwVehicleRuntimeInput){.seconds=.1f};
    assert(callbacks.runtime.produce(callbacks.runtime.context,&backend.params,&state,&input,&produced));
    assert(session.trial.source.signed_speed_cache==8&&session.trial.source.absolute_speed_cache==8);
    assert(session.committed.source.signed_speed_cache==0);
    assert(produced.source_brake==0&&produced.engine.external.vehicle_speed_128==8);
    callbacks.abort(callbacks.runtime.context);
    assert(session.trial.source.signed_speed_cache==0&&session.committed.source.signed_speed_cache==0);
    mw_driving_session_close(&session);
    source.signed_speed_cache_present=true;source.signed_speed_cache=8;source.absolute_speed_cache=8;
    assert(mw_vehicle_source_produce(&source,&params,&state,&input,&produced));
    assert(produced.source_brake==0&&produced.engine.external.vehicle_speed_128==8);
    /* Deliberately different cached signed/absolute fixtures prove each getter
       routes independently; real owner producers supply the original pair. */
    source.signed_speed_cache=-8;source.absolute_speed_cache=9;
    state.engine.mechanical.gear_slot=0;input.brake=1;
    assert(mw_vehicle_source_produce(&source,&params,&state,&input,&produced));
    assert(produced.engine.external.vehicle_speed_128==9&&produced.source_throttle==1);
    source.absolute_speed_cache=NAN;produced=saved_output;
    assert(!mw_vehicle_source_produce(&source,&params,&state,&input,&produced));
    assert(!memcmp(&produced,&saved_output,sizeof(produced)));
    puts("driving session: rollback, original heat/jump/sleep, snapshots, world getters, pointer ownership PASS");
    return 0;
}
