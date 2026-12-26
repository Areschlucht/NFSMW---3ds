#include "rockport_widescreen.h"
#include <assert.h>
int main(void)
{
    RockportLayoutX bg=rockport_layout_x(0,640,1);
    assert(bg.offset==0 && bg.scale*640==400);
    RockportLayoutX zoom=rockport_layout_x(30,610,1);
    assert(zoom.scale==.5625f && zoom.scale*320+zoom.offset==200);
    RockportLayoutX logo=rockport_layout_x(160,480,1);
    assert(logo.scale==.5f && logo.scale*320+logo.offset==200);
    RockportLayoutX text=rockport_layout_x(0,640,0);
    assert(text.scale==.5f && text.offset==40);
    RockportLayoutX left=rockport_layout_x(0,80,1),right=rockport_layout_x(560,640,1);
    assert(left.offset==5 && right.offset==75);
    assert(rockport_layout_x(-160,0,0).offset<0);
}
