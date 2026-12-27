#include "mw_driving_app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct MwDrivingApp {
    MwDrivingAppConfig config;
    MwDrivingBackend backend;
    MwVehicleBodySpec spec;
    MwVehicleSourceContext owner;
    MwDrivingBytes grid,surfaces;
    MwDrivingWorld *world;
    MwDrivingSession *session;
    MwDrivingSessionHooks world_hooks;
    MwVehicleBodyInitialization initialization;
    MwPlayerCollisionState pending_collision;
    MwImpactContact impact;
    float offset[3],tick_time,committed_time,wheel_rotation_radians[4];
    uint64_t collision_events,engine_blown_events;
    bool pending,in_advance,batch_bound;
    char error[192];
};
static bool error(MwDrivingApp *a,const char *message){snprintf(a->error,sizeof(a->error),"%s",message);return false;}
static bool path(char out[1024],const char *root,const char *name,const char *extension){
    int n=snprintf(out,1024,"%s/physics/%s.%s",root,name,extension);return n>0&&n<1024;
}
static bool read_asset(const char *root,const char *name,const char *extension,MwDrivingBytes *out){
    char p[1024];if(!path(p,root,name,extension))return false;
    FILE *f=fopen(p,"rb");if(!f)return false;
    bool ok=false;void *data=NULL;
    if(!fseek(f,0,SEEK_END)){long n=ftell(f);if(n>0&&n<=16*1024*1024&&!fseek(f,0,SEEK_SET)){
        data=malloc((size_t)n);if(data&&fread(data,1,(size_t)n,f)==(size_t)n){*out=(MwDrivingBytes){data,(size_t)n};ok=true;}
    }}
    fclose(f);if(!ok)free(data);return ok;
}
static bool copy_profile_bytes(MwDrivingBytes source,MwDrivingBytes *out){
    if(!source.data||!source.bytes||source.bytes>65536)return false;
    void *copy=malloc(source.bytes);if(!copy)return false;
    memcpy(copy,source.data,source.bytes);*out=(MwDrivingBytes){copy,source.bytes};return true;
}
static bool begin(void *context,MwVehicleWorldActor *actor,const MwVehicleRuntimeState *state,MwDrivingSessionFrame *frame){
    MwDrivingApp *a=context;a->pending=false;a->tick_time=a->backend.source_clock;
    return a->world_hooks.begin(a->world_hooks.context,actor,state,frame);
}
static bool end_body(void *context,MwVehicleWorldActor *actor,const MwOriginalRigidBody *previous,
    MwOriginalRigidBody *body,float dt,const MwVehicleBodySpec *spec,MwDrivingSessionFrame *frame){
    MwDrivingApp *a=context;return a->world_hooks.end_body(a->world_hooks.context,actor,previous,body,dt,spec,frame);
}
static bool tail_world(void *context,const MwVehicleRuntimeState *state,const MwVehicleRuntimeProduced *produced,
    const MwDrivingSessionFrame *frame,MwDrivingSessionWorldTail *out){
    MwDrivingApp *a=context;return a->world_hooks.tail_world(a->world_hooks.context,state,produced,frame,out);
}
/* EventManager.RunEvents follows all normal-speed priorities. Stage the source
   suspension listener after Physics, then publish only when this tick commits. */
static bool after_tail(void *context,const MwVehicleRuntimeState *state,const MwVehicleRuntimeOutput *output,
    const MwDrivingSessionFrame *frame,const MwChassisTailOutput *tail){
    MwDrivingApp *a=context;(void)output;(void)tail;
    const MwBodyWorldEvent *events;size_t count;
    if(!mw_driving_world_trial_events(a->world,&events,&count))return false;
    MwPlayerCollisionState pending=state->collision;
    for(size_t i=0;i<count;i++){
        const MwBodyWorldEvent *e=events+i;
        if(e->object_a!=a->config.entity_id&&e->object_b!=a->config.entity_id)return false;
        MwPlayerCollisionInput input={.flags=e->type_flags,.owner_is_object_b=e->object_b==a->config.entity_id,
            .collision_body_present=true,.impulse_a=e->impulse_a,.impulse_b=e->impulse_b,
            .signed_speed=frame->source.signed_speed_cache,.source_time=a->tick_time};
        memcpy(input.position,e->position,12);memcpy(input.normal,e->normal,12);
        memcpy(input.closing_velocity,e->closing_velocity,12);memcpy(input.object_a_velocity,e->object_a_velocity,12);
        memcpy(input.body_position,state->body.position,12);memcpy(input.body_forward,state->body.orientation+8,12);
        memcpy(input.body_right,state->body.orientation,12);memcpy(input.body_dimension,frame->body.dimension,12);
        if(!mw_player_collision_event(&pending,&input))return false;
    }
    a->pending_collision=pending;a->pending=true;return true;
}
static void publish(void *context,const MwBodyWorldEvent *events,size_t count,
    const MwVehicleRuntimeState *state,const MwVehicleRuntimeOutput *output){
    MwDrivingApp *a=context;
    for(size_t i=0;i<count;i++)
        mw_impact_event(&a->impact,events+i,a->config.entity_id,state->body.orientation+8);
    if(a->pending)a->backend.state.collision=a->pending_collision;
    a->collision_events+=count;a->pending=false;
    if(a->config.events)a->config.events(a->config.event_context,events,count,a->tick_time);
    if(a->config.effects){
        MwDrivingAppEffects effects={.source_time=a->tick_time,.story=a->backend.state.story_engine,
            .gear=output->gear_event,.engine_blown_event=output->engine_blown_event,.wake_event=output->wake_event};
        a->config.effects(a->config.effects_context,&effects);
    }
}
static void commit(void *context,const MwVehicleRuntimeState *state,const MwVehicleRuntimeOutput *output,
    const MwDrivingSessionFrame *frame){
    MwDrivingApp *a=context;a->committed_time=a->tick_time;a->engine_blown_events+=output->engine_blown_event;
    /* Visual wheel phase follows each committed simulation tick. Sampling only
       the last angular speed loses rotation during acceleration/braking when
       a render frame advances multiple source ticks. It never feeds physics. */
    for(unsigned i=0;i<4;i++)a->wheel_rotation_radians[i]=fmodf(a->wheel_rotation_radians[i]+
        state->wheels.wheels[i].tire.brake.angular_speed*mw_driving_backend_step_seconds(),6.283185307179586f);
    a->world_hooks.commit(a->world_hooks.context,state,output,frame);
}
static void abort_tick(void *context){MwDrivingApp *a=context;a->pending=false;a->world_hooks.abort(a->world_hooks.context);}
static MwDrivingSessionHooks hooks(MwDrivingApp *a){
    return (MwDrivingSessionHooks){.begin=begin,.end_body=end_body,.tail_world=tail_world,
        .commit=commit,.abort=abort_tick,.context=a,.after_tail=after_tail};
}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool basename48(const unsigned char *p){
    unsigned n=0;for(;n<48&&p[n];n++)if(!((p[n]>='a'&&p[n]<='z')||(p[n]>='A'&&p[n]<='Z')||
        (p[n]>='0'&&p[n]<='9')||p[n]=='_'||p[n]=='-'))return false;
    if(!n||n==48)return false;
    for(;n<48;n++)if(p[n])return false;
    return true;
}
static bool binding(const char *root,uint32_t physical,uint32_t *model,char profile[48],char bounds[48]){
    MwDrivingBytes file={0};if(!read_asset(root,"vehicle-bindings","ndb",&file))return false;
    const unsigned char *p=file.data;bool valid=file.bytes>=16&&!memcmp(p,"NDB1",4)&&le32(p+4)==1;
    uint32_t count=valid?le32(p+8):0;
    valid=valid&&count&&count<=256&&le32(p+12)==104&&file.bytes==16+(size_t)count*104;
    bool found=false;uint32_t previous=0;
    for(uint32_t i=0;valid&&i<count;i++){
        const unsigned char *r=p+16+i*104;uint32_t key=le32(r),m=le32(r+4);
        valid=key&&m&&(!i||key>previous)&&basename48(r+8)&&basename48(r+56);previous=key;
        if(valid&&key==physical){if(*model&&*model!=m){valid=false;break;}*model=m;
            memcpy(profile,r+8,48);memcpy(bounds,r+56,48);found=true;}
    }
    free((void*)file.data);return valid&&found;
}
int mw_driving_app_open(MwDrivingApp **out,const MwDrivingAppConfig *config,char *message,size_t capacity){
    if(!out||*out||!config||!config->asset_root||!config->collision||!config->entity_id)return MW_DRIVING_APP_INVALID;
    MwDrivingAppConfig selected=*config;char profile[48],bounds[48];
    if(!config->profile||!config->bounds){
        if(config->profile||config->bounds||!binding(config->asset_root,config->physical_key,&selected.model_key,profile,bounds)){
            if(message&&capacity)snprintf(message,capacity,"Invalid vehicle-bindings.ndb or missing car %08lx",(unsigned long)config->physical_key);
            return MW_DRIVING_APP_ASSET;
        }
        selected.profile=profile;selected.bounds=bounds;
    }
    config=&selected;
    unsigned char profile_check[48]={0},bounds_check[48]={0};
    if(strlen(config->profile)>=48||strlen(config->bounds)>=48)return MW_DRIVING_APP_INVALID;
    memcpy(profile_check,config->profile,strlen(config->profile));memcpy(bounds_check,config->bounds,strlen(config->bounds));
    if(!basename48(profile_check)||!basename48(bounds_check))return MW_DRIVING_APP_INVALID;
    MwDrivingApp *a=calloc(1,sizeof(*a));if(!a)return MW_DRIVING_APP_BUDGET;
    a->config=*config;
    /* Strings are used only while loading; live simulation retains no paths. */
    MwDrivingBytes nbs={0},nvp={0};int status=MW_DRIVING_APP_ASSET;
    bool body_ready=config->vehicle_profile?copy_profile_bytes(config->vehicle_profile->body_spec,&nbs):
        read_asset(config->asset_root,config->profile,"nbs",&nbs);
    if(!body_ready){snprintf(a->error,sizeof(a->error),"Cannot read car body profile %.47s.nbs",config->profile);goto failed;}
    bool owner_ready=config->vehicle_profile?copy_profile_bytes(config->vehicle_profile->owner,&nvp):
        read_asset(config->asset_root,config->profile,"nvp",&nvp);
    if(!owner_ready){snprintf(a->error,sizeof(a->error),"Cannot read car owner profile %.47s.nvp",config->profile);goto failed;}
    MwVehicleSourceParams owner;
    if(!mw_vehicle_body_spec_open(&a->spec,nbs.data,nbs.bytes)){
        snprintf(a->error,sizeof(a->error),"Invalid car body profile %.47s.nbs",config->profile);goto failed;
    }
    if(!mw_vehicle_source_params_open(&owner,nvp.data,nvp.bytes)){
        snprintf(a->error,sizeof(a->error),"Invalid car owner profile %.47s.nvp",config->profile);goto failed;
    }
    if(a->spec.physical_key!=config->physical_key){
        snprintf(a->error,sizeof(a->error),"Car body key %08lx; expected %08lx",(unsigned long)a->spec.physical_key,(unsigned long)config->physical_key);goto failed;
    }
    if(owner.physical_key!=config->physical_key){
        snprintf(a->error,sizeof(a->error),"Car owner key %08lx; expected %08lx",(unsigned long)owner.physical_key,(unsigned long)config->physical_key);goto failed;
    }
    if(!mw_vehicle_source_context_init(&a->owner,&owner)){
        snprintf(a->error,sizeof(a->error),"Car owner context rejected: %.47s.nvp",config->profile);goto failed;
    }
    if(config->owner){
        if(config->owner->chassis.physical_key!=owner.physical_key||config->owner->chassis.chassis_key!=owner.chassis_key){error(a,"Owner does not match selected profile");goto failed;}
        a->owner=*config->owner;
    }
    bool local_human=a->owner.driver_class==0&&a->owner.player_present&&a->owner.input_player_behavior_present;
    bool source_ai=(a->owner.driver_class==2||a->owner.driver_class==3)&&!a->owner.player_present&&
        !a->owner.input_player_behavior_present&&a->owner.ai_controls_present;
    if((!local_human&&!source_ai)||a->owner.destroyed){error(a,"Unsupported source owner/behavior assignment");status=MW_DRIVING_APP_UNSUPPORTED;goto failed;}
    char directory[1024];int n=snprintf(directory,sizeof(directory),"%s/physics",config->asset_root);
    bool backend_ready=false;
    if(n>0&&(size_t)n<sizeof(directory)){
        if(config->vehicle_profile){
            MwDrivingBytes bounds_bytes={0};
            if(read_asset(config->asset_root,config->bounds,"bnd",&bounds_bytes)){
                const MwDrivingAppProfile *p=config->vehicle_profile;
                MwDrivingAssets assets={.runtime=p->runtime,.wheels=p->wheels,.mechanical=p->mechanical,
                    .bounds=bounds_bytes,.model_key=config->model_key};
                memcpy(assets.collision_box_pad,a->spec.collision_box_pad,12);
                backend_ready=mw_driving_backend_open(&a->backend,&assets);
                if(backend_ready)a->backend.owned_bounds=(void *)bounds_bytes.data;
                else free((void *)bounds_bytes.data);
            }
        }else backend_ready=mw_driving_backend_open_files(&a->backend,directory,config->profile,config->bounds,config->model_key,a->spec.collision_box_pad);
    }
    if(!backend_ready){
        error(a,"Missing or mismatched staged source vehicle assets");goto failed;
    }
    if(!read_asset(config->asset_root,"world-grid","carp",&a->grid)||!read_asset(config->asset_root,"surfaces","nds",&a->surfaces)){
        error(a,"Missing original world grid/surface catalog");goto failed;
    }
    if(a->backend.actor.compound.bytes<46){error(a,"Invalid source BND root");goto failed;}
    const unsigned char *p=a->backend.actor.compound.data;int16_t extra[3];
    for(unsigned i=0;i<3;i++)extra[i]=(int16_t)((uint16_t)p[40+2*i]|(uint16_t)p[41+2*i]<<8);
    if(!mw_vehicle_model_offset(extra,a->offset)){error(a,"Invalid source model origin");goto failed;}
    free((void*)nbs.data);free((void*)nvp.data);a->config.asset_root=NULL;a->config.profile=NULL;a->config.bounds=NULL;a->config.owner=NULL;a->config.vehicle_profile=NULL;
    *out=a;if(message&&capacity)*message=0;return MW_DRIVING_APP_OK;
failed:
    if(message&&capacity)snprintf(message,capacity,"%s",a->error);
    free((void*)nbs.data);free((void*)nvp.data);mw_driving_app_close(a);return status;
}
void mw_driving_app_close(MwDrivingApp *a){
    if(!a||a->in_advance||a->batch_bound)return;
    if(a->session){mw_driving_session_close(a->session);free(a->session);}
    mw_driving_world_close(a->world);mw_driving_backend_close(&a->backend);
    free((void*)a->grid.data);free((void*)a->surfaces.data);free(a);
}
static bool reset_body(MwDrivingApp *a,MwDrivingWorld *world,const float position[3],const float forward[3],
    MwOriginalRigidBody *body,MwVehicleBodyInitialization *initialization){
    MwVehicleGroundPlacementInput input={.halfextent_y=a->backend.params.body.halfextent[1],
        .gravity=a->spec.gravity,.mass=a->backend.params.body.mass,.has_suspension=true};
    memcpy(input.position,position,12);memcpy(input.forward,forward,12);
    input.tunings_present=a->owner.tunings_present;input.tuning_ride_height_inches=a->owner.tunings[3];
    MwPhysicsContactVector mounts[4];mw_physics_contact_mounts(&a->backend.params.wheels.dimensions,
        a->backend.params.wheels.track_width,a->backend.params.wheels.front_axle,a->backend.params.wheels.wheel_base,
        input.halfextent_y,mounts);
    for(unsigned i=0;i<4;i++){input.wheel_local[i][0]=mounts[i].x;input.wheel_local[i][1]=mounts[i].y;input.wheel_local[i][2]=mounts[i].z;}
    for(unsigned i=0;i<2;i++){input.spring_stiffness_lb_inches[i]=a->backend.params.wheels.axles[i].spring_stiffness;
        input.ride_height_inches[i]=a->backend.params.wheels.axles[i].ride_height_inches;}
    MwVehicleBodyConstruction construction={.physical=a->backend.params.body,.simable_type=1,.active=true};
    memcpy(construction.local_cg,a->spec.local_cg,12);memcpy(construction.drag,a->spec.drag,12);
    memcpy(construction.angular_drag,a->spec.angular_drag,12);memcpy(construction.position,position,12);
    MwVehicleGroundPlacementHooks height;MwVehicleGroundPlacement pose;
    return mw_vehicle_spawn_matrix(forward,NULL,construction.matrix)&&
        mw_vehicle_body_construct(&construction,body,initialization)&&mw_driving_world_placement_hooks(world,&height)&&
        mw_vehicle_ground_placement(&input,&height,&pose)&&pose.grounded&&
        mw_vehicle_body_place(body,initialization,1,pose.matrix,pose.position);
}
bool mw_driving_app_spawn_native(MwDrivingApp *a,const float position[3],const float forward[3],float time){
    if(!a||a->in_advance||a->batch_bound||!position||!forward||!isfinite(time)||time<0)return false;
    MwDrivingWorld *world=NULL;
    MwDrivingWorldConfig config={.collision=a->config.collision,.activation=a->config.activation,
        .grid=a->grid,.borrow_grid=true,.surfaces=a->surfaces,.backend=&a->backend,.spec=a->spec,
        .limits=a->config.limits,.entity_id=a->config.entity_id,.publish=publish,.publish_context=a};
    int status=mw_driving_world_open(&world,&config);
    if(status){
        snprintf(a->error,sizeof(a->error),"Static world %d (%s)",status,
            status==MW_DRIVING_WORLD_BUDGET?"memory budget":"setup failed");
        return false;
    }
    MwOriginalRigidBody body;MwVehicleBodyInitialization initialization;
    MwPhysicsTransmissionEngineStepState engine;
    if(!reset_body(a,world,position,forward,&body,&initialization)||!mw_driving_backend_engine_construct(&a->backend,&engine)){
        mw_driving_world_close(world);return error(a,"Original terrain placement failed");
    }
    MwVehicleRuntimeState old_state=a->backend.state;MwVehicleWorldActor old_actor=a->backend.actor;
    float old_clock=a->backend.source_clock;double old_debt=a->backend.debt_seconds;
    uint64_t old_ticks=a->backend.ticks;bool old_started=a->backend.started;
    MwDrivingSession *session=calloc(1,sizeof(*session));MwDrivingSessionFrame seed;
    MwDrivingSessionHooks wrapped=hooks(a),world_hooks;
    bool started=session&&mw_driving_backend_start(&a->backend,&body,&engine,time+mw_driving_backend_step_seconds())&&
        !mw_driving_world_seed(world,&initialization,&a->owner,&seed)&&mw_driving_world_hooks(world,&world_hooks)&&
        mw_driving_session_open(session,&a->backend,&a->spec,&seed,&wrapped);
    if(!started){
        if(session){mw_driving_session_close(session);free(session);}mw_driving_world_close(world);
        a->backend.state=old_state;a->backend.actor=old_actor;a->backend.source_clock=old_clock;
        a->backend.debt_seconds=old_debt;a->backend.ticks=old_ticks;a->backend.started=old_started;
        return error(a,"Original source actor initialization failed");
    }
    if(a->session){mw_driving_session_close(a->session);free(a->session);}mw_driving_world_close(a->world);
    a->world=world;a->session=session;a->world_hooks=world_hooks;a->initialization=initialization;
    a->impact=(MwImpactContact){0};
    a->collision_events=0;a->engine_blown_events=0;a->pending=false;a->committed_time=time;a->error[0]=0;
    memset(a->wheel_rotation_radians,0,sizeof(a->wheel_rotation_radians));return true;
}
bool mw_driving_app_spawn_source(MwDrivingApp *a,const MwEventNode *node,float time){
    if(!a||!node||(node->present&3)!=3)return false;
    float angle=node->rotation*.017453292519943295f,sine,cosine;
    if(!mw_player_source_sincos(angle,&sine,&cosine))return false;
    float position[3]={-node->position[1],node->position[2],node->position[0]},forward[3]={-sine,0,cosine};
    return mw_driving_app_spawn_native(a,position,forward,time);
}
bool mw_driving_app_spawn_event(MwDrivingApp *a,const MwEventCatalog *catalog,uint32_t key,float time){
    MwEventDefinition event;MwEventNode node;return mw_event_catalog_find(catalog,key,&event)&&
        mw_event_catalog_node(catalog,event.start,&node)&&mw_driving_app_spawn_source(a,&node,time);
}
bool mw_driving_app_refresh_world(MwDrivingApp *a){return a&&!a->in_advance&&a->world&&
    (mw_driving_world_refresh(a->world)==0||error(a,"Source world refresh refused"));}
MwDrivingAdvance mw_driving_app_advance(MwDrivingApp *a,const MwVehicleRuntimeInput *input,float elapsed,unsigned maximum){
    MwDrivingAdvance result={.status=MW_DRIVING_NOT_READY};if(!a||!a->session||a->in_advance||a->batch_bound)return result;
    a->in_advance=true;result=mw_driving_session_advance(a->session,input,elapsed,maximum);a->in_advance=false;
    if(result.status!=MW_DRIVING_OK)error(a,"Source physics tick refused; retained scheduler debt");
    return result;
}
bool mw_driving_app_view(const MwDrivingApp *a,MwDrivingAppView *out){
    if(!a||!a->session||!out)return false;
    MwDrivingAppView v={0};
    if(!mw_driving_backend_view(&a->backend,a->config.viewer_origin,&v.motion)||
       !mw_vehicle_render_matrix(v.motion.body_matrix_native,a->offset,v.render_matrix_original)||
       !mw_driving_world_stats(a->world,&v.world))return false;
    memcpy(v.model_offset,a->offset,12);
    memcpy(v.native_velocity,a->backend.state.body.velocity,12);
    memcpy(v.native_angular_velocity,a->backend.state.body.angular_velocity,12);
    v.story=a->backend.state.story_engine;v.engine_blown_events=a->engine_blown_events;
    v.maximum_speedometer=mw_vehicle_source_max_speed(&a->backend.params);
    v.body_radius=a->session->committed.body.radius;
    /* IsNOSEngaged80269CDC compares activity+104>=1; IsGearChanging80269EBC
       compares actual transmission shift-delay+8C>0. Neither is a request. */
    v.nos_engaged=a->backend.state.engine.nos.activity>=1;
    v.gear_changing=a->backend.state.engine.mechanical.shift_delay>0;
    /* SuspensionRacer.GetNumWheelsOnGround80268ECC reads owner+0x104.
       previous_contact_count is that committed DoWheelForces count, not the
       separate body-contact count. CDActionDrive8006D18C tests it >0. */
    v.camera_grounded=a->backend.state.previous_contact_count>0;
    memcpy(v.wheel_rotation_radians,a->wheel_rotation_radians,sizeof(v.wheel_rotation_radians));
    for(unsigned i=0;i<4;i++){v.wheel_angular_speed[i]=a->backend.state.wheels.wheels[i].tire.brake.angular_speed;
        v.wheel_compression[i]=a->backend.state.wheels.wheels[i].compression;
        const MwPhysicsContactWheel *tire=&a->backend.state.wheels.wheels[i].tire;
        v.wheel_slip[i][0]=tire->normal_load>0 ? tire->longitudinal_slip : 0;
        v.wheel_slip[i][1]=tire->normal_load>0 ? tire->last_lateral_velocity : 0;
    }
    v.signed_speed=a->session->committed.source.signed_speed_cache;v.absolute_speed=a->session->committed.source.absolute_speed_cache;
    v.max_rpm=a->backend.params.powertrain.mechanical.torque.max_rpm;
    v.redline=a->backend.params.powertrain.mechanical.torque.red_line_rpm;
    v.rpm=a->backend.state.engine.mechanical.reported_rpm;v.engine_throttle=a->backend.state.engine.mechanical.applied_throttle;v.source_time=a->committed_time;
    v.steering_turns=a->backend.state.steering.angle_degrees/360;
    v.maximum_steering_degrees=a->backend.state.maximum_steering_degrees;
    v.gear_slot=a->backend.state.engine.mechanical.gear_slot;v.contacts=a->backend.state.previous_contact_count;
    v.ticks=a->backend.ticks;v.collision_events=a->collision_events;*out=v;return true;
}
bool mw_driving_app_model_point(const MwDrivingApp *a,const float local[3],float viewer[3]){
    MwDrivingAppView v;if(!local||!viewer||!mw_driving_app_view(a,&v))return false;
    float render[3];for(unsigned i=0;i<3;i++)render[i]=fmaf(local[2],v.render_matrix_original[8+i],
        fmaf(local[1],v.render_matrix_original[4+i],local[0]*v.render_matrix_original[i]))+v.render_matrix_original[12+i];
    viewer[0]=render[0]-a->config.viewer_origin[0];viewer[1]=render[2]-a->config.viewer_origin[1];
    viewer[2]=-render[1]-a->config.viewer_origin[2];return true;
}
const char *mw_driving_app_error(const MwDrivingApp *a){return a?a->error:"Invalid source driving adapter";}

bool mw_driving_app_clone_reset(void *context,const float position[3],const float forward[3],
    MwOriginalRigidBody *body,MwVehicleBodyInitialization *initialization){
    MwDrivingApp *a=context;if(!a||!body||!initialization||a->in_advance)return false;
    MwDrivingWorld *world=NULL;
    MwDrivingWorldConfig config={.collision=a->config.collision,.activation=a->config.activation,
        .grid=a->grid,.borrow_grid=true,.surfaces=a->surfaces,.backend=&a->backend,.spec=a->spec,
        .limits=a->config.limits,.entity_id=a->config.entity_id,.publish=publish,.publish_context=a};
    if(mw_driving_world_open(&world,&config))return false;
    MwOriginalRigidBody b;MwVehicleBodyInitialization initial;
    bool ok=reset_body(a,world,position,forward,&b,&initial);
    mw_driving_world_close(world);if(ok){*body=b;*initialization=initial;}return ok;
}
bool mw_driving_app_clone_actor(const MwDrivingApp *a,MwOriginalRigidBody *body,
    MwVehicleBodyInitialization *initialization,float offset[3]){
    if(!a||!a->session||!body||!initialization||!offset)return false;
    *body=a->backend.state.body;*initialization=a->session->committed.body;memcpy(offset,a->offset,12);return true;
}

bool mw_driving_app_model_offset(const MwDrivingApp *a,float offset[3]){
    if(!a||!offset)return false;
    memcpy(offset,a->offset,12);return true;
}
static bool ensure_world(MwDrivingApp *a){
    if(!a||a->in_advance)return false;
    if(!a->world){
        MwDrivingWorldConfig config={.collision=a->config.collision,.activation=a->config.activation,
            .grid=a->grid,.borrow_grid=true,.surfaces=a->surfaces,.backend=&a->backend,.spec=a->spec,
            .limits=a->config.limits,.entity_id=a->config.entity_id,.publish=publish,.publish_context=a};
        if(mw_driving_world_open(&a->world,&config))return false;
    }
    return true;
}
bool mw_driving_app_ground_native(MwDrivingApp *a,const float point[3],bool rigorous,bool *hit,float *height){
    return ensure_world(a)&&mw_driving_world_height(a->world,point,rigorous,hit,height);
}
bool mw_driving_app_terrain(const MwDrivingApp *a,MwDrivingTerrainView *out){
    return a&&a->world&&!a->in_advance&&(!a->session||!a->session->trial_active)&&
        mw_driving_world_terrain(a->world,out);
}
bool mw_driving_app_pursuit_ray(void *context,const float from[4],const float to[4],unsigned mode,bool *hit){
    MwDrivingApp *a=context;
    return a&&a->world&&!a->in_advance&&(!a->session||!a->session->trial_active)&&
        mw_driving_world_pursuit_ray(a->world,from,to,mode,hit);
}
bool mw_driving_app_placement_hooks(MwDrivingApp *a,float halfheight,MwVehicleGroundPlacementHooks *out){
    return ensure_world(a)&&mw_driving_world_placement_with_height(a->world,halfheight,out);
}

bool mw_driving_app_batch_bind(MwDrivingApp *a,bool bound,MwDrivingSession **session,MwDrivingWorld **world){
    if(!a||a->in_advance||!a->session||!session||!world)return false;
    if(bound&&(a->batch_bound||a->backend.ticks||a->backend.debt_seconds))return false;
    a->batch_bound=bound;a->pending=false;*session=a->session;*world=a->world;return true;
}

bool mw_driving_app_story_command(MwDrivingApp *a,const MwDrivingStoryCommand *command,MwDrivingStoryReceipt *receipt){
    if(!a||!a->session||a->in_advance||a->session->trial_active||!command||!receipt||
       command->type!=MW_DRIVING_STORY_SABOTAGE||!isfinite(command->delay_seconds)||
       !isfinite(a->committed_time))return false;
    MwStoryEngine trial=a->backend.state.story_engine;
    int changed=mw_story_engine_sabotage(&trial,a->committed_time,command->delay_seconds);
    if(!isfinite(trial.deadline))return false;
    a->backend.state.story_engine=trial;
    a->backend.state.engine.mechanical.rev_modulation_deadline=trial.deadline;
    *receipt=(MwDrivingStoryReceipt){a->committed_time,trial.deadline,changed!=0};return true;
}

bool mw_driving_app_take_impact(MwDrivingApp *a,MwImpactContact *out)
{
    if(!a||!out||a->in_advance||!a->session||a->session->trial_active||a->impact.magnitude<=0)return false;
    *out=a->impact;
    a->impact=(MwImpactContact){0};
    return true;
}

/* A patrol car is a moving obstacle outside the static collision grid. Apply
   an impulse only along the approach normal. Keep suspension, vertical speed
   and wheel state intact and never move the player to unchecked geometry. */
bool mw_driving_app_patrol_contact(MwDrivingApp *a,float dx,float dz,float obstacle_x,
                                   float obstacle_z,bool yielded)
{
    if(!a||!a->session||a->in_advance||a->batch_bound||a->session->trial_active||
       !isfinite(obstacle_x)||!isfinite(obstacle_z))return false;
    float length=hypotf(dx,dz);
    if(!isfinite(length)||length<.001f)return false;
    dx/=length;dz/=length;
    float *v=a->backend.state.body.velocity;
    float approach=(v[2]-obstacle_x)*dx+(v[0]-obstacle_z)*dz;
    if(!isfinite(approach)||approach<=0)return false;
    float impulse=approach*(yielded?.28f:1.04f);
    float x=v[2]-dx*impulse,z=v[0]-dz*impulse;
    if(!isfinite(x)||!isfinite(z))return false;
    const float *forward=a->backend.state.body.orientation+8;
    mw_impact_observe(&a->impact,true,false,approach*approach,impulse,
                      -(forward[2]*dx+forward[0]*dz));
    v[2]=x;v[0]=z;return true;
}

bool mw_driving_app_correct_contact(MwDrivingApp *a,float dx,float dz)
{
    if(!a||!a->session||a->in_advance||a->batch_bound||a->session->trial_active||
       !isfinite(dx)||!isfinite(dz)||dx*dx+dz*dz>144.f)return false;
    a->backend.state.body.position[2]+=dx;
    a->backend.state.body.position[0]+=dz;
    return true;
}
