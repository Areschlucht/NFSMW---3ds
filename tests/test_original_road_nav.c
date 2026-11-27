#include "mw_original_road_nav.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc==2){
        FILE *file=fopen(argv[1],"rb");assert(file&&fseek(file,0,SEEK_END)==0);long length=ftell(file);assert(length>0&&length<16000000&&fseek(file,0,SEEK_SET)==0);
        unsigned char *data=malloc((size_t)length);assert(data&&fread(data,1,(size_t)length,file)==(size_t)length);fclose(file);
        MwOriginalRoadNetwork network={0};assert(mw_original_road_network_open(&network,data,(size_t)length));
        assert(network.node_count==4385&&network.segment_count==6538&&network.profile_count==710&&network.road_count==1308);
        MwOriginalRoadNetwork saved=network;data[length-1]^=1;
        assert(!mw_original_road_network_open(&network,data,(size_t)length)&&!memcmp(&network,&saved,sizeof(network)));
        free(data);
    }
    MwOriginalRoadNav nav={0};nav.route.valid=true;nav.geometry.cookie_trail=true;
    MwOriginalRoadCookies trail={.cursor=-1,.present=true};
    for(unsigned i=0;i<40;i++){
        nav.geometry.position[0][2]=nav.geometry.position[1][2]=nav.geometry.position[2][2]=(float)i*4;
        nav.geometry.position[1][0]=-4;nav.geometry.position[2][0]=4;
        trail.navigation_index=trail.count;
        assert(mw_original_road_cookie_update(&nav,&trail,3));
    }
    assert(trail.count==32&&trail.cursor==7&&trail.navigation_index==31);
    assert(trail.current.centre[2]==0&&trail.records[trail.cursor].centre[2]==156);
    assert(trail.records[trail.cursor].forward[0]==0&&trail.records[trail.cursor].forward[1]==1);
    MwOriginalRoadCookie retained=trail.current;
    nav.geometry.position[0][2]=nav.geometry.position[1][2]=nav.geometry.position[2][2]=-100;
    assert(mw_original_road_cookie_update(&nav,&trail,3));
    assert(trail.count==1&&trail.cursor==0&&trail.navigation_index==0);
    assert(!memcmp(&retained,&trail.current,sizeof(retained)));
    MwOriginalRoadCookies before=trail;
    nav.geometry.position[0][0]=NAN;
    assert(!mw_original_road_cookie_update(&nav,&trail,3)&&!memcmp(&before,&trail,sizeof(trail)));
    nav.route.valid=false;
    assert(mw_original_road_cookie_update(&nav,&trail,3)&&!memcmp(&before,&trail,sizeof(trail)));
    nav.route.valid=true;nav.geometry.position[0][0]=0;
    MwOriginalRoadNav old=nav;MwOriginalRoadRouteWorld world={.random_seed=123},old_world=world;
    MwOriginalRoadNetwork missing={0};float direction[3]={0,0,1};
    assert(!mw_original_road_advance(&missing,&nav,&trail,&world,100,direction,0));
    assert(!memcmp(&old,&nav,sizeof(nav))&&!memcmp(&before,&trail,sizeof(trail))&&!memcmp(&old_world,&world,sizeof(world)));
    return 0;
}
