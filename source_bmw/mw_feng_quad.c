#include "mw_feng_quad.h"
#include <math.h>
#include <string.h>

static float f32(float value){volatile float rounded=value;return rounded;}
static bool finite_values(const float *values,unsigned count)
{for(unsigned i=0;i<count;i++)if(!isfinite(values[i]))return false;return true;}
static void identity(float m[16]){memset(m,0,16*sizeof(float));m[0]=m[5]=m[10]=m[15]=1;}
static uint32_t color(const int32_t bgra[4])
{
    return (uint32_t)(bgra[3]/2)|((uint32_t)(bgra[0]/2)<<8)|
           ((uint32_t)(bgra[1]/2)<<16)|((uint32_t)(bgra[2]/2)<<24);
}
bool mw_feng_quad_color(const int32_t bgra[4],uint32_t *out)
{if(!bgra||!out)return false;*out=color(bgra);return true;}
/* Renderer bMulMatrix and traversal FEMultMatrix differ in first-term order. */
static void matrix(float out[16],const float a[16],const float b[16],bool traversal)
{
    float result[16];
    for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
        float v;
        if(traversal){v=f32(b[row*4+1]*a[4+col]);v=fmaf(b[row*4],a[col],v);}
        else{v=f32(b[row*4]*a[col]);v=fmaf(b[row*4+1],a[4+col],v);}
        v=fmaf(b[row*4+2],a[8+col],v);result[row*4+col]=fmaf(b[row*4+3],a[12+col],v);
    }
    memcpy(out,result,sizeof result);
}
static void point(float out[3],const float m[16],const float p[3],bool traversal)
{
    float result[3];
    for(unsigned i=0;i<3;i++){
        float v;
        if(traversal){v=f32(m[4+i]*p[1]);v=fmaf(m[i],p[0],v);}
        else{v=f32(m[i]*p[0]);v=fmaf(m[4+i],p[1],v);}
        v=fmaf(m[8+i],p[2],v);result[i]=f32(v+m[12+i]);
    }
    memcpy(out,result,sizeof result);
}
static unsigned padded(unsigned value)
{
    unsigned result=2;
    for(value--;value>>=1;)result<<=1;
    return result;
}
int mw_feng_quad_rect(const float transform[16],float x0,float y0,float x1,float y1,
    float z,float u0,float v0,float u1,float v1,const uint32_t colors[4],MwFengQuad *output)
{
    const float scalars[]={x0,y0,x1,y1,z,u0,v0,u1,v1};
    if(!transform||!colors||!output||!finite_values(transform,16)||!finite_values(scalars,9))return MW_FENG_QUAD_INVALID;
    float screen[16],placed[16];identity(screen);screen[12]=320;screen[13]=240;
    matrix(placed,screen,transform,false);
    if(!finite_values(placed,16))return MW_FENG_QUAD_INVALID;
    MwFengQuad result={.epoly_flags=1,.raster_color_scale=2};
    for(unsigned i=0;i<4;i++){
        bool right=i==1||i==2,bottom=i>=2;
        float local[3]={right?x1:x0,bottom?y1:y0,z},position[3];
        point(position,placed,local,false);
        if(!finite_values(position,3))return MW_FENG_QUAD_INVALID;
        result.vertices[i]=(MwFengQuadVertex){position[0],position[1],z,right?u1:u0,bottom?v1:v0,colors[i]};
    }
    *output=result;return MW_FENG_QUAD_OK;
}
int mw_feng_quad_make(uint32_t type,uint32_t flags,const MwFengImageData *image,
    const int32_t vertex_colors[4][4],const float transform[16],
    const int32_t effective_color[4],uint32_t width,uint32_t height,
    uint32_t operations,MwFengQuad *output)
{
    if(!image||!transform||!output)return MW_FENG_QUAD_INVALID;
    if(flags&9u||image->object.color_bgra[3]==0)return MW_FENG_QUAD_SKIP;
    if((type!=1&&type!=9)||operations)return MW_FENG_QUAD_UNSUPPORTED;
    if(!width||!height||width>32767||height>32767||
       !finite_values(transform,16)||!finite_values(image->upper_left,2)||
       !finite_values(image->lower_right,2)||(type==1&&!effective_color)||
       (type==9&&!vertex_colors))return MW_FENG_QUAD_INVALID;
    float convert_u=f32((float)width/(float)padded(width));
    float convert_v=f32((float)height/(float)padded(height));
    float u[2]={f32(image->upper_left[0]*convert_u),f32(image->lower_right[0]*convert_u)};
    float v[2]={f32(image->upper_left[1]*convert_v),f32(image->lower_right[1]*convert_v)};
    if(!finite_values(u,2)||!finite_values(v,2))return MW_FENG_QUAD_INVALID;
    uint32_t colors[4];
    for(unsigned i=0;i<4;i++){
        colors[i]=color(type==9?vertex_colors[i]:effective_color);
    }
    return mw_feng_quad_rect(transform,-.5f,-.5f,.5f,.5f,1,u[0],v[0],u[1],v[1],colors,output);
}
static bool object_finite(const MwFengObjectData *object)
{return finite_values(object->pivot,3)&&finite_values(object->position,3)&&finite_values(object->rotation_xyzw,4);}
static void rotation(float out[16],const float q[4])
{
    float tx=f32(q[0]+q[0]),ty=f32(q[1]+q[1]),tz=f32(q[2]+q[2]);
    float xx=f32(q[0]*tx),yy=f32(q[1]*ty),zz=f32(q[2]*tz);
    float xy=f32(q[0]*ty),xz=f32(q[0]*tz),yz=f32(q[1]*tz);
    float wx=f32(q[3]*tx),wy=f32(q[3]*ty),wz=f32(q[3]*tz);
    identity(out);out[0]=f32(1-f32(yy+zz));out[5]=f32(1-f32(xx+zz));out[10]=f32(1-f32(xx+yy));
    out[1]=f32(xy+wz);out[2]=f32(xz-wy);out[4]=f32(xy-wz);
    out[6]=f32(yz+wx);out[8]=f32(xz+wy);out[9]=f32(yz-wx);
}
int mw_feng_quad_group_traversal(const MwFengObjectData *object,const float parent[16],
    const float view[16],float output[16],float output_view[16])
{
    if(!object||!output||!output_view||output==output_view||!object_finite(object)||
       (parent&&!finite_values(parent,16))||(view&&!finite_values(view,16)))return MW_FENG_QUAD_INVALID;
    if(object->color_bgra[3]==0)return MW_FENG_QUAD_SKIP;
    float local[16],unit[16],negative_pivot[3],offset[3],context[16],context_view[16];
    identity(unit);rotation(local,object->rotation_xyzw);
    for(unsigned i=0;i<3;i++)negative_pivot[i]=-object->pivot[i];
    point(offset,local,negative_pivot,true);
    for(unsigned i=0;i<3;i++)local[12+i]=f32(f32(offset[i]+object->pivot[i])+object->position[i]);
    matrix(context,local,parent?parent:unit,true);
    matrix(context_view,context,view?view:unit,true);
    if(!finite_values(context,16)||!finite_values(context_view,16))return MW_FENG_QUAD_INVALID;
    memcpy(output,context,sizeof context);memcpy(output_view,context_view,sizeof context_view);return MW_FENG_QUAD_OK;
}
int mw_feng_quad_sort_depth(const MwFengObjectData *object,const float view[16],float *depth)
{
    if(!object||!depth||!object_finite(object)||(view&&!finite_values(view,16)))return MW_FENG_QUAD_INVALID;
    if(object->color_bgra[3]==0)return MW_FENG_QUAD_SKIP;
    float unit[16],pivot[3],transformed[3];identity(unit);
    for(unsigned i=0;i<3;i++)pivot[i]=f32(object->pivot[i]+object->position[i]);
    point(transformed,view?view:unit,pivot,true);
    if(!finite_values(transformed,3))return MW_FENG_QUAD_INVALID;
    *depth=transformed[2];return MW_FENG_QUAD_OK;
}
