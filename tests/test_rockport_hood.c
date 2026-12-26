#include "rockport_hood.h"
#include <assert.h>
int main(void)
{
    const float eye[]={2,1,5},up[]={0,1,0};
    for(int fov=40;fov<=90;fov+=10){
        float target[]={2,1,-5};
        rockport_hood_frame(0,true,false,fov,eye,target,up);
        rockport_hood_frame(0xa6ee7a11,false,false,fov,eye,target,up);
        rockport_hood_frame(0xa6ee7a11,true,true,fov,eye,target,up);
        assert(target[1]==1);
        rockport_hood_frame(0xa6ee7a11,true,false,fov,eye,target,up);
        float half=fov*.00872664626f;
        float pitch=atanf((1-target[1])/10);
        assert(fabsf(120*tanf(half-pitch)/tanf(half)-98)<.001f);
    }
}
