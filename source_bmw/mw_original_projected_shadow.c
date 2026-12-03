#include "mw_original_projected_shadow.h"
#include "mw_gekko_math.h"
#include "mw_nis_director.h"
#include <math.h>
#include <string.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(unsigned)p[1]<<8);}
static float f32(const unsigned char *p){uint32_t n=u32(p);float f;memcpy(&f,&n,4);return f;}
static bool finite_array(const float *p,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(p[i]))return false;return true;}
static uint32_t crc32(const unsigned char *p,size_t n){uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=c>>1^(0xedb88320u&(0u-(c&1u)));}return ~c;}
bool mw_original_projected_shadow_profile_open(MwOriginalProjectedShadowProfile *out,const void *bytes,size_t size)
{
    if(!out||!bytes||size!=856)return false;
    const unsigned char *p=bytes;
    if(memcmp(p,"NKP1",4)||u32(p+4)!=1||u32(p+8)!=size||u32(p+12)!=crc32(p+16,size-16)||
       u32(p+48)!=16||u32(p+52)!=257||u32(p+56)!=4000||u32(p+60)||u16(p+854))return false;
    MwOriginalProjectedShadowProfile q;
    for(unsigned i=0;i<64;i++)((float *)q.points)[i]=f32(p+64+i*4);
    for(unsigned i=0;i<3;i++)q.dimensions[i]=f32(p+320+i*4);
    q.clamp_sin=f32(p+332);q.clamp_cos=f32(p+336);
    for(unsigned i=0;i<257;i++)q.atan_table[i]=u16(p+340+i*2);
    if(!finite_array((float *)q.points,64)||!finite_array(q.dimensions,3)||!isfinite(q.clamp_sin)||!isfinite(q.clamp_cos)||
       fabsf(q.clamp_sin)>1||fabsf(q.clamp_cos)>1||q.atan_table[0]||q.atan_table[256]!=8192)return false;
    for(unsigned i=0;i<3;i++)if(q.dimensions[i]<=0)return false;
    for(unsigned i=1;i<257;i++)if(q.atan_table[i]<q.atan_table[i-1])return false;
    *out=q;return true;
}
bool mw_original_projected_shadow_eligible(const MwOriginalProjectedShadowInput *in)
{return in&&in->enabled&&in->texture_present&&in->game_flow!=3&&in->source_car_type!=4&&in->usage!=2&&in->lod<=2;}
static unsigned lookup(const MwOriginalProjectedShadowProfile *p,float small,float large)
{
    float scaled=(small/large)*65536.f;unsigned fixed=(unsigned)scaled;
    unsigned index=fixed>>8,frac=fixed&255u;
    if(index>=256)return p->atan_table[256];
    return p->atan_table[index]+((p->atan_table[index+1]-p->atan_table[index])*frac>>8);
}
static unsigned angle(const MwOriginalProjectedShadowProfile *p,float x,float y)
{
    unsigned quadrant=0,a;
    if(x<0){quadrant=1;x=-x;}if(y<0){quadrant^=3;y=-y;}
    if(x>y)a=lookup(p,y,x);
    else if(y>x)a=(16384u-lookup(p,x,y))&65535u;
    else a=y==0?0:8192;
    if(quadrant==3)a=(0u-a)&65535u;
    else if(quadrant==1)a=(0u-32768u-a)&65535u;
    else if(quadrant==2)a=(a-32768u)&65535u;
    return a;
}
static bool light(const MwOriginalProjectedShadowInput *in,float d[3],float *invz)
{
    const float fallback[3]={-16384,0,7000};const float *sun=in->sun?in->sun->shadow_position:fallback;
    if(!finite_array(sun,3))return false;
    for(unsigned i=0;i<3;i++)d[i]=in->position_source[i]-sun[i];
    float length2=fmaf(d[0],d[0],d[1]*d[1]);
    if(!finite_array(d,3)||!isfinite(length2))return false;
    float horizontal=mw_gekko_sqrt_newton2(length2);
    if(angle(in->profile,horizontal,-d[2])<=3999u){
        float length=mw_gekko_sqrt_newton2(fmaf(d[2],d[2],length2));
        float sum=fabsf(d[0])+fabsf(d[1]);if(!isfinite(sum)||sum==0)return false;
        float x=d[0]/sum,y=d[1]/sum;
        x*=length;y*=length;
        d[0]=x*in->profile->clamp_cos;d[1]=y*in->profile->clamp_cos;
        d[2]=-length*in->profile->clamp_sin;
    }
    *invz=d[2]==0?0:1.f/d[2];return finite_array(d,3)&&isfinite(*invz);
}
static int compare(const float *a,const float *b,bool reverse)
{
    if(reverse){const float *t=a;a=b;b=t;}
    float dx=a[0]-b[0];if(dx>0)return 1;if(dx<0)return -1;
    float dy=b[1]-a[1];return dy>0?1:dy<0?-1:0;
}
static unsigned chain(float *points[17],unsigned n,bool reverse)
{
    /* Bounded stable sorting. Original qsort's equal-pointer order is not
       observable for duplicate XY after the subsequent height producer. */
    for(unsigned i=1;i<n;i++){
        float *p=points[i];unsigned j=i;
        while(j&&compare(points[j-1],p,reverse)>0){points[j]=points[j-1];j--;}
        points[j]=p;
    }
    unsigned last=1;
    for(unsigned next=2;next<n;next++){
        unsigned at=last;
        while(at){
            const float *prev=points[at-1],*cur=points[at],*p=points[next];
            float dy=p[1]-cur[1],dxprev=prev[0]-cur[0],dyprev=prev[1]-cur[1],dx=p[0]-cur[0];
            float cross=fmaf(dx,dyprev,-(dy*dxprev));if(cross>0)break;at--;
        }
        last=at+1;float *t=points[last];points[last]=points[next];points[next]=t;
    }
    return last;
}
static unsigned hull(float points[16][3],float *order[17])
{
    for(unsigned i=0;i<16;i++)order[i]=points[i];
    unsigned first=chain(order,16,false);order[16]=order[0];
    return first+chain(order+first,17-first,true);
}
static bool query(MwOriginalAmbientShadowState *s,MwOriginalShadowGround ground,void *context,
    const float source[3],bool cache,float *height,MwOriginalProjectedShadowGeometry *g)
{
    float native[3]={-source[1],source[2],source[0]};g->queries++;
    return ground(context,&s->world,native,cache,height)&&isfinite(*height);
}
static bool near_plane(const float p[3],const MwOriginalProjectedShadowInput *in,const MwOriginalAmbientShadowState *s)
{
    float d[3];for(unsigned i=0;i<3;i++)d[i]=p[i]-in->position_source[i];
    float v=fmaf(d[2],s->plane_source[2],fmaf(d[0],s->plane_source[0],d[1]*s->plane_source[1]));
    return fabsf(v)<20;
}
static unsigned smooth(float out[48][3],float points[48][3],unsigned n)
{
    float prev[3];const float fraction=.3330000042915344f;
    for(unsigned k=0;k<3;k++)prev[k]=(points[0][k]-points[n-1][k])*fraction;
    for(unsigned i=0;i<n;i++){
        float next[3];for(unsigned k=0;k<3;k++)next[k]=(points[(i+1)%n][k]-points[i][k])*fraction;
        for(unsigned k=0;k<3;k++){
            out[i*3][k]=points[i][k]-prev[k];
            out[i*3+2][k]=points[i][k]+next[k];
            out[i*3+1][k]=fmaf(next[k]-prev[k],fraction,points[i][k]);
            prev[k]=next[k];
        }
    }
    return n*3;
}
static bool strip(MwOriginalProjectedShadowGeometry *g,float points[][3],const float *uv,unsigned n)
{
    if(g->strip_count>=MW_PROJECTED_SHADOW_MAX_STRIPS||n>MW_PROJECTED_SHADOW_MAX_VERTICES-g->vertex_count)return false;
    MwOriginalProjectedShadowStrip *s=g->strips+g->strip_count++;s->first=(uint16_t)g->vertex_count;s->count=(uint16_t)n;
    for(unsigned i=0;i<n;i++){
        if(!finite_array(points[i],3)||!isfinite(uv[i*2])||!isfinite(uv[i*2+1]))return false;
        MwOriginalProjectedShadowVertex *v=g->vertices+g->vertex_count++;
        memcpy(v->position_source,points[i],12);v->uv[0]=uv[i*2];v->uv[1]=uv[i*2+1];
    }
    return true;
}
bool mw_original_projected_shadow_produce(MwOriginalAmbientShadowState *state,
    const MwOriginalProjectedShadowInput *in,MwOriginalShadowGround ground,void *context,MwOriginalProjectedShadowGeometry *out)
{
    if(!state||!in||!out||!in->profile||!ground||!finite_array(in->position_source,3)||
       !finite_array(in->model_source,16)||!finite_array(state->plane_source,3)||!isfinite(in->elevation_scale)||in->lod<0||in->source_part_lod<0)return false;
    MwOriginalAmbientShadowState next=*state;MwOriginalProjectedShadowGeometry g={0};
    if(!mw_original_projected_shadow_eligible(in)){*out=g;return true;}
    float direction[3],invz;if(!light(in,direction,&invz))return false;
    float ground_height=in->position_source[2];
    if(in->game_flow==6){
        float h=0;if(!query(&next,ground,context,in->position_source,false,&h,&g))return false;
        if(next.world.flags&0x80000000u)ground_height=h;
    }
    float projected[16][3];
    for(unsigned i=0;i<16;i++){
        float p[3],world[3];for(unsigned k=0;k<3;k++)p[k]=in->profile->points[i][k]*in->profile->dimensions[k];
        if(!mw_nis_director_transform(in->model_source,p,world))return false;
        float amount=(ground_height-world[2])*invz;
        projected[i][0]=fmaf(amount,direction[0],world[0]);projected[i][1]=fmaf(amount,direction[1],world[1]);projected[i][2]=0;
    }
    float *order[17];unsigned count=hull(projected,order);if(count>16)return false;
    next.world.y_offset=1.25f;float polygon[48][3];unsigned admitted=0;
    bool coarse=in->lod!=in->source_part_lod,cache=true;
    float coarse_height=0;
    if(coarse&&count){
        float p[3]={order[0][0],order[0][1],ground_height},h=0;
        if(!query(&next,ground,context,p,true,&h,&g))return false;
        if(next.world.flags&0x80000000u)coarse_height=h;
    }
    for(unsigned i=0;i<count;i++){
        float p[3]={order[i][0],order[i][1],coarse?coarse_height:ground_height};
        if(!coarse){float h=0;if(!query(&next,ground,context,p,cache,&h,&g))return false;if(next.world.flags&0x80000000u)p[2]=h;}
        bool accepted=near_plane(p,in,&next);if(!coarse)cache=accepted;
        if(accepted)memcpy(polygon[admitted++],p,12);
    }
    count=admitted;
    if(in->lod==in->source_part_lod&&count){float temp[48][3];count=smooth(temp,polygon,count);memcpy(polygon,temp,count*12);}
    g.hull_count=count;
    if(count<=2){*state=next;*out=g;return true;}
    float center[3];for(unsigned k=0;k<3;k++)center[k]=(polygon[0][k]+polygon[count/2][k])*.5f;
    float alpha=(1.f-in->elevation_scale)*27.f;
    if(!isfinite(alpha)||alpha>2147483520.f||alpha< -2147483648.f)return false;
    int amount=(int)alpha;if(amount<0)amount=0;if(amount>254)amount=254;
    g.rgba=(uint32_t)amount<<24|0x808080u;
    const float u=.1550000011920929f;
    for(unsigned i=0;i<(count&~1u)-1u;i+=2){
        float p[4][3];memcpy(p[0],polygon[i],12);memcpy(p[1],center,12);memcpy(p[2],polygon[i+1],12);memcpy(p[3],polygon[(i+2)%count],12);
        float uv[8]={u,0,0,0,u,0,u,0};if(!strip(&g,p,uv,4))return false;
    }
    if(count&1u){float p[3][3];memcpy(p[0],polygon[count-1],12);memcpy(p[1],center,12);memcpy(p[2],polygon[0],12);float uv[6]={u,0,0,0,u,0};if(!strip(&g,p,uv,3))return false;}
    float edge=fmaf(in->elevation_scale,-.2999999523162842f,1.399999976158142f);
    unsigned start=0,chunk=count/3;
    for(unsigned group=0;group<3;group++){
        unsigned n=group==2?count-start:chunk;float p[36][3],uv[72];if(n>17)return false;
        for(unsigned j=0;j<=n;j++){
            const float *inner=polygon[(start+j)%count];memcpy(p[j*2],inner,12);
            p[j*2+1][0]=fmaf(edge,inner[0]-center[0],center[0]);p[j*2+1][1]=fmaf(edge,inner[1]-center[1],center[1]);p[j*2+1][2]=inner[2];
            uv[j*4]=u;uv[j*4+1]=0;uv[j*4+2]=1;uv[j*4+3]=0;
        }
        if(!strip(&g,p,uv,2*(n+1)))return false;
        start+=chunk;
    }
    *state=next;*out=g;return true;
}
