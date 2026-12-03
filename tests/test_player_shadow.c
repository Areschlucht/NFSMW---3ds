#define main mw_shadow_render_fixture_main
#include "test_ambient_shadow_render.c"
#undef main
#include "mw_player_shadow.h"
static MwDrivingApp *expected_app;
static bool terrain_ready=true;
static MwWheelWorldTriangle player_faces[2]={
    {.point0={-100,0,-100},.point1={-100,0,100},.point2={100,0,-100},.surface_key=1,.attributes=4},
    {.point0={100,0,-100},.point1={-100,0,100},.point2={100,0,100},.surface_key=1,.attributes=4}};
static size_t terrain_count=2;
bool mw_driving_app_terrain(const MwDrivingApp *app,MwDrivingTerrainView *out)
{assert(app==expected_app);if(!terrain_ready)return false;*out=(MwDrivingTerrainView){player_faces,terrain_count};return true;}
static uint32_t file_scene_crc(const char *root,const char *model)
{
    char name[384];assert(snprintf(name,sizeof(name),"%s/shadow-bounds/%s.nhb",root,model)>0);
    FILE *f=fopen(name,"rb");unsigned char raw[20];assert(f&&fread(raw,1,20,f)==20&&!fclose(f));
    return (uint32_t)raw[16]|(uint32_t)raw[17]<<8|(uint32_t)raw[18]<<16|(uint32_t)raw[19]<<24;
}
static void rename_fixture(const char *root,const char *name,bool hide)
{
    char plain[384],hidden[400];assert(snprintf(plain,sizeof(plain),"%s/%s",root,name)>0);
    assert(snprintf(hidden,sizeof(hidden),"%s.hidden",plain)>0);
    assert(!rename(hide?plain:hidden,hide?hidden:plain));
}
int main(int argc,char **argv)
{
    assert(argc==2);const char *root=argv[1];MwPlayerShadow owner={0};
    assert(!mw_player_shadow_open(&owner,"/nonexistent/mw-shadow-fixture")&&!owner.ready&&!owner.sun_bytes);
    assert(mw_player_shadow_open(&owner,root)&&owner.ready&&owner.midday.key==0x6bf26c37u);
    assert(allocated==1&&texture_live==1&&!owner.model_ready);
    uint32_t cobalt_crc=file_scene_crc(root,"COBALTSS");
    assert(mw_player_shadow_model(&owner,"COBALTSS",cobalt_crc)&&owner.model_ready&&owner.bounds.source_car_type==68);
    uint64_t app_storage=0;MwDrivingApp *app=(MwDrivingApp *)&app_storage;expected_app=app;
    MwDrivingAppView view={.ticks=1};const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    memcpy(view.render_matrix_original,identity,sizeof(identity));view.render_matrix_original[14]=1;
    shaderProgram_s program={0};C3D_AttrInfo attributes={0};C3D_Mtx matrix;memcpy(matrix.m,identity,sizeof(identity));
    MwAmbientShadowRenderConfig config={.program=&program,.attributes=&attributes,.projection_location=1,.model_location=2,
        .lighting_location=3,.projection=&matrix,.view=&matrix,.world_scale=.5f};
    rename_fixture(root,"sun.nsu",true);rename_fixture(root,"shadow/carshadow.t3x",true);rename_fixture(root,"shadow-bounds/COBALTSS.nhb",true);
    assert(mw_player_shadow_draw(&owner,app,&view,&config)&&owner.ground_admitted&&owner.owner_seen);
    assert(draws==3&&owner.geometry.queries==18&&owner.geometry.strip_mask==7&&owner.last_ticks==1);
    assert(owner.state.cached_height==0&&owner.state.altitude==1&&(uint16_t)owner.state.world.flags==18);
    rename_fixture(root,"sun.nsu",false);rename_fixture(root,"shadow/carshadow.t3x",false);rename_fixture(root,"shadow-bounds/COBALTSS.nhb",false);
    MwOriginalAmbientShadowState saved_state=owner.state;MwOriginalAmbientShadowGeometry saved_geometry=owner.geometry;
    terrain_ready=false;draws=flushes=0;view.ticks=2;
    assert(!mw_player_shadow_draw(&owner,app,&view,&config)&&!draws&&!flushes&&owner.last_ticks==1);
    assert(!memcmp(&owner.state,&saved_state,sizeof(saved_state))&&!memcmp(&owner.geometry,&saved_geometry,sizeof(saved_geometry)));
    terrain_ready=true;config.lighting_location=-1;
    assert(!mw_player_shadow_draw(&owner,app,&view,&config)&&!draws&&!flushes&&owner.last_ticks==1);
    assert(!memcmp(&owner.state,&saved_state,sizeof(saved_state))&&!memcmp(&owner.geometry,&saved_geometry,sizeof(saved_geometry)));
    config.lighting_location=3;
    assert(mw_player_shadow_draw(&owner,app,&view,&config)&&draws==3&&(uint16_t)owner.state.world.flags==36);
    draws=flushes=0;view.ticks=0;
    assert(mw_player_shadow_draw(&owner,app,&view,&config)&&draws==3&&(uint16_t)owner.state.world.flags==18&&owner.last_ticks==0);
    mw_player_shadow_reset(&owner);assert(!owner.ground_admitted&&owner.state.world.y_offset==.025f);
    terrain_count=0;draws=flushes=0;
    assert(!mw_player_shadow_draw(&owner,app,&view,&config)&&!draws&&!flushes&&!owner.ground_admitted&&!owner.owner_seen);
    assert(owner.state.world.flags==0&&owner.state.world.y_offset==.025f);
    terrain_count=2;
    assert(mw_player_shadow_draw(&owner,app,&view,&config)&&draws==3&&owner.ground_admitted);
    assert(!mw_player_shadow_model(&owner,"GTI",file_scene_crc(root,"GTI")^1)&&!owner.model_ready);
    draws=flushes=0;assert(mw_player_shadow_draw(&owner,app,&view,&config)&&!draws&&!flushes);
    assert(!mw_player_shadow_model(&owner,"UNSUPPORTED",1)&&!owner.model_ready);
    const char *models[]={"BMWM3GTRE46","COBALTSS","GTI","IS300","PUNTO"};
    const uint32_t ids[]={41,68,62,47,74};
    for(unsigned i=0;i<5;i++){
        assert(mw_player_shadow_model(&owner,models[i],file_scene_crc(root,models[i]))&&owner.model_ready&&owner.bounds.source_car_type==ids[i]);
        terrain_ready=false;draws=flushes=0;
        assert(mw_player_shadow_draw_frontend(&owner,view.render_matrix_original,&config)&&draws==3);
        assert(owner.frontend_geometry.strip_mask==7&&owner.frontend_geometry.queries==0&&owner.frontend_geometry.rgba==0x6e808080u);
        for(unsigned v=0;v<16;v++)assert(owner.frontend_geometry.positions_source[v][2]==0);
        assert(!owner.owner_seen&&!owner.ground_admitted&&owner.state.world.y_offset==.025f);
    }
    mw_player_shadow_close(&owner);assert(!owner.ready&&!owner.sun_bytes&&!owner.bounds_bytes&&!allocated&&!texture_live);
    puts("player shadow bridge: actual source files, first-ground admission, reset and transactional publication PASS");return 0;
}
