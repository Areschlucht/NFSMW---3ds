#include "mw_original_road_nav.h"
#include "mw_original_race_ai.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float y=x;return y;}
static bool finite_vector(const float *v,unsigned n){for(unsigned i=0;i<n;i++)if(!isfinite(v[i]))return false;return true;}
static float squared(const float v[3]){return fmaf(v[2],v[2],f32(f32(v[0]*v[0])+f32(v[1]*v[1])));}
static void unit(float v[3]){float length=mw_gekko_sqrt_newton1(squared(v));float inverse=length==0?0:f32(1/length);for(unsigned i=0;i<3;i++)v[i]=f32(v[i]*inverse);}
static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static uint32_t bits(uint32_t value,unsigned offset,unsigned count){return (value>>offset)&((1u<<count)-1);}
static int32_t signed_bits(uint32_t value,unsigned offset,unsigned count){uint32_t v=bits(value,offset,count);return (v&(1u<<(count-1)))?(int32_t)v-(int32_t)(1u<<count):(int32_t)v;}
static uint32_t profile_lane(const unsigned char *profile,unsigned index,bool reversed){unsigned at=reversed?profile[0]-index-1:index;return be32(profile+4+at*4);}
static bool drivable(uint32_t type,uint32_t lane_type){
    static const uint32_t masks[8]={0xffffdf7fu,2,0xffffdf7fu,0xffffdf7bu,0xffffdf7fu,1026,0xffffdf7fu,0xffffffffu};
    return !!((masks[lane_type]>>type)&1u);
}
static float lane_centre(const unsigned char *profile,unsigned index,bool reversed,unsigned middle){
    float v=f32((float)signed_bits(profile_lane(profile,index,reversed),18,14)*.012208521366119385f);
    return index<middle?-v:v;
}
bool mw_original_road_set_bound(MwOriginalRoadGeometry *state,const MwOriginalRoadBoundContext *c,float offset,bool start){
    if(!state||!c||!c->segment||c->node_index>1||c->lane_type>=8||c->nav_type>3||!isfinite(offset)||
       !isfinite(c->vehicle_half_width)||!finite_vector(c->node_position[0],3)||!finite_vector(c->node_position[1],3))return false;
    unsigned endpoint=c->node_index^(unsigned)start;
    const unsigned char *s=c->segment;unsigned h=endpoint?16:19;
    float side[3]={f32((float)(int8_t)s[h+2]*(endpoint?-.007874015718698502f:.007874015718698502f)),0,
        f32((float)(int8_t)s[h]*(endpoint?.007874015718698502f:-.007874015718698502f))};
    float low=offset,high=offset;
    if(state->cookie_trail){
        float half=f32(c->vehicle_half_width*.5f);low=f32(offset-half);high=f32(offset+half);
        if(c->nav_type!=1){
            low=f32(offset-2);high=f32(offset+2);
            const unsigned char *profile=c->profile[endpoint];
            if(!profile||profile[0]>15||profile[1]>profile[0])return false;
            unsigned count=profile[0];
            if(count){
                uint32_t flags=(uint32_t)s[10]<<8|s[11];unsigned direction=(flags>>(c->node_index?9:10))&1u;
                bool reversed=((c->node_index^1u)!=direction);unsigned middle=reversed?count-profile[1]:profile[1];
                int closest=-1;float best=0;
                for(unsigned i=0;i<count;i++)if(drivable(bits(profile_lane(profile,i,reversed),0,4),c->lane_type)){
                    float distance=fabsf(f32(offset-lane_centre(profile,i,reversed,middle)));
                    if(closest<0||distance<best){closest=(int)i;best=distance;}
                }
                if(closest>=0){
                    unsigned first=(unsigned)closest,last=first;
                    while(first&&drivable(bits(profile_lane(profile,first-1,reversed),0,4),c->lane_type))first--;
                    while(last+1<count&&drivable(bits(profile_lane(profile,last+1,reversed),0,4),c->lane_type))last++;
                    float a=lane_centre(profile,first,reversed,middle),b=lane_centre(profile,last,reversed,middle);
                    float padding=f32(c->vehicle_half_width+1.5f);
                    float width_a=f32(f32((float)signed_bits(profile_lane(profile,first,reversed),4,14)*.012208521366119385f)*.5f);
                    low=f32(f32(a-width_a)+padding);
                    float width_b=f32((float)signed_bits(profile_lane(profile,last,reversed),4,14)*.012208521366119385f);
                    high=f32(fmaf(width_b,.5f,b)-padding);
                    float shortfall=f32(f32(padding+padding)-f32(high-low));if(shortfall<0)shortfall=0;
                    float extra=f32(shortfall*.5f);low=f32(low-extra);high=f32(high+extra);
                }
                float minimum=f32(low+.10000000149011612f),maximum=f32(high-.10000000149011612f);
                if(offset<minimum)offset=minimum;
                if(offset>maximum)offset=maximum;
            }
        }
    }
    MwOriginalRoadGeometry next=*state;float sign=c->node_index?1:-1;
    unsigned count=state->cookie_trail?3:1;float amounts[3]={offset,low,high};
    for(unsigned i=0;i<count;i++){
        float *point=start?next.bounds[i].start:next.bounds[i].end;
        float scale=f32(sign*amounts[i]);
        for(unsigned axis=0;axis<3;axis++)point[axis]=f32(f32(side[axis]*scale)+c->node_position[endpoint][axis]);
        if(!finite_vector(point,3))return false;
    }
    *state=next;return true;
}
bool mw_original_road_set_control(MwOriginalRoadGeometry *state,const MwOriginalRoadBoundContext *c,bool start){
    if(!state||!c||!c->segment||c->node_index>1)return false;
    const unsigned char *s=c->segment;
    if(!(((unsigned)s[10]<<8|s[11])&0x100))return true;
    if(!finite_vector(c->node_position[0],3)||!finite_vector(c->node_position[1],3))return false;
    unsigned endpoint=c->node_index^(unsigned)start,handle=endpoint?16:19,length_at=endpoint?12:14;
    float handle_length=f32((float)((unsigned)s[length_at]<<8|s[length_at+1])*6.00748899159953e-5f);
    float delta[3],chord[3];
    for(unsigned axis=0;axis<3;axis++){
        delta[axis]=f32(handle_length*(float)(int8_t)s[handle+axis]);
        chord[axis]=f32(c->node_position[endpoint][axis]-c->node_position[endpoint^1][axis]);
    }
    float original=mw_gekko_sqrt_newton1(squared(chord));if(original<.01f)original=.01f;
    MwOriginalRoadGeometry next=*state;unsigned count=state->cookie_trail?3:1;
    for(unsigned i=0;i<count;i++){
        MwOriginalRoadBounds *b=&next.bounds[i];
        if(!finite_vector(b->start,3)||!finite_vector(b->end,3))return false;
        for(unsigned axis=0;axis<3;axis++)chord[axis]=f32(b->start[axis]-b->end[axis]);
        float length=mw_gekko_sqrt_newton1(squared(chord));if(length<.01f)length=.01f;
        float scale=f32(length/original),*out=start?b->start_control:b->end_control;
        const float *point=start?b->start:b->end;
        for(unsigned axis=0;axis<3;axis++)out[axis]=f32(f32(delta[axis]*scale)+point[axis]);
        if(!finite_vector(out,3))return false;
    }
    *state=next;return true;
}
bool mw_original_road_rebuild(MwOriginalRoadGeometry *state,uint16_t flags){
    if(!state)return false;
    if(!(flags&0x100))return true;
    MwOriginalRoadGeometry next=*state;unsigned count=state->cookie_trail?3:1;
    for(unsigned i=0;i<count;i++){
        const MwOriginalRoadBounds *b=&state->bounds[i];
        if(!finite_vector(b->start,3)||!finite_vector(b->end,3)||!finite_vector(b->start_control,3)||!finite_vector(b->end_control,3))return false;
        memcpy(next.splines[i][0],b->start,12);memcpy(next.splines[i][1],b->start_control,12);
        memcpy(next.splines[i][2],b->end_control,12);memcpy(next.splines[i][3],b->end,12);
    }
    *state=next;return true;
}
bool mw_original_road_evaluate(MwOriginalRoadGeometry *state,uint16_t flags){
    if(!state||!isfinite(state->parameter))return false;
    MwOriginalRoadGeometry next=*state;unsigned count=state->cookie_trail?3:1;
    if(flags&0x100){
        for(unsigned i=0;i<count;i++){
            MwOriginalRaceAISplineSample sample;
            if(!mw_original_race_ai_spline_sample(state->splines[i],state->parameter,&sample))return false;
            memcpy(next.position[i],sample.position,12);
            if(!i){memcpy(next.forward,sample.derivative,12);unit(next.forward);next.curvature=sample.curvature_xz;}
        }
    }else{
        next.curvature=0;
        for(unsigned i=0;i<count;i++){
            const MwOriginalRoadBounds *b=&state->bounds[i];
            if(!finite_vector(b->start,3)||!finite_vector(b->end,3))return false;
            for(unsigned axis=0;axis<3;axis++){
                float delta=f32(b->end[axis]-b->start[axis]);
                next.position[i][axis]=fmaf(delta,state->parameter,b->start[axis]);
                if(!i)next.forward[axis]=delta;
            }
        }
    }
    for(unsigned i=0;i<count;i++)if(!finite_vector(next.position[i],3))return false;
    if(!finite_vector(next.forward,3)||!isfinite(next.curvature))return false;
    *state=next;return true;
}
bool mw_original_road_lane_change(MwOriginalRoadGeometry *state,float distance,bool *changed){
    if(!state||!changed||!isfinite(distance)||!isfinite(state->change_distance)||!isfinite(state->change_increment)||
       !isfinite(state->lane_offset)||!isfinite(state->from_lane_offset)||!isfinite(state->to_lane_offset))return false;
    if(state->change_distance<=0){*changed=false;return true;}
    MwOriginalRoadGeometry next=*state;next.change_increment=f32(next.change_increment+distance);
    float fraction=f32(next.change_increment/next.change_distance);
    if(fraction<1)next.lane_offset=fmaf(f32(next.to_lane_offset-next.from_lane_offset),fraction,next.from_lane_offset);
    else{next.change_increment=next.change_distance=0;next.from_lane_offset=next.lane_offset=next.to_lane_offset;}
    if(!isfinite(next.change_increment)||!isfinite(next.lane_offset))return false;
    *state=next;*changed=true;return true;
}
