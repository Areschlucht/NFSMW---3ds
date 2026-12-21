/* Real-source renderer/collision/controller bridge. Requires private converted
   scene, WST metadata, NWC collision and NRD spawn assets, in that order. */
#include "streamed_world.h"
#include "streamed_drive.h"
#include "chase_camera.h"
#include "streamed_world_pack.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static WorldCollisionRuntime collision;
static unsigned char collision_arena[1024*1024];
static void *read_file(const char *name,size_t *bytes)
{
    FILE *f=fopen(name,"rb");assert(f);assert(!fseek(f,0,SEEK_END));
    long n=ftell(f);assert(n>0&&n<8*1024*1024);rewind(f);
    void *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*bytes=(size_t)n;return p;
}
/* A scripted camera sweep, independent of the test controller's wall
   contacts. Use the handheld view distance and two metres per sample,
   equivalent to 216 km/h at 30 Hz. No timing claims from the host mock. */
static void sweep(StreamedWorld *world)
{
    StreamedWorldView view = {
        .aspect=400.f/240, .near_world=.15f, .far_world=205, .up_viewer={0,1,0},
        .forward_viewer={0,0,1}, .vertical_fov_radians=1, .original_fov_turn=0x3000,
        .handheld_lod=true
    };
    unsigned changes=0, previous=0;
    for (unsigned frame=0; frame<=240; ++frame) {
        float x=360, y=2410-2*(float)(frame<=120 ? frame : 240-frame);
        view.camera_viewer[0]=x;
        view.camera_viewer[1]=180;
        view.camera_viewer[2]=-y;
        StreamedWorldResult result=streamed_world_prepare(world,x,y,&view);
        StreamedWorldStats stats;
        streamed_world_stats(world,&stats);
        if (result) fprintf(stderr,"sweep %u (%g,%g) load %d %s\n",frame,x,y,result,stats.detail);
        assert(result==STREAMED_WORLD_OK);
        if (frame && previous!=stats.region) ++changes;
        previous=stats.region;
        uint16_t ids[147];size_t count;
        assert(streamed_world_sections(world,ids,147,&count)==STREAMED_WORLD_OK && count);
        assert(!world_collision_runtime_activate(&collision,ids,count,NULL));
        shaderProgram_s shader={0};C3D_Mtx projection;Mtx_Identity(&projection);
        streamed_world_draw(world,&shader,0,1,&projection);
    }
    fprintf(stderr,"Handheld sweep: 241 views, %u region changes\n",changes);
    assert(changes>=2);
}

int main(int argc,char **argv)
{
    assert(argc==5||argc==6);size_t bytes;void *raw=read_file(argv[4],&bytes);RoadWorld road;
    assert(road_decode(raw,bytes,&road));free(raw);
    assert(!world_collision_runtime_open(&collision,argv[3],collision_arena,sizeof(collision_arena)));
    StreamedWorldConfig config={.asset_root=argv[1],.metadata_path=argv[2],
        .normal_bytes=12*1024*1024,.linear_bytes=20*1024*1024,.scratch_bytes=4*1024*1024,
        .cache_entries=2048,.object_capacity=4096,.run_capacity=32768,.render_scale=road.scale,
        .lod_mode=STREAMED_WORLD_SOURCE_LOD_COMPONENTS,.alpha_reference=40,
        .boot_global_provider_bank=true,.original_missing_texture_hash=0x66994f4a};
    MwScenePack pack={0};
    if(argc==6){assert(mw_scene_pack_open(&pack,argv[1],2*1024*1024)==MW_SCENE_PACK_OK);config.read_asset=streamed_world_pack_read;config.read_context=&pack;config.asset_root=NULL;}
    StreamedWorld *world=NULL;assert(streamed_world_create(&config,&world)==STREAMED_WORLD_OK);
    DriveState car;drive_reset(&car,road.spawn[0],road.spawn[2],road.heading);
    float height=road.spawn[1];ChaseCamera camera;assert(chase_reset(&camera,&car,height));
    StreamedDriveSurface surface={&collision,&road};float distance=0;unsigned blocked=0,max_runs=0,max_tris=0;
    for(unsigned frame=0;frame<600;frame++) {
        StreamedWorldView view={.aspect=400.f/240,.near_world=.15f,.far_world=700,.up_viewer={0,1,0},
            .vertical_fov_radians=camera.fov*.01745329252f,.original_fov_turn=(uint16_t)lroundf(camera.fov*(65536.f/360))};
        float length=0;
        for(unsigned a=0;a<3;a++){view.camera_viewer[a]=(double)camera.eye[a]+road.origin[a];view.forward_viewer[a]=camera.target[a]-camera.eye[a];length+=view.forward_viewer[a]*view.forward_viewer[a];}
        length=sqrtf(length);for(unsigned a=0;a<3;a++)view.forward_viewer[a]/=length;
        StreamedWorldResult result=streamed_world_prepare(world,car.x+road.origin[0],-(car.z+road.origin[2]),&view);
        StreamedWorldStats stats;streamed_world_stats(world,&stats);
        if(result)fprintf(stderr,"frame%u load%d %s\n",frame,result,stats.detail);
        assert(result==STREAMED_WORLD_OK);
        uint16_t ids[147];size_t count;
        assert(streamed_world_sections(world,ids,147,&count)==STREAMED_WORLD_OK);
        assert(!world_collision_runtime_activate(&collision,ids,count,NULL));
        shaderProgram_s program={0};C3D_Mtx projection;Mtx_Identity(&projection);
        streamed_world_draw(world,&program,0,1,&projection);
        if(stats.draw_runs>max_runs)max_runs=stats.draw_runs;
        if(stats.triangles>max_tris)max_tris=stats.triangles;
        float x=car.x,z=car.z;
        int step=streamed_drive_step(&surface,&car,&height,(DriveInput){.throttle=1,.steering=frame>350?.15f:0,.handbrake=frame>350&&frame<390},1.f/60);
        assert(step>=0);blocked+=step==0;distance+=hypotf(car.x-x,car.z-z);
        assert(isfinite(height)&&isfinite(car.speed));assert(chase_step(&camera,&car,height,1.f/60));
    }
    assert(distance>10);
    printf("600 integrated frames: %.2fm travelled, %u blocked frames, max%u runs/%u triangles\n",(double)distance,blocked,max_runs,max_tris);
    sweep(world);
    streamed_world_destroy(world);assert(mock_linear_used==0);
    world_collision_runtime_close(&collision);mw_scene_pack_close(&pack);road_free(&road);return 0;
}
