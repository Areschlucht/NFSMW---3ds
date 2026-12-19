#include "road_map.h"
#include "mw_ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static unsigned char *read_bytes(const char *file,size_t *n)
{
    FILE *f=fopen(file,"rb");assert(f&&fseek(f,0,SEEK_END)==0);
    long size=ftell(f);assert(size>0);rewind(f);
    unsigned char *p=malloc(size);assert(p&&fread(p,1,size,f)==(size_t)size);
    fclose(f);*n=size;return p;
}
int main(int argc,char **argv)
{
    assert(argc==5);
    size_t n;unsigned char *pack=read_bytes(argv[1],&n);LiveMap m={0};
    assert(!live_map_open(&m,pack,n-1));
    pack[n-1]^=1;assert(!live_map_open(&m,pack,n));pack[n-1]^=1;
    assert(live_map_open(&m,pack,n));
    unsigned char *p=read_bytes(argv[2],&n);RoadWorld road;
    assert(road_decode(p,n,&road));free(p);
    p=read_bytes(argv[3],&n);MwUiAssets *assets=mw_ui_assets_decode(p,n);assert(assets);free(p);
    DriveState car={.x=road.spawn[0],.z=road.spawn[2],.heading=road.heading};
    unsigned char rgb[152*128*3],fb[MW_UI_BYTES];LiveMapView view;
    assert(!live_map_render(&m,&road,&car,1,&view,rgb,sizeof(rgb)-1));
    for(int h=0;h<16;h++){
        DriveState actor=car;actor.heading=h*.392699082f;
        assert(live_map_render(&m,&road,&actor,1,&view,rgb,sizeof(rgb)));
        float x,y;
        assert(live_map_point(&view,view.x+100*sinf(actor.heading),view.y-100*cosf(actor.heading),&x,&y)==255);
        assert(fabsf(x-76)<.01f&&y<49&&y>48);
        actor.z+=200;actor.heading+=1;
        live_map_actor(&m,&view,&road,&actor,car.heading,LIVE_RIVAL,rgb,sizeof(rgb));
        actor.z+=260;
        live_map_actor(&m,&view,&road,&actor,car.heading,LIVE_POLICE,rgb,sizeof(rgb));
    }
    for(unsigned zoom=1;zoom<=4;zoom*=4){
        assert(live_map_render(&m,&road,&car,zoom,&view,rgb,sizeof(rgb)));
        float x,y;
        assert(live_map_point(&view,view.x,view.y,&x,&y)&&x==76&&y==64);
        LiveMapView axis={0,0,1,0};
        unsigned opacity=live_map_point(&axis,160,0,&x,&y);
        assert(opacity>0&&opacity<255&&x>137&&x<138&&y==64);
        assert(!live_map_point(&view,view.x+30000,view.y,&x,&y));
        live_map_actor(&m,&view,&road,&car,car.heading,LIVE_PLAYER,rgb,sizeof(rgb));
        assert(rgb[(64*152+76)*3]>128);
        MwUiModel model={.mode=MW_UI_DRIVE,.assets=assets,.map_mask=m.mask,.heat_icon=m.flame,.heat=1,.streamed_map=true};
        assert(mw_ui_render(fb,sizeof(fb),&model,rgb));
        /* Black inner rim and a brighter sector, away from a seam. */
        unsigned inner=2*((211+43)*240+239-(100+43));
        unsigned outer=2*((211+46)*240+239-(100+46));
        assert(fb[inner+1]<16&&fb[outer+1]>fb[inner+1]);
        if(m.flame){
            unsigned char pursuit[MW_UI_BYTES];
            model.heat=2.5f;
            assert(mw_ui_render(pursuit,sizeof(pursuit),&model,rgb));
            unsigned rim_changes=0,label_changes=0;
            for(int i=0;i<320;i++)for(int j=0;j<240;j++){
                unsigned k=2*(i*240+239-j);
                if(!memcmp(fb+k,pursuit+k,2))continue;
                int dx=i-211,dy=j-100;
                assert(dx*dx+dy*dy>60*60);
                if(j<45&&i<175)label_changes++;else rim_changes++;
            }
            assert(rim_changes>100&&label_changes>0);
        }
        char name[256];snprintf(name,sizeof(name),"%s%u.ppm",argv[4],zoom);
        FILE *f=fopen(name,"wb");assert(f);fprintf(f,"P6\n320 240\n255\n");
        for(unsigned j=0;j<240;j++)for(unsigned i=0;i<320;i++){
            unsigned k=2*(i*240+239-j),v=fb[k]+256*fb[k+1];
            fputc((v>>11)*255/31,f);fputc(((v>>5)&63)*255/63,f);fputc((v&31)*255/31,f);
        }
        fclose(f);
    }
    mw_ui_assets_free(assets);road_free(&road);free(pack);
}
