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
            assert(x>=14&&x<102&&y>=top&&y<bottom);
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
    check_change(&m,56,106);
    m.race_elapsed_us=60000000;
    check_change(&m,106,125);
    m.race_position=1;
    check_change(&m,125,151);
    m.race_position=0;
    check_change(&m,125,151);
    m.race_running=false;
    assert(mw_ui_render(before,sizeof before,&m,NULL));
    m.race_position=3;m.race_elapsed_us=0;
    assert(mw_ui_render(after,sizeof after,&m,NULL));
    assert(!memcmp(before,after,sizeof before));
    puts("Race time rollover, rank changes, missing rank and free roam passed.");
}
