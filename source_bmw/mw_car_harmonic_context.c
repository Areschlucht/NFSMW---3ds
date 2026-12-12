#include "mw_car_harmonic_context.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float transform(const float *m,const float *v,unsigned axis)
{return fmaf(m[12+axis],v[3],fmaf(m[8+axis],v[2],fmaf(m[4+axis],v[1],m[axis]*v[0])));}
static float length4(const float *v)
{return mw_gekko_sqrt_newton2(fmaf(v[3],v[3],fmaf(v[2],v[2],fmaf(v[0],v[0],v[1]*v[1]))));}
bool mw_car_harmonic_local_context(MwCarHarmonicContext *out,
    const MwCarHarmonicContext *world,const float model[16],const float camera[3],bool frontend)
{
 if(!out||!world||!model||!camera)return false;
 for(unsigned i=0;i<16;i++)if(!isfinite(model[i])||!isfinite(world->colour[i])||!isfinite(world->direction[i]))return false;
 for(unsigned i=0;i<3;i++)if(!isfinite(camera[i]))return false;
 MwCarHarmonicContext result=*world;float inverse[16]={0};
 for(unsigned row=0;row<3;row++)for(unsigned col=0;col<3;col++)inverse[row*4+col]=model[col*4+row];
 for(unsigned light=0;light<3;light++){
  float v[4]={world->direction[light],world->direction[4+light],world->direction[8+light],0};
  for(unsigned axis=0;axis<3;axis++)result.direction[axis*4+light]=transform(inverse,v,axis);
 }
 float difference[4]={camera[0]-model[12],camera[1]-model[13],camera[2]-model[14],1},eye[4];
 for(unsigned axis=0;axis<4;axis++)eye[axis]=transform(inverse,difference,axis);
 float length=length4(eye),clamped=length;
 const float minimum=2.7799999713897705f,maximum=frontend?8.f:minimum;
 if(clamped<minimum)clamped=minimum;
 else if(clamped>maximum)clamped=maximum;
 eye[3]=0;float normal_length=length4(eye);
 if(normal_length!=0){float inv=1.f/normal_length;for(unsigned i=0;i<3;i++)eye[i]*=inv;}
 else {eye[0]=1;eye[1]=0;eye[2]=0;}
 for(unsigned i=0;i<3;i++){result.eye[i]=eye[i]*clamped;if(!isfinite(result.eye[i]))return false;}
 result.eye[3]=1;
 for(unsigned i=0;i<16;i++)if(!isfinite(result.direction[i]))return false;
 *out=result;return true;
}
