#include "mw_feng_transform.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float r=v;return r;}
static bool finite_values(const float *p,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static void identity(float m[16]){memset(m,0,16*sizeof(*m));m[0]=m[5]=m[10]=m[15]=1;}
/* bMulMatrix swaps the matrix arguments before the original PSMTX44Concat.
 * Use a temporary because the original permits output to alias an operand. */
static void multiply(float out[16],const float a[16],const float b[16]){
    float m[16];for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
        float v=f32(b[row*4]*a[col]);v=fmaf(b[row*4+1],a[4+col],v);
        v=fmaf(b[row*4+2],a[8+col],v);m[row*4+col]=fmaf(b[row*4+3],a[12+col],v);
    }memcpy(out,m,sizeof m);
}
/* Original GetMatrix80081770 subtracts terms in sequence. Combining squared
 * terms before subtracting changes binary32 results for authored rotations. */
static void quaternion(float m[16],const float q[4]){
    float tx=f32(q[0]+q[0]),ty=f32(q[1]+q[1]),tz=f32(q[2]+q[2]);
    float xx=f32(q[0]*tx),yy=f32(q[1]*ty),zz=f32(q[2]*tz);
    float xy=f32(q[0]*ty),xz=f32(q[0]*tz),yz=f32(q[1]*tz);
    float wx=f32(q[3]*tx),wy=f32(q[3]*ty),wz=f32(q[3]*tz);
    identity(m);m[0]=f32(f32(1-yy)-zz);m[5]=f32(f32(1-xx)-zz);m[10]=f32(f32(1-xx)-yy);
    m[1]=f32(xy+wz);m[2]=f32(xz-wy);m[4]=f32(xy-wz);
    m[6]=f32(yz+wx);m[8]=f32(xz+wy);m[9]=f32(yz-wx);
}
bool mw_feng_transform(const MwFengObjectData *d,float extra,const float parent[16],
    const uint8_t parent_color[4],float output[16],int32_t output_color[4]){
    if(!d||!output||!output_color||!isfinite(extra)||
       !finite_values(d->pivot,3)||!finite_values(d->position,3)||
       !finite_values(d->rotation_xyzw,4)||!finite_values(d->size,3)||
       (parent&&(!parent_color||!finite_values(parent,16))))return false;
    /* Bounded signed modulation prevents host signed overflow. Original
     * practical color range includes negative animation deltas. */
    for(unsigned i=0;i<4;i++)if(d->color_bgra[i]<-32768||d->color_bgra[i]>32767)return false;
    float m[16],local[16];int32_t color[4];identity(m);
    for(unsigned i=0;i<3;i++)m[12+i]=d->position[i];
    bool pivot=d->pivot[0]!=0||d->pivot[1]!=0||d->pivot[2]!=0;
    bool rotate=d->rotation_xyzw[0]!=0||d->rotation_xyzw[1]!=0||d->rotation_xyzw[2]!=0||d->rotation_xyzw[3]!=1;
    bool scale=d->size[0]!=1||d->size[1]!=1||d->size[2]!=1||extra!=1;
    /* Keep identity*translation rather than shortcutting the original
     * multiplication: signed zeros can change during the zero products. */
    identity(local);multiply(m,local,m);
    if(pivot){identity(local);for(unsigned i=0;i<3;i++)local[12+i]=d->pivot[i];multiply(m,m,local);}
    if(rotate){quaternion(local,d->rotation_xyzw);multiply(m,m,local);}
    if(pivot){identity(local);for(unsigned i=0;i<3;i++)local[12+i]=-d->pivot[i];multiply(m,m,local);}
    if(scale){identity(local);for(unsigned i=0;i<3;i++)local[5*i]=f32(d->size[i]*extra);multiply(m,m,local);}
    if(parent){
        multiply(m,parent,m);
        for(unsigned i=0;i<4;i++){
            int32_t value=(int32_t)parent_color[i]*d->color_bgra[i]+128;
            /* Arithmetic right shift, without implementation-defined signed
             * shift or truncation toward zero for negative channels. */
            color[i]=value>=0?value/256:-(((-value)+255)/256);
        }
    }else memcpy(color,d->color_bgra,sizeof color);
    if(!finite_values(m,16))return false;
    memcpy(output,m,sizeof m);memcpy(output_color,color,sizeof color);return true;
}
