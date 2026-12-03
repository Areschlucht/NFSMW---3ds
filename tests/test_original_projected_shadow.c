#include "mw_original_projected_shadow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {MwOriginalShadowTerrain terrain;unsigned calls,fail;} GroundContext;
static bool query(void *context,MwWheelWorldPosition *state,const float point[3],bool cache,float *height)
{
    GroundContext *g=context;if(++g->calls==g->fail)return false;
    return mw_original_ambient_shadow_collider_ground(&g->terrain,state,point,cache,height);
}
int main(int argc,char **argv)
{
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);unsigned char packet[856];assert(fread(packet,1,sizeof packet,f)==sizeof packet);assert(fgetc(f)==EOF&&!fclose(f));
    MwOriginalProjectedShadowProfile profile,saved;memset(&profile,0x55,sizeof profile);saved=profile;
    for(size_t n=0;n<sizeof packet;n++)assert(!mw_original_projected_shadow_profile_open(&profile,packet,n)&&!memcmp(&profile,&saved,sizeof profile));
    assert(mw_original_projected_shadow_profile_open(&profile,packet,sizeof packet));
    MwOriginalSunProfile sun={.shadow_position={5300,-3550,3000}};
    MwOriginalProjectedShadowInput in={.profile=&profile,.sun=&sun,.position_source={2,3,1},
        .model_source={1,0,0,0,0,1,0,0,0,0,1,0,2,3,1,1},.elevation_scale=.125f,.game_flow=6,
        .source_car_type=68,.usage=0,.lod=1,.source_part_lod=1,.enabled=true,.texture_present=true};
    MwWheelWorldTriangle faces[2]={
        {.point0={-100,0,-100},.point1={-100,0,100},.point2={100,0,-100}},
        {.point0={100,0,-100},.point1={-100,0,100},.point2={100,0,100}}
    };
    GroundContext ground={.terrain={faces,2}};
    MwOriginalAmbientShadowState state={.world={.y_offset=1.25f},.plane_source={0,0,1}},before=state;
    MwOriginalProjectedShadowGeometry out;
    assert(mw_original_projected_shadow_produce(&state,&in,query,&ground,&out));
    assert(out.strip_count>3&&out.vertex_count<204&&out.queries==ground.calls&&out.rgba==0x17808080u);
    for(unsigned i=0;i<out.vertex_count;i++)for(unsigned k=0;k<3;k++)assert(isfinite(out.vertices[i].position_source[k]));
    for(unsigned i=0;i<out.strip_count;i++)assert(out.strips[i].count>=3&&out.strips[i].first+out.strips[i].count<=out.vertex_count);
    MwOriginalProjectedShadowGeometry saved_out=out;state=before;ground.calls=0;ground.fail=3;
    assert(!mw_original_projected_shadow_produce(&state,&in,query,&ground,&out)&&!memcmp(&state,&before,sizeof state)&&!memcmp(&out,&saved_out,sizeof out));
    ground.fail=0;ground.calls=0;in.game_flow=3;
    assert(!mw_original_projected_shadow_eligible(&in));assert(mw_original_projected_shadow_produce(&state,&in,query,&ground,&out)&&!out.strip_count&&!ground.calls);
    in.game_flow=6;in.usage=2;assert(!mw_original_projected_shadow_eligible(&in));in.usage=0;in.source_car_type=4;assert(!mw_original_projected_shadow_eligible(&in));
    in.source_car_type=68;in.lod=3;assert(!mw_original_projected_shadow_eligible(&in));in.lod=1;in.model_source[0]=NAN;
    out=saved_out;assert(!mw_original_projected_shadow_produce(&state,&in,query,&ground,&out)&&!memcmp(&out,&saved_out,sizeof out));
    puts("original projected shadow: private profile, bounded strips, terrain, gate and rollback PASS");return 0;
}
