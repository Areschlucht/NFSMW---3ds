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
    s->trial_actor=actor;s->trial_active=true;s->physics_finished=false;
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
    if(!mw_body_world_after_integration(body,s->backend->params.body.mass,
        &s->spec,&s->trial.body.status_previous))return false;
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
    if(!s||!s->trial_active||p!=&s->backend->params||!state||!input||
       !mw_vehicle_source_produce(&s->trial.source,p,state,input,out))return false;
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
static bool after_physics(void *context,const MwVehicleRuntimeParams *p,
    const MwVehicleRuntimeInput *input,const MwVehicleRuntimeProduced *produced,
    MwVehicleRuntimeState *state,MwVehicleRuntimeOutput *out){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active||s->physics_finished||p!=&s->backend->params||
       !input||!produced||!state||!out)return false;
    if(!mw_wheel_world_end_frame(&s->trial.wheels,input->seconds)||
       !s->hooks.end_physics(s->hooks.context,p,input,produced,state,out,&s->trial))return false;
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
    s->hooks.commit(s->hooks.context,state,out,&s->committed);
}
static void abort_tick(void *context){
    MwDrivingSession *s=context;
    if(!s||!s->trial_active)return;
    s->hooks.abort(s->hooks.context);
    s->trial=s->committed;bind_surfaces(s,&s->trial);
    s->trial_actor=NULL;s->trial_active=false;s->physics_finished=false;
}
bool mw_driving_session_open(MwDrivingSession *out,MwDrivingBackend *backend,
    const MwVehicleBodySpec *spec,const MwDrivingSessionFrame *seed,
    const MwDrivingSessionHooks *hooks){
    if(!out||out->opened||!backend||!backend->loaded||!backend->started||
       !spec||!seed||!hooks||!hooks->begin||!hooks->end_body||
       !hooks->end_physics||!hooks->commit||!hooks->abort||
       spec->physical_key!=backend->params.wheels.physical_key||
       seed->source.chassis.physical_key!=backend->params.wheels.physical_key||
       seed->source.chassis.chassis_key!=backend->params.wheels.chassis_key||
       !isfinite(spec->gravity)||!finite_n(seed->body.dimension,3)||
       !isfinite(seed->body.radius)||seed->body.radius<=0||
       !isfinite(seed->tire_heat)||!seed->wheels.surfaces||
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
    if(!s||!mw_driving_session_callbacks(s,&callbacks))
        return (MwDrivingAdvance){.status=MW_DRIVING_NOT_READY};
    return mw_driving_backend_advance(s->backend,input,elapsed,maximum,&callbacks);
}
