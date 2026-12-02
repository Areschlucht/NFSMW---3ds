#include "mw_driving_session.h"
#include "mw_body_world.h"
#include <math.h>
#include <string.h>

static bool finite_n(const float *p,size_t n){for(size_t i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static void bind_surfaces(MwDrivingSession *s,MwDrivingSessionFrame *f){
    f->wheels.surfaces=s->surfaces;f->wheels.surface_count=s->surface_count;
    f->wheels.unknown_surface_key=s->unknown_surface_key;
}
static bool geometry_ready(const MwDrivingSessionFrame *f){
    return f->wheels.original_cache_order&&
        (!f->wheels.triangle_count||f->wheels.triangles);
}
static bool session_begin(void *context,MwVehicleWorldActor *actor,
    const MwVehicleRuntimeState *state){
    MwDrivingSession *s=context;
    if(!s||!s->opened||s->trial_active||!actor||!state)return false;
    s->trial=s->committed;bind_surfaces(s,&s->trial);
    s->trial_actor=actor;s->trial_active=true;s->physics_finished=false;s->body_integrated=false;
    /* Even a rejected begin may have staged world buffers: the backend calls
       abort for that case, so mark the trial active before invoking it. */
    if(!s->hooks.begin(s->hooks.context,actor,state,&s->trial))return false;
    bind_surfaces(s,&s->trial);
    return geometry_ready(&s->trial);
}
static bool before_body(void *context,MwOriginalRigidBody *body,float dt){
    MwDrivingSession *s=context;
    return s&&s->trial_active&&isfinite(dt)&&dt>0&&mw_body_world_begin(body);
}
static bool after_body(void *context,const MwOriginalRigidBody *previous,
    MwOriginalRigidBody *body,float dt){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active||!s->trial_actor||!previous||!body||
       !isfinite(dt)||dt<=0)return false;
    if(!s->body_integrated&&!mw_body_world_after_integration(body,s->backend->params.body.mass,
        &s->spec,&s->trial.body.status_previous))return false;
    s->body_integrated=true;
    if(!s->hooks.end_body(s->hooks.context,s->trial_actor,previous,body,dt,
        &s->spec,&s->trial))return false;
    /* Source OnEndFrame owns this final clear. Refuse an incomplete provider;
       silently clearing it here would hide a skipped collision phase. */
    bind_surfaces(s,&s->trial);
    return !(body->flags&0x400u)&&geometry_ready(&s->trial);
}
static bool produce(void *context,const MwVehicleRuntimeParams *p,
    const MwVehicleRuntimeState *state,const MwVehicleRuntimeInput *input,
    MwVehicleRuntimeProduced *out){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active||p!=&s->backend->params||!state||!input)return false;
    if(s->hooks.source_owner&&!s->hooks.source_owner(s->hooks.context,p,state,input,
        &s->trial.source))return false;
    /* Source owner OnTaskSimulate precedes behavior iteration. The loaded,
       started native backend owns actual full rigid/collision body interfaces;
       use their state here, after world integration and before InputPlayer. */
    if(!mw_vehicle_source_owner_tick(&s->trial.source,&state->body,true))return false;
    MwVehicleRuntimeInput effective=*input;
    if(s->behavior.prepare){
        if(!s->behavior.prepare(s->behavior.context,p,state,&s->trial.source,input,&effective)||
           effective.seconds!=input->seconds||effective.source_time!=input->source_time||
           effective.nos_requested!=input->nos_requested||effective.gear_requested||input->gear_requested)return false;
    }
    if(!mw_vehicle_source_produce(&s->trial.source,p,state,&effective,out)||
       (s->behavior.bind&&!s->behavior.bind(s->behavior.context,&s->trial.source,state,out)))return false;
    MwWheelWorld *w=&s->trial.wheels;
    w->seconds=input->seconds;w->body_height=p->body.halfextent[1]*2.0f;
    for(unsigned i=0;i<4;i++){
        w->radii[i]=state->wheels.wheels[i].tire.brake.radius_m;
        w->previous_compression[i]=state->wheels.wheels[i].compression;
    }
    return geometry_ready(&s->trial);
}
static bool query(void *context,unsigned wheel,const MwPhysicsContactVector *point,
    const MwPhysicsContactVector *velocity,MwVehicleDynamicsQuery *out){
    MwDrivingSession *s=context;
    return s&&s->trial_active&&mw_wheel_world_query(&s->trial.wheels,wheel,point,velocity,out);
}
static float f32(float x){volatile float rounded=x;return rounded;}
/* ComputeState calls ConvertWorldToLocal80234F0C: transpose orientation,
   then VU0_MATRIX3x4_vect3mult801935A4 (x product, y FMA, z FMA). */
static void common_local(const float matrix[16],const float world[3],float local[3]){
    for(unsigned i=0;i<3;i++)local[i]=fmaf(matrix[i*4+2],world[2],
        fmaf(matrix[i*4+1],world[1],f32(matrix[i*4]*world[0])));
}
static bool after_physics(void *context,const MwVehicleRuntimeParams *p,
    const MwVehicleRuntimeInput *input,const MwVehicleRuntimeProduced *produced,
    MwVehicleRuntimeState *state,MwVehicleRuntimeOutput *out){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active||s->physics_finished||p!=&s->backend->params||
       !input||!produced||!state||!out)return false;
    if(state->previous_contact_count>4||!mw_wheel_world_end_frame(&s->trial.wheels,input->seconds))return false;
    /* Source chassis+1B0/+1B4 clear follows the four Wheel::UpdateTime calls,
       before no-op Tire::EndFrame, heat, jump stabilizer and sleep. */
    mw_player_collision_end(&state->collision);
    MwDrivingSessionWorldTail world={0};
    if(!s->hooks.tail_world(s->hooks.context,state,produced,&s->trial,&world)||
       !finite_n(world.ground_plane,4))return false;
    MwChassisSleepInput sleep={.wheel_count=4,.contact_count=state->previous_contact_count,
        .speed=produced->wheels.speed_mps,.throttle=produced->steering.throttle,
        .brake=produced->steering.brake,.handbrake=produced->steering.handbrake,
        .common_flags=produced->assists.routing.flags_c4,.has_had_collision=world.has_had_collision};
    memcpy(sleep.body_matrix,produced->wheels.body_matrix,sizeof(sleep.body_matrix));
    float velocity[3]={produced->wheels.linear_velocity.x,produced->wheels.linear_velocity.y,
        produced->wheels.linear_velocity.z};
    float angular[3]={produced->wheels.angular_velocity.x,produced->wheels.angular_velocity.y,
        produced->wheels.angular_velocity.z};
    memcpy(sleep.angular_velocity_world,angular,sizeof(angular));
    common_local(sleep.body_matrix,velocity,sleep.local_linear_velocity);
    common_local(sleep.body_matrix,angular,sleep.local_angular_velocity);
    MwChassisJumpInput jump={.mass=p->body.mass,.speed=sleep.speed,.seconds=input->seconds,
        .contact_count=sleep.contact_count,.collision_body_present=world.collision_body_present,
        .is_in_ground_contact=world.is_in_ground_contact};
    memcpy(jump.body_matrix,sleep.body_matrix,sizeof(jump.body_matrix));
    memcpy(jump.linear_velocity,velocity,sizeof(velocity));
    memcpy(jump.local_angular_velocity,sleep.local_angular_velocity,sizeof(jump.local_angular_velocity));
    memcpy(jump.inertia,p->body.inertia,sizeof(jump.inertia));
    memcpy(jump.ground_plane,world.ground_plane,sizeof(jump.ground_plane));
    float slips[4],speeds[4];
    for(unsigned i=0;i<4;i++){
        slips[i]=state->wheels.wheels[i].tire.longitudinal_slip;
        speeds[i]=state->wheels.wheels[i].tire.brake.angular_speed;
    }
    MwChassisTailState tail={s->trial.jump,s->trial.tire_heat};MwChassisTailOutput result;
    if(!mw_chassis_tail_apply(&tail,&jump,&sleep,slips,&state->body,speeds,&result))return false;
    s->trial.jump=tail.jump;s->trial.tire_heat=tail.tire_heat;
    for(unsigned i=0;i<4;i++)state->wheels.wheels[i].tire.brake.angular_speed=speeds[i];
    out->wake_event|=result.wake_event;
    if(result.jump.wrench_present)out->body_force_calls++;
    if(result.sleep.wrench_present)out->body_force_calls++;
    if(s->hooks.after_tail&&!s->hooks.after_tail(s->hooks.context,state,out,&s->trial,&result))return false;
    bind_surfaces(s,&s->trial);
    if(!isfinite(s->trial.tire_heat)||!geometry_ready(&s->trial))return false;
    s->physics_finished=true;return true;
}
static void commit(void *context,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeOutput *out){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active||!s->physics_finished)return;
    s->committed=s->trial;bind_surfaces(s,&s->committed);
    s->trial_actor=NULL;s->trial_active=false;s->physics_finished=false;
    s->behavior_dispatch=true;
    if(s->behavior.commit)s->behavior.commit(s->behavior.context,state,out);
    s->hooks.commit(s->hooks.context,state,out,&s->committed);
    s->behavior_dispatch=false;
}
static void abort_tick(void *context){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active)return;
    s->behavior_dispatch=true;
    s->hooks.abort(s->hooks.context);
    if(s->behavior.abort)s->behavior.abort(s->behavior.context);
    s->trial=s->committed;bind_surfaces(s,&s->trial);
    s->trial_actor=NULL;s->trial_active=false;s->physics_finished=false;
    s->behavior_dispatch=false;
}
bool mw_driving_session_behavior(MwDrivingSession *s,const MwDrivingSessionBehavior *behavior){
    if(!s||!s->opened||s->trial_active||s->behavior_dispatch)return false;
    if(behavior&&(!behavior->prepare||!behavior->bind||!behavior->commit||!behavior->abort))return false;
    s->behavior=behavior?*behavior:(MwDrivingSessionBehavior){0};return true;
}
bool mw_driving_session_open(MwDrivingSession *out,MwDrivingBackend *backend,
    const MwVehicleBodySpec *spec,const MwDrivingSessionFrame *seed,
    const MwDrivingSessionHooks *hooks){
    if(!out||out->opened||!backend||!backend->loaded||!backend->started||
       !spec||!seed||!hooks||!hooks->begin||!hooks->end_body||
       !hooks->tail_world||!hooks->commit||!hooks->abort||
       spec->physical_key!=backend->params.wheels.physical_key||
       seed->source.chassis.physical_key!=backend->params.wheels.physical_key||
       seed->source.chassis.chassis_key!=backend->params.wheels.chassis_key||
       !isfinite(spec->gravity)||!finite_n(seed->body.dimension,3)||
       !isfinite(seed->body.radius)||seed->body.radius<=0||
       !isfinite(seed->tire_heat)||!isfinite(seed->jump.jump_time)||
       !isfinite(seed->jump.jump_altitude)||!seed->wheels.surfaces||
       !seed->wheels.surface_count||seed->wheels.surface_count>MW_DRIVING_SESSION_SURFACES||
       !geometry_ready(seed))return false;
    for(unsigned i=0;i<3;i++)if(seed->body.dimension[i]<=0)return false;
    bool unknown_found=false;
    for(size_t i=0;i<seed->wheels.surface_count;i++){
        const MwWheelWorldSurface *v=seed->wheels.surfaces+i;
        if(!v->key||!finite_n(&v->lateral_grip,4))return false;
        for(size_t j=0;j<i;j++)if(seed->wheels.surfaces[j].key==v->key)return false;
        unknown_found|=v->key==seed->wheels.unknown_surface_key;
    }
    if(!unknown_found)return false;
    /* Do not build a self-bound temporary and copy dangling surface pointers. */
    out->backend=backend;out->spec=*spec;out->hooks=*hooks;
    out->surface_count=seed->wheels.surface_count;
    out->unknown_surface_key=seed->wheels.unknown_surface_key;
    memcpy(out->surfaces,seed->wheels.surfaces,out->surface_count*sizeof(out->surfaces[0]));
    out->committed=*seed;bind_surfaces(out,&out->committed);
    out->trial=out->committed;bind_surfaces(out,&out->trial);
    out->trial_actor=NULL;out->trial_active=false;out->physics_finished=false;out->opened=true;
    return true;
}
void mw_driving_session_close(MwDrivingSession *s){
    if(!s)return;
    abort_tick(s);memset(s,0,sizeof(*s));
}
bool mw_driving_session_callbacks(MwDrivingSession *s,MwDrivingCallbacks *out){
    if(!s||!s->opened||!out)return false;
    MwDrivingCallbacks c={.runtime={.produce=produce,.before_body_tick=before_body,
        .after_body_tick=after_body,.query=query,.context=s,
        .after_physics_tick=after_physics},.begin=session_begin,.commit=commit,.abort=abort_tick};
    *out=c;return true;
}
MwDrivingAdvance mw_driving_session_advance(MwDrivingSession *s,
    const MwVehicleRuntimeInput *input,float elapsed,unsigned maximum){
    MwDrivingCallbacks callbacks;
    if(!s||s->batch_bound||!mw_driving_session_callbacks(s,&callbacks))
        return (MwDrivingAdvance){.status=MW_DRIVING_NOT_READY};
    return mw_driving_backend_advance(s->backend,input,elapsed,maximum,&callbacks);
}

bool mw_driving_session_tick_begin_integrate(MwDrivingSessionTick *tick,MwDrivingSession *s,
    const MwVehicleRuntimeInput *input){
    if(!tick||tick->phase||!s||!s->opened||s->trial_active||!input||
       !isfinite(input->seconds)||input->seconds<=0||!isfinite(input->source_time))return false;
    tick->session=s;tick->state=s->backend->state;tick->actor=s->backend->actor;
    tick->input=*input;tick->phase=1;
    if(!session_begin(s,&tick->actor,&tick->state)||!before_body(s,&tick->state.body,input->seconds))return false;
    tick->previous=tick->state.body;
    if(tick->state.body.status!=2&&(!mw_vehicle_world_prepare(&tick->actor,&tick->state.body)||
        !mw_original_rigid_body_integrate(&tick->state.body,input->seconds)))return false;
    if(!mw_body_world_after_integration(&tick->state.body,s->backend->params.body.mass,
        &s->spec,&s->trial.body.status_previous))return false;
    s->body_integrated=true;return true;
}
bool mw_driving_session_tick_end_body(MwDrivingSessionTick *tick){
    if(!tick||tick->phase!=1)return false;
    if(!after_body(tick->session,&tick->previous,&tick->state.body,tick->input.seconds))return false;
    tick->phase=2;return true;
}
bool mw_driving_session_tick_physics(MwDrivingSessionTick *tick){
    if(!tick||tick->phase!=2)return false;
    MwDrivingCallbacks callbacks;
    if(!mw_driving_session_callbacks(tick->session,&callbacks)||
       !mw_vehicle_runtime_physics_step(&tick->session->backend->params,&tick->input,
        &tick->state,&tick->output,&callbacks.runtime))return false;
    tick->phase=3;return true;
}
void mw_driving_session_tick_commit(MwDrivingSessionTick *tick){
    if(!tick||tick->phase!=3)return;
    MwDrivingSession *s=tick->session;s->backend->state=tick->state;s->backend->actor=tick->actor;
    commit(s,&s->backend->state,&tick->output);memset(tick,0,sizeof(*tick));
}
void mw_driving_session_tick_abort(MwDrivingSessionTick *tick){
    if(!tick||!tick->phase)return;
    abort_tick(tick->session);memset(tick,0,sizeof(*tick));
}
