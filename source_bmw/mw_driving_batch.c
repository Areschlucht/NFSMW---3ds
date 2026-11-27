#include "mw_driving_batch.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    MwDrivingBatchActor config;
    MwBodyObjectOwner owner,trial_owner;
    MwBodyObjectVehiclePolicy trial_policy;
    MwBodyObjectActor actor,trial_actor;
    MwDrivingSessionTick tick;
    bool owns_publication,owns_session;
} BatchActor;
struct MwDrivingBatch {
    BatchActor *actors;
    size_t count,event_capacity,pair_event_capacity;
    MwBodyObjectGrid grid,trial_grid;
    MwBodyObjectGridBody grid_bodies[MW_BODY_OBJECT_GRID_CAPACITY];
    MwBodyObjectGridPair pairs[MW_BODY_OBJECT_GRID_PAIRS];
    MwBodyObjectResolved *events,*pair_events;
    MwVehicleRuntimeOutput *outputs;
    size_t event_count;
    double debt;
    uint64_t ticks;
    bool advancing;
    void (*publish)(void *,const MwBodyObjectResolved *,size_t,const MwVehicleRuntimeOutput *,size_t,float);
    void *context;
};
static bool append(MwDrivingBatch *b,const MwBodyObjectResolved *events,size_t count){
    if(count>b->event_capacity-b->event_count)return false;
    memcpy(b->events+b->event_count,events,count*sizeof(*events));b->event_count+=count;return true;
}
static void abort_all(MwDrivingBatch *b){
    for(size_t i=0;i<b->count;i++)mw_driving_session_tick_abort(&b->actors[i].tick);
    b->event_count=0;
}
static bool actor_ready(const MwDrivingBatchActor *a){
    if(!a||!a->session||!a->session->opened||a->session->trial_active||a->session->batch_bound||!a->world||
       a->source_index>=64||!isfinite(a->constructor_radius)||a->constructor_radius<=0||
       !isfinite(a->constructor_position[0])||!isfinite(a->constructor_position[1])||!isfinite(a->constructor_position[2])||
       a->session->backend->ticks||a->session->backend->debt_seconds||!a->owner.entity_id||a->owner.body_class!=MW_BODY_OBJECT_VEHICLE||
       a->constructor_radius!=a->session->committed.body.radius||a->owner.mass!=a->session->backend->params.body.mass||
       !mw_driving_world_body_geometry(a->world))return false;
    if(a->owner.body_class==MW_BODY_OBJECT_VEHICLE&&
       (a->vehicle.is_player!=a->session->committed.source.player_present||!a->vehicle.suspension_present))return false;
    return true;
}
bool mw_driving_batch_open(MwDrivingBatch **out,const MwDrivingBatchConfig *config){
    if(!out||*out||!config||!config->actors||!config->count||config->count>64||
       !config->event_capacity||!config->pair_event_capacity||!config->publish||
       config->event_capacity>65536||config->pair_event_capacity>65536)return false;
    for(size_t i=0;i<config->count;i++){
        if(!actor_ready(config->actors+i)||config->actors[i].constructor_rank>=config->count)return false;
        if(config->actors[i].session->backend->source_clock!=config->actors[0].session->backend->source_clock)return false;
        for(size_t j=0;j<i;j++)if(config->actors[j].constructor_rank==config->actors[i].constructor_rank||config->actors[j].source_index==config->actors[i].source_index||
            config->actors[j].session==config->actors[i].session||config->actors[j].world==config->actors[i].world||
            config->actors[j].owner.entity_id==config->actors[i].owner.entity_id)return false;
    }
    MwDrivingBatch *b=calloc(1,sizeof(*b));if(!b)return false;
    b->actors=calloc(config->count,sizeof(*b->actors));b->events=calloc(config->event_capacity,sizeof(*b->events));
    b->pair_events=calloc(config->pair_event_capacity,sizeof(*b->pair_events));
    b->outputs=calloc(config->count,sizeof(*b->outputs));
    if(!b->actors||!b->events||!b->pair_events||!b->outputs){mw_driving_batch_close(b);return false;}
    b->count=config->count;b->event_capacity=config->event_capacity;b->pair_event_capacity=config->pair_event_capacity;
    b->publish=config->publish;b->context=config->context;mw_body_object_grid_init(&b->grid);
    for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;a->config=config->actors[i];a->owner=a->config.owner;
        a->owner.body=&a->config.session->backend->state.body;a->owner.spec=&a->config.session->spec;
        a->owner.vehicle_policy=&a->config.vehicle;
        if(!mw_body_object_actor_bind(&a->actor,mw_driving_world_body_geometry(a->config.world))||
           !mw_driving_world_defer_publication(a->config.world,true)){mw_driving_batch_close(b);return false;}
        a->owns_publication=true;
    }
    for(size_t rank=0;rank<b->count;rank++)for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;if(a->config.constructor_rank!=rank)continue;
        if(mw_body_object_grid_register(&b->grid,a->config.source_index,&a->owner,&a->actor,
            a->config.constructor_position,a->config.constructor_radius)<0){mw_driving_batch_close(b);return false;}
    }
    for(size_t i=0;i<b->count;i++){b->actors[i].config.session->batch_bound=true;b->actors[i].owns_session=true;}
    *out=b;return true;
}
void mw_driving_batch_close(MwDrivingBatch *b){
    if(!b||b->advancing)return;
    if(b->actors)for(size_t i=0;i<b->count;i++){
        if(b->actors[i].tick.phase)mw_driving_session_tick_abort(&b->actors[i].tick);
        if(b->actors[i].owns_publication)(void)mw_driving_world_defer_publication(b->actors[i].config.world,false);
        if(b->actors[i].owns_session){
            b->actors[i].config.session->backend->debt_seconds=b->debt;
            b->actors[i].config.session->batch_bound=false;
        }
    }
    free(b->actors);free(b->events);free(b->pair_events);free(b->outputs);free(b);
}
static void peer_policy(BatchActor *a,const BatchActor *other){
    MwBodyObjectVehiclePolicy *p=&a->trial_policy;*p=a->config.vehicle;
    const MwDrivingSessionFrame *frame=&a->config.session->trial;
    p->is_animating=frame->source.animating;p->is_player=frame->source.player_present;
    p->wheels_on_ground=a->tick.state.previous_contact_count;
    p->other_suspension_present=other->config.vehicle.suspension_present;
    p->other_wheels_on_ground=other->tick.state.previous_contact_count;
    p->other_simable_type=other->trial_owner.simable_type;
    p->other_vehicle_present=other->trial_owner.body_class==MW_BODY_OBJECT_VEHICLE;
    p->other_driver_class=other->config.session->trial.source.driver_class;
    p->other_attribute_1f989f01_present=other->config.attribute_1f989f01_present;
    p->other_attribute_1f989f01=other->config.attribute_1f989f01;
    memcpy(p->forward,a->tick.state.body.orientation+8,12);
}
static BatchActor *slot_actor(MwDrivingBatch *b,unsigned slot){
    for(size_t i=0;i<b->count;i++)if(b->actors[i].config.source_index==slot)return b->actors+i;
    return NULL;
}
static bool drain_numeric(MwDrivingBatch *b,float time){
    for(size_t e=0;e<b->event_count;e++){
        const MwBodyWorldEvent *event=&b->events[e].event;
        for(size_t i=0;i<b->count;i++){
            BatchActor *a=b->actors+i;
            if(event->object_a!=a->trial_owner.entity_id&&event->object_b!=a->trial_owner.entity_id)continue;
            MwPlayerCollisionInput input={.flags=event->type_flags,.owner_is_object_b=event->object_b==a->trial_owner.entity_id,
                .collision_body_present=true,.impulse_a=event->impulse_a,.impulse_b=event->impulse_b,
                .signed_speed=a->config.session->trial.source.signed_speed_cache,.source_time=time};
            memcpy(input.position,event->position,12);memcpy(input.normal,event->normal,12);
            memcpy(input.closing_velocity,event->closing_velocity,12);memcpy(input.object_a_velocity,event->object_a_velocity,12);
            memcpy(input.body_position,a->tick.state.body.position,12);memcpy(input.body_forward,a->tick.state.body.orientation+8,12);
            memcpy(input.body_right,a->tick.state.body.orientation,12);memcpy(input.body_dimension,a->config.session->trial.body.dimension,12);
            if(!mw_player_collision_event(&a->tick.state.collision,&input))return false;
        }
    }
    return true;
}
static bool tick(MwDrivingBatch *b,const MwVehicleRuntimeInput *inputs,size_t *pair_count){
    const float dt=mw_driving_backend_step_seconds(),time=b->actors[0].config.session->backend->source_clock;
    if(!isfinite(time+dt)||b->ticks==UINT64_MAX)return false;
    for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;MwDrivingBackend *backend=a->config.session->backend;
        if(a->owner.entity_id!=a->config.owner.entity_id||a->owner.body!=&backend->state.body||
           a->owner.spec!=&a->config.session->spec||a->owner.mass!=backend->params.body.mass||
           backend->source_clock!=time||backend->ticks==UINT64_MAX)return false;
    }
    b->event_count=0;b->trial_grid=b->grid;
    for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;a->trial_owner=a->owner;a->trial_actor=a->actor;
        a->trial_owner.body=&a->tick.state.body;a->trial_owner.vehicle_policy=&a->trial_policy;
        /* Prepare every full primitive before its original integration. */
        if(a->config.session->backend->state.body.status!=2){
            if(!mw_body_object_actor_prepare(&a->trial_actor,&a->config.session->backend->state.body))goto failed;
        }else if(!a->trial_actor.prepared)goto failed;
        MwVehicleRuntimeInput raw=inputs[i];raw.seconds=dt;raw.source_time=time;
        if(!mw_driving_session_tick_begin_integrate(&a->tick,a->config.session,&raw))goto failed;
        b->grid_bodies[i]=(MwBodyObjectGridBody){a->config.source_index,&a->trial_owner,&a->trial_actor};
    }
    MwBodyObjectGridResult grid;
    if(mw_body_object_grid_update(&b->trial_grid,b->grid_bodies,b->count,b->pairs,MW_BODY_OBJECT_GRID_PAIRS,&grid)<0)goto failed;
    *pair_count=grid.pairs;
    for(size_t i=0;i<grid.pairs;i++){
        BatchActor *a=slot_actor(b,b->pairs[i].a),*other=slot_actor(b,b->pairs[i].b);
        if(!a||!other)goto failed;
        peer_policy(a,other);peer_policy(other,a);MwBodyObjectOverlapResult result;
        if(mw_body_object_overlap(&a->trial_owner,&a->trial_actor,&other->trial_owner,&other->trial_actor,
            time,b->pair_events,b->pair_event_capacity,&result)<0)goto failed;
        for(size_t e=0;e<result.events;e++)if(b->pair_events[e].detached_a||b->pair_events[e].detached_b)goto failed;
        if(!append(b,b->pair_events,result.events))goto failed;
    }
    for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;
        if(!mw_driving_session_tick_end_body(&a->tick))goto failed;
        const MwBodyWorldEvent *events;size_t count;
        if(!mw_driving_world_trial_events(a->config.world,&events,&count)||count>b->event_capacity-b->event_count)goto failed;
        for(size_t e=0;e<count;e++)b->events[b->event_count++]=(MwBodyObjectResolved){.event=events[e]};
    }
    for(size_t i=0;i<b->count;i++)if(!mw_driving_session_tick_physics(&b->actors[i].tick))goto failed;
    if(!drain_numeric(b,time))goto failed;
    /* Every failure-prone phase succeeded. Commit ALL actors before observers. */
    for(size_t i=0;i<b->count;i++){
        BatchActor *a=b->actors+i;b->outputs[i]=a->tick.output;
        a->owner.last_penetration=a->trial_owner.last_penetration;a->actor=a->trial_actor;
        mw_driving_session_tick_commit(&a->tick);
        a->config.session->backend->source_clock=time+dt;a->config.session->backend->ticks++;
    }
    b->grid=b->trial_grid;b->ticks++;b->publish(b->context,b->events,b->event_count,b->outputs,b->count,time);return true;
failed:abort_all(b);return false;
}
MwDrivingBatchAdvance mw_driving_batch_advance(MwDrivingBatch *b,const MwVehicleRuntimeInput *inputs,size_t count,float elapsed,unsigned maximum){
    MwDrivingBatchAdvance out={.status=MW_DRIVING_NOT_READY};
    if(!b||b->advancing)return out;
    out.status=MW_DRIVING_INVALID;out.remaining_seconds=b->debt;
    if(!inputs||count!=b->count||!isfinite(elapsed)||elapsed<0||elapsed>1||!maximum||maximum>MW_DRIVING_MAX_TICKS)return out;
    double debt=b->debt+(double)elapsed;if(debt>1||!isfinite(debt)){out.status=MW_DRIVING_TIME_DEBT;return out;}
    b->debt=debt;b->advancing=true;out.status=MW_DRIVING_OK;
    while(b->debt>=(double)mw_driving_backend_step_seconds()&&out.completed_ticks<maximum){
        size_t pairs=0;if(!tick(b,inputs,&pairs)){out.status=MW_DRIVING_SOURCE_REJECTED;break;}
        b->debt-=(double)mw_driving_backend_step_seconds();out.completed_ticks++;out.pairs=pairs;out.events=b->event_count;
    }
    b->advancing=false;out.remaining_seconds=b->debt;return out;
}
MwBodyObjectOwner *mw_driving_batch_owner(MwDrivingBatch *b,size_t index){return b&&!b->advancing&&index<b->count?&b->actors[index].owner:NULL;}

MwBodyObjectVehiclePolicy *mw_driving_batch_vehicle(MwDrivingBatch *b,size_t index){
    return b&&!b->advancing&&index<b->count?&b->actors[index].config.vehicle:NULL;
}

int mw_driving_batch_goal_reactions(MwDrivingBatch *b,size_t index,
    const MwBodyObjectReactionBindings *bindings,uint32_t old_goal,uint32_t new_goal,
    const MwBodyObjectReactions *selected){
    if(!b||b->advancing||index>=b->count)return -1;
    uint32_t key=0;BatchActor *a=b->actors+index;
    int rc=mw_body_object_select_reactions(bindings,old_goal,new_goal,a->config.session->committed.source.driver_class,&key);
    if(rc<=0)return rc;
    if(key&&(!selected||selected->collection_key!=key))return -1;
    MwBodyObjectVehiclePolicy trial=a->config.vehicle;
    trial.player_reactions_present=key!=0;
    if(key)memcpy(trial.reactions,selected->reactions,sizeof(trial.reactions));
    else memset(trial.reactions,0,sizeof(trial.reactions));
    a->config.vehicle=trial;return 1;
}
