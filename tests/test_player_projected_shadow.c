#include "mw_player_projected_shadow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned renderer_live,draw_calls;
static bool terrain_ready=true,gpu_fail;
static const MwDrivingApp *expected_app;
static const MwWheelWorldTriangle faces[2]={
    {.point0={-100,0,-100},.point1={-100,0,100},.point2={100,0,-100},.surface_key=1,.attributes=4},
    {.point0={100,0,-100},.point1={-100,0,100},.point2={100,0,100},.surface_key=1,.attributes=4}};
bool mw_driving_app_terrain(const MwDrivingApp *app,MwDrivingTerrainView *out)
{assert(app==expected_app);if(!terrain_ready)return false;*out=(MwDrivingTerrainView){faces,2};return true;}
bool mw_projected_shadow_render_open(MwProjectedShadowRender *r,const char *path)
{
    FILE *f=fopen(path,"rb");if(!f)return false;assert(!fclose(f));
    r->vertices=calloc(MW_PROJECTED_SHADOW_MAX_VERTICES,sizeof(NfsVertex));assert(r->vertices);r->ready=true;renderer_live++;return true;
}
void mw_projected_shadow_render_close(MwProjectedShadowRender *r)
{if(r->ready){assert(renderer_live);renderer_live--;free(r->vertices);}memset(r,0,sizeof(*r));}
bool mw_projected_shadow_render_draw(MwProjectedShadowRender *r,const MwOriginalProjectedShadowGeometry *g,const MwAmbientShadowRenderConfig *c)
{
    assert(r->ready&&g->strip_count<=28&&g->vertex_count<=204&&c->car_position_source[0]==0&&c->car_position_source[1]==0&&c->car_position_source[2]==1);
    if(gpu_fail)return false;
    draw_calls++;return true;
}
int main(int argc,char **argv)
{
    assert(argc==2);MwPlayerProjectedShadow p={0};
    assert(!mw_player_projected_shadow_open(&p,"/missing-shadow-fixture")&&!renderer_live&&!p.ready);
    assert(mw_player_projected_shadow_open(&p,argv[1])&&p.ready&&renderer_live==1);
    assert(!mw_player_projected_shadow_open(&p,argv[1])&&renderer_live==1);
    char profile[512],texture[512];assert(snprintf(profile,sizeof(profile),"%s/shadow/projected-shadow.nkp",argv[1])>0);
    assert(snprintf(texture,sizeof(texture),"%s/shadow/shadowramp.t3x",argv[1])>0);
    assert(!remove(profile)&&!remove(texture)); /* draw must use admitted data */
    uint64_t app_storage=0;MwDrivingApp *app=(MwDrivingApp *)&app_storage;expected_app=app;
    MwDrivingAppView view={.ticks=7,.render_matrix_original={1,0,0,0,0,1,0,0,0,0,1,0,0,0,1,1}};
    MwPlayerShadow ambient={.ready=true,.model_ready=true,.ground_admitted=true,.owner_seen=true,.last_app=app,.last_ticks=7,
        .bounds={.source_car_type=68},.midday={.shadow_position={5300,-3550,3000}},
        .state={.world={.y_offset=1.25f},.altitude=1,.plane_source={0,0,1}}};
    MwPlayerProjectedShadowContext context={.lod=1,.part_lod=1,.usage=0};MwAmbientShadowRenderConfig config={0};
    assert(mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config)&&p.visible&&draw_calls==1&&p.last_ticks==7);
    assert(p.geometry[p.current].strip_count>0&&p.geometry[p.current].queries>0);
    unsigned current=p.current;MwOriginalProjectedShadowGeometry saved=p.geometry[current];MwOriginalAmbientShadowState state=ambient.state;
    terrain_ready=false;assert(!mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config));terrain_ready=true;
    assert(p.current==current&&draw_calls==1&&!memcmp(&saved,p.geometry+current,sizeof(saved))&&!memcmp(&state,&ambient.state,sizeof(state)));
    gpu_fail=true;assert(!mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config));gpu_fail=false;
    assert(p.current==current&&draw_calls==1&&!memcmp(&saved,p.geometry+current,sizeof(saved))&&!memcmp(&state,&ambient.state,sizeof(state)));
    view.ticks=8;assert(!mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config)&&draw_calls==1);view.ticks=7;
    context.usage=2;assert(mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config)&&!p.visible&&draw_calls==1);context.usage=0;
    ambient.ground_admitted=false;assert(mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config)&&!p.visible&&draw_calls==1);ambient.ground_admitted=true;
    assert(mw_player_projected_shadow_draw(&p,&ambient,app,&view,&context,&config)&&p.visible&&draw_calls==2);
    mw_player_projected_shadow_close(&p);assert(!p.ready&&!renderer_live);mw_player_projected_shadow_close(&p);
    puts("player projected bridge: shared source terrain/state, no frame I/O, source gates and transactional GPU admission PASS");return 0;
}
