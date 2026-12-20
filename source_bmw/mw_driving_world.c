#include "mw_driving_world.h"
#include "mw_body_end_frame.h"
#include "mw_gekko_math.h"
#include "mw_world_position_global.h"
#include "mw_pursuit_world_ray.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|(uint32_t)p[3];}
static float real_le(const unsigned char *p){uint32_t bits=le32(p);float value;memcpy(&value,&bits,4);return value;}
static float f32(float x){volatile float value=x;return value;}
static bool finite_n(const float *p,size_t n){for(size_t i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static uint32_t crc32(const unsigned char *p,size_t n){uint32_t result=~0u;while(n--){result^=*p++;for(unsigned i=0;i<8;i++)result=(result>>1)^(0xedb88320u&-(result&1u));}return ~result;}
int mw_driving_world_surfaces_open(const void *data,size_t bytes,MwDrivingWorldSurface *out,
    size_t capacity,size_t *count,uint32_t *unknown){
    if(!data||!out||!count||!unknown||bytes<96)return MW_DRIVING_WORLD_INVALID;
    const unsigned char *p=data;uint32_t n=le32(p+8),key=le32(p+12);
    static const unsigned char attributes[32]={0x5b,0x69,0xc4,0x4f,0xfc,0xfc,0x70,0x13,0xa3,0xf2,0x49,0x00,0xb3,0x36,0x17,0x00,0x2b,0x1f,0x68,0xf2,0x48,0x4a,0x91,0x08,0xda,0xa5,0xbf,0xe5,0xd7,0x2a,0xd2,0x0c};
    static const unsigned char executable[32]={0x33,0xc5,0xea,0xe6,0x99,0xf8,0x71,0xbe,0xac,0x05,0x9b,0x69,0x32,0x47,0x5c,0xad,0x5e,0x9f,0x61,0x0b,0xb2,0xb2,0x29,0x8e,0x04,0x6d,0x04,0x37,0x57,0xb9,0x41,0x66};
    if(memcmp(p,"NDS1",4)||le32(p+4)!=1||!n||n>256||!key||
       bytes!=96u+(size_t)n*28u||memcmp(p+16,attributes,32)||memcmp(p+48,executable,32)||
       le32(p+80)!=crc32(p+96,bytes-96))return MW_DRIVING_WORLD_INVALID;
    for(unsigned i=84;i<96;i++)if(p[i])return MW_DRIVING_WORLD_INVALID;
    uint32_t previous=0;bool found=false;
    for(uint32_t i=0;i<n;i++){
        const unsigned char *r=p+96+i*28;uint32_t material=le32(r);
        if(!material||(i&&material<=previous))return MW_DRIVING_WORLD_INVALID;
        previous=material;found|=material==key;
        for(unsigned j=0;j<6;j++){float value=real_le(r+4+j*4);if(!isfinite(value)||value<0)return MW_DRIVING_WORLD_INVALID;}
    }
    if(!found)return MW_DRIVING_WORLD_INVALID;
    if(n>capacity){*count=n;return MW_DRIVING_WORLD_BUDGET;}
    for(uint32_t i=0;i<n;i++){
        const unsigned char *r=p+96+i*28;
        out[i]=(MwDrivingWorldSurface){.wheel={le32(r),real_le(r+4),real_le(r+8),real_le(r+12),real_le(r+16)},
            .world_friction=real_le(r+20),.ground_friction=real_le(r+24)};
    }
    *count=n;*unknown=key;return MW_DRIVING_WORLD_OK;
}

typedef struct {
    MwWorldCacheEntry *instances;
    MwWorldCacheBarrier *barriers;
    MwWheelWorldTriangle *triangles;
    size_t instance_count,barrier_count,triangle_count;
} WorldCache;
typedef struct {
    MwWorldCacheRegion region;
    MwWheelWorldPosition position;
    float ground_plane[4];
    unsigned cache_bank,event_bank,body_contacts;
    size_t event_count;
    MwDrivingWorldStats stats;
} WorldFrame;
struct MwDrivingWorld {
    MwDrivingWorldConfig config;
    bool defer_publication;
    unsigned char *grid_bytes;
    uint32_t *grid_offsets;
    MwWorldGrid grid;
    MwWorldPositionGlobal global;
    MwWorldCacheEntry *instances,*scratch;
    MwWorldCacheLookupSlot *lookup_slots;
    MwWorldCacheLookup lookup;
    size_t instance_count;
    WorldCache cache[2];
    MwBodyWorldEvent *events[2];
    MwDrivingWorldSurface surfaces[MW_DRIVING_SESSION_SURFACES];
    MwWheelWorldSurface wheel_surfaces[MW_DRIVING_SESSION_SURFACES];
    size_t surface_count;
    uint32_t unknown_key;
    MwBodyGroundGeometry geometry;
    WorldFrame committed,trial;
    MwVehicleWorldActor *trial_actor;
    MwDrivingSessionFrame *trial_session;
    MwWorldState activation_snapshot;
    WorldCollisionLoaded loaded[WORLD_COLLISION_MAX_PACKAGES];
    uint32_t loaded_count;
    size_t loaded_bytes;
    MwDrivingWorldStatus status;
    bool ready,seeded,in_trial;
};
static bool fail(MwDrivingWorld *w,MwDrivingWorldStatus status){if(w)w->status=status;return false;}
static const MwDrivingWorldSurface *surface(const MwDrivingWorld *w,uint32_t key){
    for(size_t i=0;i<w->surface_count;i++)if(w->surfaces[i].wheel.key==key)return w->surfaces+i;
    for(size_t i=0;i<w->surface_count;i++)if(w->surfaces[i].wheel.key==w->unknown_key)return w->surfaces+i;
    return NULL;
}
static bool ground_surface(void *context,uint32_t key,uint32_t *resolved,float *friction){
    const MwDrivingWorld *w=context;const MwDrivingWorldSurface *s=surface(w,key);
    if(!s||!resolved||!friction)return false;
    *resolved=s->wheel.key;*friction=s->ground_friction;return true;
}
static bool activation_matches(const MwDrivingWorld *w){
    const WorldCollisionRuntime *c=w->config.collision;
    if(!c||!c->ready||c->active_count!=w->loaded_count||c->arena_used!=w->loaded_bytes||
       memcmp(c->active,w->loaded,c->active_count*sizeof(c->active[0])))return false;
    if(c->group_active){
        if(c->group_active!=mw_world_state_group||c->group_context!=w->config.activation||
           !w->config.activation||memcmp(w->config.activation,&w->activation_snapshot,sizeof(w->activation_snapshot)))return false;
    }else if(w->config.activation)return false;
    return true;
}
static void wheel_view(MwDrivingWorld *w,const WorldFrame *f,MwDrivingSessionFrame *session){
    const WorldCache *cache=w->cache+f->cache_bank;
    session->wheels.triangles=cache->triangles;session->wheels.triangle_count=cache->triangle_count;
    session->wheels.original_cache_order=true;
}
static bool rebuild(MwDrivingWorld *w,WorldFrame *frame,const float position[3]){
    MwWorldCacheRegion next;
    float radius=fmaxf(w->geometry.primitive_radius,3.0f);
    int mask=mw_world_cache_region(&frame->region,position,radius,true,0x1c,&next);
    if(mask<0)return fail(w,MW_DRIVING_WORLD_INVALID);
    if(mask&0xcu){
        unsigned bank=w->in_trial?1u-w->committed.cache_bank:frame->cache_bank;
        WorldCache *cache=w->cache+bank;MwWorldCacheList list={0};
        uint32_t exclude=mw_body_world_collision_mask(w->trial_session?
            w->trial_session->source.driver_class:0);
        int result=mw_world_grid_instances_indexed(&w->grid,&w->lookup,
            next.region_position,next.region_radius,exclude,cache->instances,
            w->config.limits.cached_instances,&list);
        if(result<0)return fail(w,result==WORLD_COLLISION_BUDGET?MW_DRIVING_WORLD_BUDGET:MW_DRIVING_WORLD_INVALID);
        cache->instance_count=list.count;
        result=mw_world_cache_barriers(&list,next.region_position,next.region_radius,exclude,
            cache->barriers,w->config.limits.barriers,&cache->barrier_count);
        if(result<0)return fail(w,result==WORLD_COLLISION_BUDGET?MW_DRIVING_WORLD_BUDGET:MW_DRIVING_WORLD_UNSUPPORTED);
        result=mw_wheel_world_build_triangles(&list,next.region_position,next.region_radius,
            cache->triangles,w->config.limits.triangles,&cache->triangle_count);
        if(result<0)return fail(w,result==-2?MW_DRIVING_WORLD_BUDGET:MW_DRIVING_WORLD_UNSUPPORTED);
        frame->cache_bank=bank;frame->stats.cache_rebuilds++;
    }
    /* Source type0x10 rebuilds the OBB list each time. The admitted immutable
       original grid has no category2 objects and no dynamic registry entries;
       open refuses either unsupported input instead of dropping a candidate. */
    frame->region=next;
    const WorldCache *cache=w->cache+frame->cache_bank;
    frame->stats.collider_radius=radius;frame->stats.instances=w->instance_count;
    frame->stats.cached_instances=cache->instance_count;frame->stats.barriers=cache->barrier_count;
    frame->stats.triangles=cache->triangle_count;
    return true;
}
static bool add_event(MwDrivingWorld *w,WorldFrame *frame,const MwBodyWorldEvent *event){
    if(frame->event_count==w->config.limits.events)return fail(w,MW_DRIVING_WORLD_BUDGET);
    w->events[frame->event_bank][frame->event_count++]=*event;frame->stats.events++;return true;
}
static void probe_geometry(const MwOriginalRigidBody *body,float radius,float dt,
    MwVehicleWorldGeometry *out){
    MwVehicleWorldGeometry g={.shape=2,.overlap=-100000};
    memcpy(g.position,body->position,12);g.position[3]=1;
    for(unsigned i=0;i<3;i++){
        g.normal[i][3]=g.extent[i][3]=1;g.dimension[i]=radius;
        g.delta[i]=f32(body->velocity[i]*dt);
    }
    *out=g;
}
static bool barriers(MwDrivingWorld *w,WorldFrame *frame,MwVehicleWorldActor *actor,
    MwOriginalRigidBody *body,float dt,const MwVehicleBodySpec *spec){
    const WorldCache *cache=w->cache+frame->cache_bank;
    if(!cache->barrier_count)return true;
    uint32_t exclude=mw_body_world_collision_mask(w->trial_session->source.driver_class);
    if(w->geometry.primitive_count>1){
        MwVehicleWorldGeometry probe;probe_geometry(body,w->geometry.primitive_radius,dt,&probe);
        bool any=false;
        for(size_t i=0;i<cache->barrier_count;i++){
            MwVehicleWorldContact contact;
            int hit=mw_vehicle_world_wall_contact(&probe,&cache->barriers[i].barrier,exclude,false,&contact);
            if(hit<0)return fail(w,MW_DRIVING_WORLD_INVALID);
            if(hit){any=true;break;}
        }
        if(!any)return true;
    }
    /* Actual PrimitiveList order is sphere-prepend/box-append. The existing
       wall actor contains filtered BND children; map by bound identity rather
       than assuming the serialized child sequence is the constructor list. */
    for(unsigned p=0;p<w->geometry.primitive_count;p++){
        const MwBodyCollisionShape *shape=w->geometry.primitives+p;
        if(!(shape->runtime_flags&1)||(shape->runtime_flags&8))continue;
        unsigned index=0;for(;index<actor->count;index++)if(actor->primitives[index].bound_index==shape->bound_index)break;
        if(index==actor->count)return fail(w,MW_DRIVING_WORLD_UNSUPPORTED);
        MwVehicleWorldGeometry geometry;
        if(!mw_vehicle_world_geometry(actor,index,body,&geometry))return fail(w,MW_DRIVING_WORLD_INVALID);
        for(size_t i=0;i<cache->barrier_count;i++){
            MwVehicleWorldContact contact;
            int hit=mw_vehicle_world_wall_contact(&geometry,&cache->barriers[i].barrier,
                exclude,!!(shape->runtime_flags&16),&contact);
            if(hit<0)return fail(w,MW_DRIVING_WORLD_INVALID);
            if(!hit)continue;
            const MwDrivingWorldSurface *s=surface(w,contact.material_key);
            if(!s)return fail(w,MW_DRIVING_WORLD_NOT_READY);
            contact.material_key=s->wheel.key;MwBodyWorldEvent event;
            int reacted=mw_body_world_wall(body,w->config.backend->params.body.mass,spec,w->trial_session->source.player_present,
                body->orientation+8,&contact,s->world_friction,w->config.entity_id,shape->material_key,&event);
            if(reacted<0)return fail(w,MW_DRIVING_WORLD_INVALID);
            frame->stats.wall_contacts++;
            if(reacted&&!add_event(w,frame,&event))return false;
            /* Source OnWCollide returns1 even without a positive impulse.
               WCollisionMgr then Geometry.Translate adds to position AND delta. */
            for(unsigned axis=0;axis<3;axis++){
                geometry.position[axis]=f32(geometry.position[axis]+contact.translation[axis]);
                geometry.delta[axis]=f32(geometry.delta[axis]+contact.translation[axis]);
            }
        }
    }
    return true;
}
static bool supported_owner(const MwVehicleSourceContext *source){
    if(source->physics_mode!=MW_VEHICLE_PHYSICS_SIMULATED||source->destroyed)return false;
    if(source->driver_class==0)return source->player_present;
    /* Alive racers/cop cars use the recovered base collision policies and
       reset DeadOnWheels to0. Traffic's source throttle counter and destroyed
       nonplayer timer are separate required producers, not guessed here. */
    return !source->player_present&&(source->driver_class==2||source->driver_class==3);
}
static bool begin(void *context,MwVehicleWorldActor *actor,const MwVehicleRuntimeState *state,
    MwDrivingSessionFrame *session){
    MwDrivingWorld *w=context;
    if(!w||!w->ready||!w->seeded||w->in_trial||!actor||!state||!session)return false;
    if(!activation_matches(w))return fail(w,MW_DRIVING_WORLD_NOT_READY);
    if(!supported_owner(&session->source))return fail(w,MW_DRIVING_WORLD_UNSUPPORTED);
    w->trial=w->committed;w->trial.event_bank=1u-w->committed.event_bank;
    w->trial.event_count=0;w->trial_actor=actor;w->trial_session=session;w->in_trial=true;
    w->status=MW_DRIVING_WORLD_OK;wheel_view(w,&w->trial,session);return true;
}
static bool global_position(MwDrivingWorld *w,WorldFrame *frame,const float point[3]){
    int result=mw_world_position_global_update(&w->global,&frame->position,
        frame->ground_plane,point,true,true);
    return result>=0||fail(w,MW_DRIVING_WORLD_NOT_READY);
}
static bool end_body(void *context,MwVehicleWorldActor *actor,const MwOriginalRigidBody *previous,
    MwOriginalRigidBody *body,float dt,const MwVehicleBodySpec *spec,MwDrivingSessionFrame *session){
    MwDrivingWorld *w=context;(void)previous;
    if(!w||!w->in_trial||actor!=w->trial_actor||session!=w->trial_session||!body||!spec||
       spec->physical_key!=w->config.spec.physical_key||spec->spec_key!=w->config.spec.spec_key)return false;
    WorldFrame *f=&w->trial;
    if(body->status==0){
        if(!rebuild(w,f,body->position))return false;
        const WorldCache *cache=w->cache+f->cache_bank;
        if(mw_wheel_world_position_update(&f->position,f->ground_plane,cache->triangles,
            cache->triangle_count,body->position,true,true,w->unknown_key)<0)return fail(w,MW_DRIVING_WORLD_INVALID);
        body->flags&=~4u;f->body_contacts=0;
        /* Recovered RBVehicle virtual policies. Player bypasses base world
           flags/spec; live racer/cop follows base. Sleeping status1 takes the
           separate outer path; status2 never reaches this block. */
        bool player=session->source.player_present;
        bool collide_world=player||((body->flags&0x40u)&&!spec->no_world_collisions&&w->geometry.primitive_count!=0);
        if(collide_world&&!barriers(w,f,actor,body,dt,spec))return false;
        unsigned wheel_contacts=w->config.backend->state.previous_contact_count;
        bool collide_ground=!spec->no_ground_collisions&&
            (player||wheel_contacts!=4||(body->flags&8u));
        if(cache->instance_count&&collide_ground){
            if(spec->instance_collisions_3d)return fail(w,MW_DRIVING_WORLD_UNSUPPORTED);
            MwBodyGround2dInput input={.primitives=w->geometry.primitives,
                .primitive_count=w->geometry.primitive_count,.meshes=w->geometry.meshes,
                .mesh_count=w->geometry.mesh_count,.owner_position=f->position,
                .triangles=cache->triangles,.triangle_count=cache->triangle_count,
                .unknown_surface_key=w->unknown_key,.seconds=dt,
                .original_geometry_order=true,.original_cache_order=true};
            memcpy(input.dimension,session->body.dimension,12);memcpy(input.ground_plane,f->ground_plane,16);
            MwBodyGround2dProduced produced;MwBodyGroundResult result;
            if(!mw_body_ground2d_step(body,w->config.backend->params.body.mass,spec,&input,
                ground_surface,w,w->config.entity_id,&produced,&result))return fail(w,MW_DRIVING_WORLD_INVALID);
            f->body_contacts=produced.count;f->stats.ground_contacts+=produced.count;
            if(result.selected_packet!=SIZE_MAX&&!add_event(w,f,&result.event))return false;
        }
        bool wake=false,sleep=false;
        if(!mw_body_end_drag(body,spec,session->body.dimension,&wake))return fail(w,MW_DRIVING_WORLD_INVALID);
        /* Actual supported human IsPlayer path keeps DeadOnWheels at0:
           source increments only destroyed, nonplayer suspension owners. */
        MwVehicleBodySleepInput input={.animating=session->source.animating,
            .had_object_collision=!!(body->flags&8),.suspension_present=true,
            .suspension_contact_count=w->config.backend->state.previous_contact_count,
            .body_contact_count=f->body_contacts,.dead_on_wheels=0};
        if(!mw_vehicle_body_should_sleep(body,session->body.radius,spec->sleep_velocity,&input,&sleep))
            return fail(w,MW_DRIVING_WORLD_INVALID);
        if(sleep)body->status=1;
        (void)wake; /* Actual force helper has already applied state/flag wake. */
    }else if(!global_position(w,f,body->position))return false;
    session->body.levers_in_contact=(uint8_t)f->body_contacts;
    memcpy(session->body.ground_normal,f->ground_plane,16);
    body->flags&=~0x400u;wheel_view(w,f,session);
    f->stats.body_contacts=f->body_contacts;memcpy(f->stats.ground_plane,f->ground_plane,16);
    return true;
}
static bool tail_world(void *context,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeProduced *produced,const MwDrivingSessionFrame *session,
    MwDrivingSessionWorldTail *out){
    MwDrivingWorld *w=context;(void)produced;
    if(!w||!w->in_trial||session!=w->trial_session||!state||!out)return false;
    MwDrivingSessionWorldTail value={.collision_body_present=true,
        .is_in_ground_contact=w->trial.body_contacts!=0||state->previous_contact_count!=0,
        .has_had_collision=!!(state->body.flags&0xcu)};
    memcpy(value.ground_plane,w->trial.ground_plane,16);*out=value;return true;
}
static void commit(void *context,const MwVehicleRuntimeState *state,
    const MwVehicleRuntimeOutput *output,const MwDrivingSessionFrame *session){
    MwDrivingWorld *w=context;
    if(!w||!w->in_trial||!session||!state||!output)return;
    w->trial.stats.ticks++;w->committed=w->trial;w->in_trial=false;
    w->trial_actor=NULL;w->trial_session=NULL;w->status=MW_DRIVING_WORLD_OK;
    if(!w->defer_publication)w->config.publish(w->config.publish_context,w->events[w->committed.event_bank],
        w->committed.event_count,state,output);
}
static void abort_tick(void *context){
    MwDrivingWorld *w=context;if(!w||!w->in_trial)return;
    w->trial=w->committed;w->trial_actor=NULL;w->trial_session=NULL;w->in_trial=false;
}
int mw_driving_world_refresh(MwDrivingWorld *w){
    if(!w||w->in_trial)return MW_DRIVING_WORLD_INVALID;
    w->ready=false;
    const WorldCollisionRuntime *c=w->config.collision;
    if(!c||!c->ready)return w->status=MW_DRIVING_WORLD_NOT_READY;
    if(c->group_active){
        if(!w->config.activation||c->group_active!=mw_world_state_group||
           c->group_context!=w->config.activation||
           !mw_world_state_source_matches(w->config.activation,c->source_sha256))return w->status=MW_DRIVING_WORLD_UNSUPPORTED;
        w->activation_snapshot=*w->config.activation;
    }else if(w->config.activation)return w->status=MW_DRIVING_WORLD_INVALID;
    int result=mw_world_cache_instances(c,w->instances,w->config.limits.instances,&w->instance_count);
    if(result<0)return w->status=result==WORLD_COLLISION_BUDGET?MW_DRIVING_WORLD_BUDGET:MW_DRIVING_WORLD_INVALID;
    if(mw_world_cache_lookup_build(w->instances,w->instance_count,w->lookup_slots,
        w->config.limits.instances,&w->lookup)<0)return w->status=MW_DRIVING_WORLD_INVALID;
    w->loaded_count=c->active_count;w->loaded_bytes=c->arena_used;
    memcpy(w->loaded,c->active,c->active_count*sizeof(c->active[0]));
    w->global=(MwWorldPositionGlobal){.grid=&w->grid,.candidates=w->instances,
        .candidate_count=w->instance_count,.scratch=w->scratch,
        .scratch_capacity=w->config.limits.instances,.unknown_surface_key=w->unknown_key,.lookup=&w->lookup};
    w->committed.region.initialized=false;w->ready=true;return w->status=MW_DRIVING_WORLD_OK;
}
void mw_driving_world_close(MwDrivingWorld *w){
    if(!w)return;
    free(w->grid_bytes);free(w->grid_offsets);free(w->instances);free(w->scratch);free(w->lookup_slots);
    for(unsigned i=0;i<2;i++){
        free(w->cache[i].instances);free(w->cache[i].barriers);free(w->cache[i].triangles);free(w->events[i]);
    }
    free(w);
}
int mw_driving_world_open(MwDrivingWorld **out,const MwDrivingWorldConfig *config){
    if(!out||*out||!config||!config->backend||!config->backend->loaded||!config->collision||
       !config->grid.data||config->grid.bytes!=551168||!config->surfaces.data||!config->publish||
       !config->entity_id||!config->limits.instances||config->limits.instances>16384||
       !config->limits.cached_instances||config->limits.cached_instances>16384||
       !config->limits.barriers||!config->limits.triangles||!config->limits.events||
       config->spec.physical_key!=config->backend->params.wheels.physical_key)return MW_DRIVING_WORLD_INVALID;
    if(config->dynamic_objects)return MW_DRIVING_WORLD_UNSUPPORTED;
    if(crc32(config->grid.data,config->grid.bytes)!=0x44933e36u)return MW_DRIVING_WORLD_INVALID;
    MwDrivingWorld *w=calloc(1,sizeof(*w));if(!w)return MW_DRIVING_WORLD_BUDGET;
    w->config=*config;int result=MW_DRIVING_WORLD_BUDGET;
    if(mw_driving_world_surfaces_open(config->surfaces.data,config->surfaces.bytes,w->surfaces,
        MW_DRIVING_SESSION_SURFACES,&w->surface_count,&w->unknown_key)<0){result=MW_DRIVING_WORLD_INVALID;goto error;}
    for(size_t i=0;i<w->surface_count;i++)w->wheel_surfaces[i]=w->surfaces[i].wheel;
    if(!config->borrow_grid)w->grid_bytes=malloc(config->grid.bytes);
    w->grid_offsets=malloc(65536*sizeof(w->grid_offsets[0]));
    w->instances=calloc(config->limits.instances,sizeof(w->instances[0]));
    w->scratch=calloc(config->limits.instances,sizeof(w->scratch[0]));
    w->lookup_slots=calloc(config->limits.instances,sizeof(w->lookup_slots[0]));
    if((!config->borrow_grid&&!w->grid_bytes)||!w->grid_offsets||!w->instances||!w->scratch||!w->lookup_slots)goto error;
    if(!config->borrow_grid)memcpy(w->grid_bytes,config->grid.data,config->grid.bytes);
    if(mw_world_grid_open(config->borrow_grid?config->grid.data:w->grid_bytes,config->grid.bytes,w->grid_offsets,65536,&w->grid)<0){result=MW_DRIVING_WORLD_INVALID;goto error;}
    for(size_t i=0;i<(size_t)w->grid.rows*w->grid.columns;i++){
        uint32_t at=w->grid.node_offsets[i];
        if(at!=UINT32_MAX&&(be32(w->grid.data+at)||w->grid.data[at+10])){result=MW_DRIVING_WORLD_UNSUPPORTED;goto error;}
    }
    for(unsigned i=0;i<2;i++){
        WorldCache *c=w->cache+i;
        c->instances=calloc(config->limits.cached_instances,sizeof(c->instances[0]));
        c->barriers=calloc(config->limits.barriers,sizeof(c->barriers[0]));
        c->triangles=calloc(config->limits.triangles,sizeof(c->triangles[0]));
        w->events[i]=calloc(config->limits.events,sizeof(w->events[i][0]));
        if(!c->instances||!c->barriers||!c->triangles||!w->events[i])goto error;
    }
    if(mw_body_ground_geometry_open(&w->geometry,config->backend->actor.compound.data,
        config->backend->actor.compound.bytes,config->backend->actor.compound.model_key,
        config->spec.collision_box_pad,ground_surface,w)<0){result=MW_DRIVING_WORLD_UNSUPPORTED;goto error;}
    result=mw_driving_world_refresh(w);if(result<0)goto error;
    *out=w;return MW_DRIVING_WORLD_OK;
error:
    mw_driving_world_close(w);return result;
}
int mw_driving_world_seed(MwDrivingWorld *w,const MwVehicleBodyInitialization *initial,
    const MwVehicleSourceContext *source,MwDrivingSessionFrame *out){
    if(!w||!w->ready||w->in_trial||!w->config.backend->started||!initial||!source||!out||
       !finite_n(initial->dimension,3)||!finite_n(initial->ground_normal,4)||
       !activation_matches(w))return MW_DRIVING_WORLD_NOT_READY;
    if(!supported_owner(source))return MW_DRIVING_WORLD_UNSUPPORTED;
    const MwDrivingBackend *b=w->config.backend;MwDrivingSessionFrame frame={.source=*source,.body=*initial};
    frame.wheels.surfaces=w->wheel_surfaces;frame.wheels.surface_count=w->surface_count;
    frame.wheels.unknown_surface_key=w->unknown_key;frame.wheels.use_cache=true;
    frame.wheels.body_height=b->params.body.halfextent[1]*2;
    for(unsigned i=0;i<4;i++){
        frame.wheels.radii[i]=b->state.wheels.wheels[i].tire.brake.radius_m;
        frame.wheels.previous_compression[i]=b->state.wheels.wheels[i].compression;
    }
    WorldFrame committed={0};committed.position.surface_key=w->unknown_key;
    memcpy(committed.ground_plane,initial->ground_normal,16);
    if(!rebuild(w,&committed,b->state.body.position))return w->status;
    const WorldCache *cache=w->cache+committed.cache_bank;
    if(mw_wheel_world_position_update(&committed.position,committed.ground_plane,cache->triangles,
        cache->triangle_count,b->state.body.position,true,true,w->unknown_key)<0)return MW_DRIVING_WORLD_INVALID;
    memcpy(frame.body.ground_normal,committed.ground_plane,16);
    memcpy(committed.stats.ground_plane,committed.ground_plane,16);
    wheel_view(w,&committed,&frame);
    MwPhysicsContactVector mounts[4];mw_physics_contact_mounts(&b->params.wheels.dimensions,
        b->params.wheels.track_width,b->params.wheels.front_axle,b->params.wheels.wheel_base,
        b->params.body.halfextent[1],mounts);
    float matrix[16];memcpy(matrix,b->state.body.orientation,64);memcpy(matrix+12,b->state.body.position,12);
    MwPhysicsContactVector linear={b->state.body.velocity[0],b->state.body.velocity[1],b->state.body.velocity[2]},
        angular={b->state.body.angular_velocity[0],b->state.body.angular_velocity[1],b->state.body.angular_velocity[2]};
    if(!mw_wheel_world_init_positions(&frame.wheels,matrix,mounts,&linear,&angular,NULL,NULL,NULL))return MW_DRIVING_WORLD_INVALID;
    w->committed=committed;w->seeded=true;*out=frame;return MW_DRIVING_WORLD_OK;
}
bool mw_driving_world_hooks(MwDrivingWorld *w,MwDrivingSessionHooks *out){
    if(!w||!w->ready||!w->seeded||!out)return false;
    *out=(MwDrivingSessionHooks){.begin=begin,.end_body=end_body,.tail_world=tail_world,
        .commit=commit,.abort=abort_tick,.context=w};return true;
}
bool mw_driving_world_stats(const MwDrivingWorld *w,MwDrivingWorldStats *out){
    if(!w||!out)return false;
    *out=w->committed.stats;out->status=w->status;return true;
}
bool mw_driving_world_trial_events(const MwDrivingWorld *w,const MwBodyWorldEvent **events,size_t *count){
    if(!w||!w->in_trial||!events||!count)return false;
    *events=w->events[w->trial.event_bank];*count=w->trial.event_count;return true;
}
static bool placement_height(void *context,const float point[3],bool rigorous,bool prefer,
    bool *hit,float *height){
    MwDrivingWorld *w=context;
    if(!w||!w->ready||!activation_matches(w))return fail(w,MW_DRIVING_WORLD_NOT_READY);
    return mw_world_position_global_placement_height(&w->global,point,rigorous,prefer,hit,height)||
        fail(w,MW_DRIVING_WORLD_NOT_READY);
}
bool mw_driving_world_placement_with_height(MwDrivingWorld *w,float halfheight,MwVehicleGroundPlacementHooks *out){
    if(!w||!w->ready||w->in_trial||!out||!isfinite(halfheight)||halfheight<=0)return false;
    if(!mw_world_position_global_placement_begin(&w->global,halfheight))return false;
    *out=(MwVehicleGroundPlacementHooks){placement_height,w};return true;
}
bool mw_driving_world_placement_hooks(MwDrivingWorld *w,MwVehicleGroundPlacementHooks *out){
    return w&&mw_driving_world_placement_with_height(w,w->config.backend->params.body.halfextent[1],out);
}

bool mw_driving_world_height(MwDrivingWorld *w,const float point[3],bool rigorous,bool *hit,float *height){
    if(!w||!w->ready||w->in_trial||!point||!hit||!height||!activation_matches(w))return false;
    float normal[3],h;int rc=mw_world_position_global_height(&w->global,point,rigorous,&h,normal);
    if(rc<0)return false;
    *hit=rc!=0;if(rc)*height=h;return true;
}
bool mw_driving_world_terrain(const MwDrivingWorld *w,MwDrivingTerrainView *out){
    if(!w||!out||!w->ready||!w->seeded||w->in_trial||!activation_matches(w))return false;
    const WorldCache *cache=w->cache+w->committed.cache_bank;
    *out=(MwDrivingTerrainView){cache->triangles,cache->triangle_count};return true;
}
bool mw_driving_world_pursuit_ray(void *context,const float from[4],const float to[4],unsigned mode,bool *hit){
    MwDrivingWorld *w=context;
    if(!w||!w->ready||w->in_trial||!hit||mode!=3||!activation_matches(w))return false;
    /* Bind only for this synchronous query, after activation verification.
       No callback retains borrowed CI pointers across refresh/compaction. */
    MwPursuitWorldRayContext ray={0};
    return mw_pursuit_world_ray_bind(&ray,&w->grid,&w->lookup,w->scratch,
        w->config.limits.instances,0)&&mw_pursuit_world_ray_query(&ray,from,to,mode,hit);
}

const MwBodyGroundGeometry *mw_driving_world_body_geometry(const MwDrivingWorld *w){return w&&w->ready?&w->geometry:NULL;}
bool mw_driving_world_defer_publication(MwDrivingWorld *w,bool defer){
    if(!w||!w->ready||w->in_trial||(defer&&w->defer_publication))return false;
    w->defer_publication=defer;return true;
}
