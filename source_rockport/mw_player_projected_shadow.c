#include "mw_player_projected_shadow.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void mw_player_projected_shadow_close(MwPlayerProjectedShadow *p)
{if(p){mw_projected_shadow_render_close(&p->renderer);memset(p,0,sizeof(*p));}}
bool mw_player_projected_shadow_open(MwPlayerProjectedShadow *out,const char *root)
{
    if(!out||!root||!root[0]||out->ready||out->renderer.ready||out->renderer.vertices||out->renderer.indices||out->renderer.texture_ready)return false;
    MwPlayerProjectedShadow *p=calloc(1,sizeof(*p));if(!p)return false;
    char path[384];size_t n=strlen(root);const char *slash=n&&root[n-1]=='/'?"":"/";
    int written=snprintf(path,sizeof(path),"%s%sshadow/projected-shadow.nkp",root,slash);
    bool ok=written>=0&&(size_t)written<sizeof(path);FILE *f=ok?fopen(path,"rb"):NULL;
    unsigned char bytes[857];size_t count=f?fread(bytes,1,sizeof(bytes),f):0;
    if(f&&ferror(f))count=0;
    if(f&&fclose(f))count=0;
    ok=ok&&count>0&&mw_original_projected_shadow_profile_open(&p->profile,bytes,count);
    if(ok){written=snprintf(path,sizeof(path),"%s%sshadow/shadowramp.t3x",root,slash);ok=written>=0&&(size_t)written<sizeof(path)&&mw_projected_shadow_render_open(&p->renderer,path);}
    if(ok){p->ready=true;*out=*p;free(p);return true;}
    mw_player_projected_shadow_close(p);free(p);return false;
}
static bool ground(void *context,MwWheelWorldPosition *position,const float point[3],bool cache,float *height)
{return mw_original_ambient_shadow_collider_ground(context,position,point,cache,height);}
bool mw_player_projected_shadow_draw(MwPlayerProjectedShadow *p,MwPlayerShadow *ambient,MwDrivingApp *app,
    const MwDrivingAppView *view,const MwPlayerProjectedShadowContext *context,const MwAmbientShadowRenderConfig *config)
{
    if(!p||!p->ready||!ambient||!app||!view||!context||!config)return false;
    if(!ambient->model_ready||!ambient->ground_admitted){p->visible=false;return true;}
    if(!ambient->owner_seen||ambient->last_app!=app||ambient->last_ticks!=view->ticks)return false;
    MwOriginalProjectedShadowInput in={.profile=&p->profile,.sun=&ambient->midday,.game_flow=6,
        .source_car_type=ambient->bounds.source_car_type,.usage=context->usage,.lod=context->lod,
        .source_part_lod=context->part_lod,.enabled=true,.texture_present=p->renderer.ready};
    float altitude=ambient->state.altitude;
    if(altitude>0&&altitude<8)in.elevation_scale=altitude*.125f;
    else if(altitude>=8)in.elevation_scale=1;
    if(!mw_original_projected_shadow_eligible(&in)){p->visible=false;return true;}
    memcpy(in.position_source,view->render_matrix_original+12,12);
    MwOriginalAmbientShadowInput binding={0};memcpy(binding.position_source,in.position_source,12);
    float incoming[16],scale[16];memcpy(incoming,view->render_matrix_original,sizeof(incoming));incoming[12]=incoming[13]=incoming[14]=0;
    if(!mw_original_ambient_shadow_default_scale(scale)||!mw_original_ambient_shadow_bind_matrices(&binding,incoming,scale))return false;
    memcpy(in.model_source,binding.model_source,sizeof(in.model_source));
    MwDrivingTerrainView terrain;
    if(!mw_driving_app_terrain(app,&terrain))return false;
    MwOriginalShadowTerrain query={terrain.triangles,terrain.count};
    unsigned candidate=p->current^1u;MwOriginalAmbientShadowState state=ambient->state;
    if(!mw_original_projected_shadow_produce(&state,&in,ground,&query,p->geometry+candidate))return false;
    MwAmbientShadowRenderConfig draw_config=*config;memcpy(draw_config.car_position_source,in.position_source,12);
    if(!mw_projected_shadow_render_draw(&p->renderer,p->geometry+candidate,&draw_config))return false;
    p->current=candidate;p->last_ticks=view->ticks;p->visible=p->geometry[candidate].strip_count!=0;ambient->state=state;return true;
}
