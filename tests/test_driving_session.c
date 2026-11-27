#include "mw_driving_session.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Ownership tests, not a replacement world implementation. These explicit
   providers capture callback boundaries; they do not simulate a playable map. */
typedef struct {
    unsigned begins,ends,tails,commits,aborts;
    bool fail_begin,fail_end,fail_tail,omit_final_clear;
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
static bool end_physics(void *p,const MwVehicleRuntimeParams *params,
    const MwVehicleRuntimeInput *input,const MwVehicleRuntimeProduced *produced,
    MwVehicleRuntimeState *state,MwVehicleRuntimeOutput *output,MwDrivingSessionFrame *frame){
    World *w=p;(void)params;(void)input;(void)produced;(void)state;(void)output;w->tails++;
    assert(frame->wheels.wheels[0].surface_stick<1);
    frame->tire_heat=42;
    return !w->fail_tail;
}
static void commit(void *p,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeOutput *output,const MwDrivingSessionFrame *frame){
    World *w=p;(void)state;(void)output;w->commits++;
    assert(frame->tire_heat==42&&frame->body.levers_in_contact==3);
}
static void abort_world(void *p){World *w=p;w->aborts++;w->actor=NULL;}
int main(void){
    MwDrivingBackend backend={.loaded=true,.started=true};
    backend.params.wheels.physical_key=1;backend.params.wheels.chassis_key=2;
    backend.params.body.mass=2;
    MwVehicleBodySpec spec={.physical_key=1,.gravity=-9};
    MwWheelWorldSurface surfaces[]={{11,1,1,1,0},{12,.5f,.5f,2,1}};
    MwDrivingSessionFrame seed={0};
    seed.source.chassis.physical_key=1;seed.source.chassis.chassis_key=2;
    seed.body.radius=2;seed.body.dimension[0]=1;seed.body.dimension[1]=1;seed.body.dimension[2]=1;
    seed.wheels.surfaces=surfaces;seed.wheels.surface_count=2;seed.wheels.unknown_surface_key=11;
    seed.wheels.original_cache_order=true;seed.wheels.wheels[0].surface_stick=1;
    World world={0};seed.wheels.triangles=world.triangles[0];seed.wheels.triangle_count=1;
    MwDrivingSessionHooks hooks={begin,end_body,end_physics,commit,abort_world,&world};
    MwDrivingSession session={0};MwDrivingCallbacks callbacks;
    assert(!mw_driving_session_callbacks(&session,&callbacks));
    MwDrivingSessionHooks incomplete=hooks;incomplete.end_body=NULL;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&incomplete));
    incomplete=hooks;incomplete.end_physics=NULL;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&incomplete));
    seed.wheels.original_cache_order=false;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    seed.wheels.original_cache_order=true;
    seed.body.dimension[1]=0;
    assert(!mw_driving_session_open(&session,&backend,&spec,&seed,&hooks));
    seed.body.dimension[1]=1;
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
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));
    body=previous;
    assert(callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    MwVehicleRuntimeInput input={.seconds=.1f};MwVehicleRuntimeProduced produced={0};MwVehicleRuntimeOutput output={0};
    assert(!callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    assert(session.trial.wheels.wheels[0].surface_stick<1&&session.trial.tire_heat==42);
    callbacks.abort(callbacks.runtime.context);assert(world.aborts==3);
    assert(!memcmp(&initial,&session.committed,sizeof(initial)));
    world.fail_tail=false;
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));body=previous;
    assert(callbacks.runtime.after_body_tick(callbacks.runtime.context,&previous,&body,.1f));
    assert(callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    assert(!callbacks.runtime.after_physics_tick(callbacks.runtime.context,&backend.params,&input,&produced,&state,&output));
    callbacks.commit(callbacks.runtime.context,&state,&output);
    assert(world.commits==1&&!session.trial_active&&!session.trial_actor);
    assert(session.committed.tire_heat==42&&session.committed.source.staging);
    assert(session.committed.wheels.triangles==world.triangles[1]);
    assert(session.committed.wheels.surfaces==session.surfaces);
    assert(callbacks.begin(callbacks.runtime.context,&actor,&state));
    mw_driving_session_close(&session);
    assert(world.aborts==4&&!session.opened&&backend.loaded&&backend.started);
    puts("driving session: rollback, source phase order, pointer ownership, required providers PASS");
    return 0;
}
