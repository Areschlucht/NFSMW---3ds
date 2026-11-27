#include "world_visibility.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    float eye[3]={0},at[3]={0,0,1};WorldFrustum view;
    assert(world_frustum(&view,eye,at,1.570796327f,1,1,100));
    WorldBounds box={.center={0,0,10},.extent={1,1,1}};assert(world_visible(&view,&box));
    box.center[2]=-5;assert(!world_visible(&view,&box));
    box.center[2]=10;box.center[0]=30;assert(!world_visible(&view,&box));
    box.center[0]=11;assert(world_visible(&view,&box));
    box.center[0]=0;box.center[1]=30;assert(!world_visible(&view,&box));
    box.center[1]=0;box.center[2]=102;assert(!world_visible(&view,&box));
    box.center[2]=100;assert(world_visible(&view,&box));
    box=(WorldBounds){.center={0,0,.1f},.extent={.01f,.01f,.01f}};assert(!world_visible(&view,&box));
    box=(WorldBounds){.center={0},.extent={100,100,100}};assert(world_visible(&view,&box));
    /* Every independently projected point inside the frustum must survive. */
    for (int z=1;z<100;z+=3) for (int x=-z;x<=z;x+=3) for (int y=-z;y<=z;y+=5) {
        box=(WorldBounds){.center={(float)x,(float)y,(float)z}};assert(world_visible(&view,&box));
    }
    at[0]=1;at[2]=0;assert(world_frustum(&view,eye,at,1,1,1,100));
    box=(WorldBounds){.center={10,0,0}};assert(world_visible(&view,&box));box.center[0]=-10;assert(!world_visible(&view,&box));
    assert(!world_frustum(&view,eye,eye,1,1,1,100));assert(!world_frustum(&view,eye,at,NAN,1,1,100));
    assert(world_visible(NULL,&box));box.extent[0]=NAN;assert(world_visible(&view,&box));
    /* A 90-degree bank exchanges horizontal/vertical screen coverage. */
    at[0]=0;at[2]=1;float banked_up[3]={1,0,0};
    assert(world_frustum_up(&view,eye,at,banked_up,1.570796327f,2,1,100));
    box=(WorldBounds){.center={15,0,10}};assert(!world_visible(&view,&box));
    box=(WorldBounds){.center={0,15,10}};assert(world_visible(&view,&box));
    float roll=.37f;banked_up[0]=sinf(roll);banked_up[1]=cosf(roll);
    assert(world_frustum_up(&view,eye,at,banked_up,1.570796327f,2,1,100));
    for(int x=-15;x<=15;x+=3)for(int y=-8;y<=8;y+=2){
        box=(WorldBounds){.center={-cosf(roll)*x+sinf(roll)*y,sinf(roll)*x+cosf(roll)*y,10}};
        assert(world_visible(&view,&box));
    }
    /* Straight-down cinematic view has a valid screen-up axis. */
    float down[3]={0,-1,0},screen_up[3]={0,0,1};
    assert(world_frustum_up(&view,eye,down,screen_up,1,1,1,100));
    box=(WorldBounds){.center={0,-10,0}};assert(world_visible(&view,&box));
    box.center[1]=10;assert(!world_visible(&view,&box));
    WorldFrustum saved=view;float invalid_up[3]={0};
    assert(!world_frustum_up(&view,eye,down,invalid_up,1,1,1,100)&&!memcmp(&view,&saved,sizeof(view)));
    puts("Visibility checks passed: six planes, crossing/tangent boxes, rotated camera, projected points and invalid input.");return 0;
}
