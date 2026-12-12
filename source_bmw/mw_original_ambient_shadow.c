#include "mw_original_ambient_shadow.h"
#include "mw_gekko_math.h"
#include "mw_nis_director.h"
#include <math.h>
#include <string.h>
static bool finite_array(const float *p,unsigned n)
{if(!p)return false;for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
bool mw_original_ambient_shadow_default_scale(float matrix[16])
{
    if(!matrix)return false;
    static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    memcpy(matrix,identity,sizeof(identity));return true;
}
/* C_MTX44Inverse8032A008: source row pivot order and separate rounded products
 * in elimination. No determinant epsilon, transpose shortcut or FMA rewrite. */
static bool inverse_matrix(const float in[16],float out[16])
{
    float m[16],result[16];memcpy(m,in,sizeof(m));
    (void)mw_original_ambient_shadow_default_scale(result);
    for(unsigned col=0;col<4;col++){
        unsigned pivot=col;float largest=0;
        for(unsigned row=col;row<4;row++){
            float value=fabsf(m[row*4+col]);if(value>largest){largest=value;pivot=row;}
        }
        if(largest==0||!isfinite(largest))return false;
        if(pivot!=col)for(unsigned j=0;j<4;j++){
            float t=m[col*4+j];m[col*4+j]=m[pivot*4+j];m[pivot*4+j]=t;
            t=result[col*4+j];result[col*4+j]=result[pivot*4+j];result[pivot*4+j]=t;
        }
        float inv=1/m[col*4+col];
        for(unsigned j=0;j<4;j++){m[col*4+j]*=inv;result[col*4+j]*=inv;}
        for(unsigned row=0;row<4;row++)if(row!=col){
            float factor=m[row*4+col];
            for(unsigned j=0;j<4;j++){
                float product=factor*m[col*4+j];m[row*4+j]=m[row*4+j]-product;
                product=factor*result[col*4+j];result[row*4+j]=result[row*4+j]-product;
            }
        }
    }
    if(!finite_array(result,16))return false;
    memcpy(out,result,sizeof(result));return true;
}
bool mw_original_ambient_shadow_bind_matrices(MwOriginalAmbientShadowInput *in,
    const float render[16],const float scale[16])
{
    if(!in||!finite_array(in->position_source,3)||!finite_array(render,16)||!finite_array(scale,16))return false;
    float model[16],inverse[16];
    for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++){
        float x=scale[row*4]*render[col];x=fmaf(render[4+col],scale[row*4+1],x);
        x=fmaf(render[8+col],scale[row*4+2],x);model[row*4+col]=fmaf(render[12+col],scale[row*4+3],x);
    }
    memcpy(model+12,in->position_source,12);model[15]=1;
    if(!finite_array(model,16)||!inverse_matrix(model,inverse))return false;
    memcpy(in->model_source,model,sizeof(model));memcpy(in->light_matrix_source,inverse,sizeof(inverse));return true;
}
static float side(const float a[3],const float b[3],const float p[3])
{float x=p[0]-b[0],z=a[2]-b[2];return fmaf(a[0]-b[0],p[2]-b[2],-x*z);}
static bool inside(const MwWheelWorldTriangle *t,const float p[3])
{float a=side(t->point0,t->point1,p),b=side(t->point1,t->point2,p),c=side(t->point2,t->point0,p);return a>0?b>=0&&c>=0:b<=0&&c<=0;}
static bool normal(const MwWheelWorldTriangle *t,float n[3])
{
    float u[3],w[3];for(unsigned a=0;a<3;a++){u[a]=t->point1[a]-t->point0[a];w[a]=t->point0[a]-t->point2[a];}
    /* VU0_v3crossprod80193010 uses explicit post-FMA negation for Y/Z.
       Reversing the products changes rounding and signed-zero bits. */
    n[0]=fmaf(u[1],w[2],-w[1]*u[2]);
    n[1]=-fmaf(u[0],w[2],-w[0]*u[2]);
    n[2]=-fmaf(u[1],w[0],-w[1]*u[0]);
    if(n[0]==0&&n[1]==0&&n[2]==0){n[0]=0;n[1]=1;n[2]=0;}
    else {
        float squared=fmaf(n[2],n[2],fmaf(n[0],n[0],n[1]*n[1]));
        if(!isfinite(squared))return false;
        float length=mw_gekko_sqrt_newton2(squared);
        if(length>0){float inverse=1/length;for(unsigned a=0;a<3;a++)n[a]*=inverse;}
    }
    if(n[1]<0)for(unsigned a=0;a<3;a++)n[a]=-n[a];
    if(n[1]>=.9999f)n[1]=.9999f;
    return finite_array(n,3);
}
static float height_at(const MwWheelWorldTriangle *t,const float n[3],const float p[3])
{if(n[1]==0)return t->point0[1];float z=n[2]*(p[2]-t->point0[2]);return t->point0[1]-fmaf(n[0],p[0]-t->point0[0],z)/n[1];}
bool mw_original_ambient_shadow_collider_ground(void *context,MwWheelWorldPosition *state,const float point[3],bool cache,float *height)
{
    const MwOriginalShadowTerrain *terrain=context;
    if(!terrain||!state||!height||(!terrain->triangles&&terrain->count)||terrain->count>131072||
       !finite_array(point,3)||!isfinite(state->y_offset))return false;
    MwWheelWorldPosition next=*state;
    if((next.flags&0x80000000u)&&(!finite_array(next.face.point0,3)||!finite_array(next.face.point1,3)||!finite_array(next.face.point2,3)))return false;
    bool old_inside=(next.flags&0x80000000u)&&inside(&next.face,point);
    next.flags=(next.flags&0xffff0000u)|(uint16_t)(next.flags+1u);
    if(!(old_inside&&cache)){
        next.flags&=0x7fffffffu;float raised[3]={point[0],point[1]+next.y_offset,point[2]},best=1.0e38f;
        if(!finite_array(raised,3))return false;
        bool found=false;
        for(size_t i=0;i<terrain->count;i++){
            if(found&&!(next.face.attributes&4))break;
            const MwWheelWorldTriangle *t=terrain->triangles+i;
            if(!finite_array(t->point0,3)||!finite_array(t->point1,3)||!finite_array(t->point2,3))return false;
            if(!inside(t,raised))continue;
            float n[3];if(!normal(t,n))return false;
            float h=height_at(t,n,raised),gap=raised[1]-h;
            if(!isfinite(h)||!isfinite(gap))return false;
            if(!(gap<best&&gap>-1.0f))continue;
            next.face=*t;next.flags|=0x80000000u;next.surface_key=t->surface_key;best=gap;found=true;
        }
    }
    float result=0;
    if(next.flags&0x80000000u){float n[3];if(!normal(&next.face,n))return false;result=height_at(&next.face,n,point);if(!isfinite(result))return false;}
    *state=next;*height=result;return true;
}
static bool normalize(float v[3])
{
    float yy=v[1]*v[1],xy=fmaf(v[0],v[0],yy),length2=fmaf(v[2],v[2],xy);
    if(!isfinite(length2))return false;
    float length=mw_gekko_sqrt_newton2(length2);
    if(length!=0){float inv=1.0f/length;for(unsigned a=0;a<3;a++)v[a]*=inv;}
    else {v[0]=1;v[1]=0;v[2]=0;}
    return finite_array(v,3);
}
static bool query(MwOriginalAmbientShadowState *s,MwOriginalShadowGround ground,void *context,
    const float source[3],bool cache,float *height,MwOriginalAmbientShadowGeometry *out)
{
    if(!ground)return false;
    float native[3]={-source[1],source[2],source[0]};
    if(!ground(context,&s->world,native,cache,height)||!isfinite(*height))return false;
    out->queries++;return true;
}
bool mw_original_ambient_shadow_produce(MwOriginalAmbientShadowState *state,
    const MwOriginalAmbientShadowInput *in,MwOriginalShadowGround ground,void *context,MwOriginalAmbientShadowGeometry *out)
{
    if(!state||!in||!out||!finite_array(in->position_source,3)||!finite_array(in->bounds_min,3)||
       !finite_array(in->bounds_max,3)||!finite_array(in->model_source,16)||!finite_array(in->light_matrix_source,16)||
       !isfinite(in->type4_scale)||!isfinite(state->cached_height)||!isfinite(state->altitude)||
       !isfinite(state->world.y_offset)||!finite_array(state->plane_source,3))return false;
    for(unsigned a=0;a<3;a++)if(in->bounds_min[a]>in->bounds_max[a])return false;
    MwOriginalAmbientShadowState next=*state;MwOriginalAmbientShadowGeometry result={0};
    if(in->game_flow==6){
        float h=0;if(!query(&next,ground,context,in->position_source,false,&h,&result))return false;
        if(next.world.flags&0x80000000u){next.cached_height=h;next.altitude=in->position_source[2]-h;}
    }
    float fade=0;
    if(next.altitude>0&&next.altitude<8)fade=next.altitude*.125f;
    else if(next.altitude>=8)fade=1;
    float scale=(in->source_car_type==4?in->type4_scale:1)*1.05f;
    float lowx=in->bounds_min[0]*scale,lowy=in->bounds_min[1]*scale;
    float highx=in->bounds_max[0]*scale,highy=in->bounds_max[1]*scale;
    MwOriginalSunProfile fallback={.shadow_position={-16384,0,7000}};
    const MwOriginalSunProfile *sun=in->sun?in->sun:&fallback;
    float direction[3];if(!mw_original_sun_shadow_direction(sun,in->position_source,direction))return false;
    float extent=(1-direction[2])*.5f,local[3];
    /* Original r5=stack+48 is the absolute SunInfo shadow position. The
       separate normalized light-minus-car vector controls extent above. */
    if(!mw_nis_director_transform(in->light_matrix_source,sun->shadow_position,local)||!normalize(local))return false;
    float sy=-local[1]*extent,sx=-local[0]*extent;
    float widen_y=fabsf(sy*.3333333432674408f),widen_x=fabsf(sx*.3333333432674408f);
    float shift_x=sx>0?0:sx,shift_y=sy>0?0:sy;
    float step_y=(highy-lowy)*.3333333432674408f,step_x=(highx-lowx)*.3333333432674408f;
    float y=lowy+shift_y,uvy=0;
    for(unsigned row=0;row<4;row++){
        float x=lowx+shift_x,uvx=0,end_y=y+widen_y;
        for(unsigned col=0;col<4;col++){
            unsigned index=row*4+col;float p[3]={x,y,0};
            if(!mw_nis_director_transform(in->model_source,p,result.positions_source[index]))return false;
            result.uv[index][0]=uvx;result.uv[index][1]=uvy;
            x=x+widen_x;x=x+step_x;uvx=uvx+.3333333432674408f;
        }
        y=end_y+step_y;uvy=uvy+.3333333432674408f;
    }
    bool frontend=in->game_flow==3;
    if(frontend){for(unsigned i=0;i<16;i++)result.positions_source[i][2]=0;}
    else if(in->collider_present){
        next.world.y_offset=1.25f;float h=0;
        if(!query(&next,ground,context,in->position_source,false,&h,&result))return false;
        if(next.world.flags&0x80000000u){
            float n[3];if(!normal(&next.world.face,n))return false;
            float yy=n[1]*n[1],xx=n[0]*n[0],length2=fmaf(n[2],n[2],xx+yy);
            float length=mw_gekko_sqrt_newton1(length2),inv=length==0?0:1/length;
            for(unsigned a=0;a<3;a++)n[a]*=inv;
            next.plane_source[0]=n[2];next.plane_source[1]=-n[0];next.plane_source[2]=n[1];
        }else {next.plane_source[0]=0;next.plane_source[1]=0;next.plane_source[2]=1;}
        float zero[3]={0,0,0},origin[3];if(!mw_nis_director_transform(in->model_source,zero,origin))return false;
        next.world.y_offset=1.25f;bool cache=true;
        for(unsigned i=0;i<16;i++){
            float *p=result.positions_source[i],sample=0;
            if(!query(&next,ground,context,p,cache,&sample,&result))return false;
            p[2]=sample;
            if(next.world.flags&0x80000000u){
                float d[3]={p[0]-in->position_source[0],p[1]-in->position_source[1],p[2]-in->position_source[2]};
                float v=d[1]*next.plane_source[1];v=fmaf(d[0],next.plane_source[0],v);v=fmaf(d[2],next.plane_source[2],v);
                if(fabsf(v)<20){cache=true;continue;}
            }
            cache=false;
            if(in->source_car_type==4){p[2]=-100;result.row_rejected[i/4]++;}
            else {p[2]=next.cached_height;origin[2]=next.cached_height;}
        }
        (void)origin; /* Original temporary retained for missed-height fallback. */
    }
    float opacity=fabsf(in->model_source[10])*(1-fade);
    float start=frontend?110:0,end=frontend?110:25;
    float alpha=fmaf(end-start,opacity,start);
    if(!isfinite(alpha)||alpha>2147483520.0f||alpha< -2147483648.0f)return false;
    int amount=(int)alpha;if(amount<0)amount=0;if(amount>254)amount=254;
    result.rgba=((uint32_t)amount<<24)|0x808080u;
    if(in->texture_present&&amount)for(unsigned row=0;row<3;row++)
        if(result.row_rejected[row]+result.row_rejected[row+1]<=3)result.strip_mask|=1u<<row;
    for(unsigned i=0;i<16;i++)if(!finite_array(result.positions_source[i],3)||!finite_array(result.uv[i],2))return false;
    *state=next;*out=result;return true;
}
