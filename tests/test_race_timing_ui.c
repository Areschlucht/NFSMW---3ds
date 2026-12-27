#include "mw_ui.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char before[MW_UI_BYTES],after[MW_UI_BYTES];

static void check_change(MwUiModel *m, int top, int bottom)
{
    assert(mw_ui_render(after,sizeof after,m,NULL));
    unsigned changed=0;
    for(int x=0;x<320;x++)for(int y=0;y<240;y++){
        unsigned offset=2*(x*240+239-y);
        if(memcmp(before+offset,after+offset,2)){
            assert(x>=(m->gauge?10:14)&&x<(m->gauge?98:102)&&y>=top&&y<bottom);
            changed++;
        }
    }
    assert(changed);
    memcpy(before,after,sizeof before);
}
int main(void)
{
    MwUiModel m={.mode=MW_UI_DRIVE,.road_status=MW_UI_ROAD_LOADED,
        .race_running=true,.race_elapsed_us=59990000,.race_position=2,.race_field=4};
    assert(mw_ui_render(before,sizeof before,&m,NULL));
    m.speed_mps=30;
    assert(mw_ui_render(before,sizeof before,&m,NULL));
    m.imperial=true;
    assert(mw_ui_render(after,sizeof after,&m,NULL));
    assert(!memcmp(before,after,sizeof before));
    m.race_elapsed_us=60000000;
    check_change(&m,65,90);
    m.race_position=1;
    check_change(&m,91,120);
    m.race_position=0;
    check_change(&m,91,120);
    m.race_running=false;
    assert(mw_ui_render(before,sizeof before,&m,NULL));
    m.race_position=3;m.race_elapsed_us=0;
    assert(mw_ui_render(after,sizeof after,&m,NULL));
    assert(!memcmp(before,after,sizeof before));
    static unsigned char dial[4+4*88*88*4+32*128]="NGD1";
    assert(!mw_ui_gauge_valid(dial,sizeof dial-1));
    assert(mw_ui_gauge_valid(dial,sizeof dial));
    memset(dial+4,255,sizeof dial-4);
    memset(dial+4+88*88*4,160,88*88*4);
    m.gauge=dial;m.max_rpm=6999;m.rpm=1500;m.gear_slot=2;
    assert(mw_ui_render(after,sizeof after,&m,NULL));
    assert(!memcmp(before,after,sizeof before));
    assert(!mw_ui_top_gauge(before,128*128*4-1,&m));
    assert(mw_ui_top_gauge(before,sizeof before,&m));
    for(int i=0;i<5;i++){
        if(i==0)m.max_rpm=7000;
        if(i==1)m.rpm=4000;
        if(i==2)m.gear_slot=3;
        if(i==3)m.speed_mps=50;
        if(i==4)m.imperial=false;
        assert(mw_ui_top_gauge(after,sizeof after,&m));
        assert(memcmp(before,after,128*128*4));
        memcpy(before,after,sizeof before);
    }
    MwPoliceHud police={.units=2};
    unsigned char pack[]={'N','P','H','1',1,0,0,0,1,3,0,0,1,1,255,0,0,255};
    assert(!mw_ui_top_police(before,sizeof before,NULL,0,&police));
    assert(!mw_ui_top_police(before,sizeof before,pack,sizeof pack-1,&police));
    assert(mw_ui_top_police(before,sizeof before,pack,sizeof pack,&police));
    assert(!before[0]);
    police.arrest=1;
    assert(mw_ui_top_police(after,sizeof after,pack,sizeof pack,&police));
    assert(after[0]==255&&after[3]==255);
    police.cooldown=true;
    assert(mw_ui_top_police(after,sizeof after,pack,sizeof pack,&police));
    assert(!after[0]);
    unsigned char pulse[]={'N','P','H','2',1,0,0,0,129,6,0,0,1,1,
        230,230,230,120,230,230,230,255,255,0,0,255,255,255,255,255};
    police=(MwPoliceHud){0};
    assert(mw_ui_top_police(after,sizeof after,pulse,sizeof pulse,&police));
    assert(after[0]==120&&after[3]==230);
    police.arrest=.5f;police.elapsed=100.f/1200;
    assert(mw_ui_top_police(after,sizeof after,pulse,sizeof pulse,&police));
    assert(after[0]==255&&after[3]==255&&after[1]==0);
    police.elapsed=200.f/1200;
    assert(mw_ui_top_police(after,sizeof after,pulse,sizeof pulse,&police));
    assert(after[0]==255&&after[3]==230&&after[1]==230);
    assert(!mw_ui_top_police(after,sizeof after,pulse,20,&police));
    puts("Race time rollover, rank changes, missing rank and free roam passed.");
}
