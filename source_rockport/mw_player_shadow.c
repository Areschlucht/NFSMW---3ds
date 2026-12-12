#include "mw_player_shadow.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char *read_packet(const char *path,size_t maximum,size_t *size)
{
    FILE *f=fopen(path,"rb");if(!f)return NULL;
    unsigned char *data=NULL;long end=0;
    if(!fseek(f,0,SEEK_END)&&(end=ftell(f))>0&&(unsigned long)end<=maximum&&!fseek(f,0,SEEK_SET)){
        data=malloc((size_t)end);
        if(data&&fread(data,1,(size_t)end,f)!=(size_t)end){free(data);data=NULL;}
    }
    if(fclose(f)&&data){free(data);data=NULL;}
    if(data)*size=(size_t)end;
    return data;
}
static bool path_join(const char *root,const char *suffix,char out[384])
{
    size_t n=strlen(root);int written=snprintf(out,384,"%s%s%s",root,n&&root[n-1]=='/'?"":"/",suffix);
    return written>=0&&written<384;
}
void mw_player_shadow_reset(MwPlayerShadow *p)
{
    if(!p)return;
    p->state=(MwOriginalAmbientShadowState){.world={.y_offset=.02500000037252903f}};
    memset(&p->geometry,0,sizeof(p->geometry));p->last_app=NULL;p->last_ticks=0;p->owner_seen=false;p->ground_admitted=false;
    memset(&p->frontend_geometry,0,sizeof(p->frontend_geometry));
}
void mw_player_shadow_close(MwPlayerShadow *p)
{
    if(!p)return;
    mw_ambient_shadow_render_close(&p->renderer);free(p->sun_bytes);free(p->bounds_bytes);memset(p,0,sizeof(*p));
}
bool mw_player_shadow_open(MwPlayerShadow *out,const char *root)
{
    if(!out||!root||!root[0]||strlen(root)>=sizeof(out->root)||out->ready||out->sun_bytes||out->bounds_bytes||out->renderer.ready)return false;
    MwPlayerShadow p={0};memcpy(p.root,root,strlen(root)+1);char path[384];size_t bytes=0;
    if(!path_join(root,"sun.nsu",path))return false;
    p.sun_bytes=read_packet(path,96+64*64,&bytes);
    if(!p.sun_bytes||!mw_original_sun_open(&p.sun,p.sun_bytes,bytes)||!mw_original_sun_find(&p.sun,0x6bf26c37u,&p.midday))goto failure;
    if(!path_join(root,"shadow/carshadow.t3x",path)||!mw_ambient_shadow_render_open(&p.renderer,path))goto failure;
    p.ready=true;mw_player_shadow_reset(&p);*out=p;return true;
failure:mw_player_shadow_close(&p);return false;
}
bool mw_player_shadow_model(MwPlayerShadow *p,const char *model,uint32_t scene_crc)
{
    if(!p||!p->ready||!model)return false;
    p->model_ready=false;mw_player_shadow_reset(p);
    static const char *names[]={"BMWM3GTRE46","COBALTSS","GTI","IS300","PUNTO"};
    bool known=false;for(unsigned i=0;i<5;i++)if(!strcmp(model,names[i]))known=true;
    if(!known)return false;
    char suffix[64],path[384];int n=snprintf(suffix,sizeof(suffix),"shadow-bounds/%s.nhb",model);
    if(n<0||(size_t)n>=sizeof(suffix)||!path_join(p->root,suffix,path))return false;
    size_t bytes=0;unsigned char *data=read_packet(path,128+128*160,&bytes);MwHeaderBounds bounds;
    if(!data||!mw_header_bounds_open(&bounds,data,bytes,scene_crc)){free(data);return false;}
    free(p->bounds_bytes);p->bounds_bytes=data;p->bounds=bounds;
    memcpy(p->model_id,model,strlen(model)+1);p->model_ready=true;return true;
}
typedef struct {MwOriginalShadowTerrain terrain;unsigned calls;bool first_hit;} Ground;
static bool ground(void *context,MwWheelWorldPosition *state,const float point[3],bool cache,float *height)
{
    Ground *g=context;
    if(!mw_original_ambient_shadow_collider_ground(&g->terrain,state,point,cache,height))return false;
    if(!g->calls)g->first_hit=!!(state->flags&0x80000000u);
    g->calls++;return true;
}
bool mw_player_shadow_draw(MwPlayerShadow *p,MwDrivingApp *app,const MwDrivingAppView *view,const MwAmbientShadowRenderConfig *config)
{
    if(!p||!p->ready||!app||!view||!config)return false;
    if(!p->model_ready)return true;
    MwDrivingTerrainView terrain;
    if(!mw_driving_app_terrain(app,&terrain))return false;
    bool reset=!p->owner_seen||p->last_app!=app||view->ticks<p->last_ticks;
    MwOriginalAmbientShadowState state=reset?(MwOriginalAmbientShadowState){.world={.y_offset=.02500000037252903f}}:p->state;
    bool admitted=reset?false:p->ground_admitted;
    MwOriginalAmbientShadowInput in={.sun=&p->midday,.game_flow=6,.source_car_type=p->bounds.source_car_type,
        .type4_scale=.4300000071525574f,.collider_present=true,.texture_present=p->renderer.ready};
    memcpy(in.position_source,view->render_matrix_original+12,12);
    memcpy(in.bounds_min,p->bounds.minimum_source,12);memcpy(in.bounds_max,p->bounds.maximum_source,12);
    float incoming[16],scale[16];memcpy(incoming,view->render_matrix_original,sizeof(incoming));
    incoming[12]=incoming[13]=incoming[14]=0;
    if(!mw_original_ambient_shadow_default_scale(scale)||!mw_original_ambient_shadow_bind_matrices(&in,incoming,scale))return false;
    Ground query={.terrain={terrain.triangles,terrain.count}};MwOriginalAmbientShadowGeometry geometry;
    if(!mw_original_ambient_shadow_produce(&state,&in,ground,&query,&geometry)||(!admitted&&!query.first_hit))return false;
    MwAmbientShadowRenderConfig draw_config=*config;memcpy(draw_config.car_position_source,in.position_source,12);
    if(!mw_ambient_shadow_render_draw(&p->renderer,&geometry,&draw_config))return false;
    p->state=state;p->geometry=geometry;p->last_app=app;p->last_ticks=view->ticks;p->owner_seen=true;p->ground_admitted=true;return true;
}
bool mw_player_shadow_draw_frontend(MwPlayerShadow *p,const float render[16],const MwAmbientShadowRenderConfig *config)
{
    if(!p||!p->ready||!render||!config)return false;
    if(!p->model_ready)return true;
    MwOriginalAmbientShadowInput in={.sun=&p->midday,.game_flow=3,.source_car_type=p->bounds.source_car_type,
        .type4_scale=.4300000071525574f,.texture_present=p->renderer.ready};
    memcpy(in.position_source,render+12,12);
    memcpy(in.bounds_min,p->bounds.minimum_source,12);memcpy(in.bounds_max,p->bounds.maximum_source,12);
    float incoming[16],scale[16];memcpy(incoming,render,sizeof(incoming));
    incoming[12]=incoming[13]=incoming[14]=0;
    if(!mw_original_ambient_shadow_default_scale(scale)||!mw_original_ambient_shadow_bind_matrices(&in,incoming,scale))return false;
    MwOriginalAmbientShadowState state={0};MwOriginalAmbientShadowGeometry geometry;
    MwAmbientShadowRenderConfig draw_config=*config;memcpy(draw_config.car_position_source,in.position_source,12);
    if(!mw_original_ambient_shadow_produce(&state,&in,NULL,NULL,&geometry)||
       !mw_ambient_shadow_render_draw(&p->renderer,&geometry,&draw_config))return false;
    p->frontend_geometry=geometry;return true;
}
