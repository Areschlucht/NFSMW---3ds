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
bool mw_original_road_snap_lane(const MwOriginalRoadBoundContext *c,float offset,float *out){
    static const uint32_t selectable[8]={1026,2,0xffffdf5bu,1138,0xffffdf7fu,1026,1026,0xffffffffu};
    if(!c||!out||!c->segment||c->node_index>1||c->lane_type>=8||!isfinite(offset)||!isfinite(c->vehicle_half_width))return false;
    const unsigned char *p=c->profile[c->node_index];
    if(!p||p[0]>15||p[1]>p[0])return false;
    unsigned count=p[0],middle=p[1],flags=(unsigned)c->segment[10]<<8|c->segment[11];
    bool direction=!!((flags>>(c->node_index?9:10))&1u),first_reverse=direction!=(c->node_index!=0);
    bool cop=c->lane_type==3||c->lane_type==4,special=cop||c->lane_type==0;
    int selected=-1;float result=0,best=1000;bool first_found=false,negative=false;
    for(unsigned side=0;side<2;side++){
        if(side&&!cop&&c->lane_type!=6&&c->lane_type!=0&&c->lane_type!=2&&first_found)break;
        bool upper=side?!first_reverse:first_reverse;unsigned n=upper?count-middle:middle;
        for(unsigned i=0;i<n;i++){
            unsigned at=upper?middle+i:middle-i-1;uint32_t lane=be32(p+4+at*4);
            if(!((selectable[c->lane_type]>>bits(lane,0,4))&1u))continue;
            float centre=f32((float)signed_bits(lane,18,14)*.012208521366119385f);if(side)centre=-centre;
            float error=f32(centre-offset);
            if(error>=-best&&error<=best){selected=(int)at;result=centre;best=fabsf(error);if(side)negative=true;else first_found=true;}
        }
    }
    if(special&&selected>=0){
        uint32_t lane=be32(p+4+(unsigned)selected*4);
        float centre=f32((float)signed_bits(lane,18,14)*.012208521366119385f);if(negative)centre=-centre;
        float width=f32((float)signed_bits(lane,4,14)*.012208521366119385f),delta=f32(offset-centre);
        float minimum=f32(width*-.5f),maximum=f32(width*.5f);if(delta<minimum)delta=minimum;if(delta>maximum)delta=maximum;
        result=f32(centre+delta);
        bool reversed=direction!=(c->node_index==0);unsigned logical=reversed?count-(unsigned)selected-1:(unsigned)selected,first=logical,last=logical;
        while(first&&drivable(bits(profile_lane(p,first-1,reversed),0,4),c->lane_type))first--;
        while(last+1<count&&drivable(bits(profile_lane(p,last+1,reversed),0,4),c->lane_type))last++;
        unsigned logical_middle=reversed?count-middle:middle;
        float high_centre=lane_centre(p,last,reversed,logical_middle),low_centre=lane_centre(p,first,reversed,logical_middle);
        float high_width=f32((float)signed_bits(profile_lane(p,last,reversed),4,14)*.012208521366119385f);
        float high=fmaf(high_width,.5f,high_centre);
        float low_width=f32((float)signed_bits(profile_lane(p,first,reversed),4,14)*.012208521366119385f);
        float padding=f32(c->vehicle_half_width+1.5f),low=f32(f32(low_centre-f32(low_width*.5f))+padding);
        float upper=f32(high-padding);if(result<low)result=low;if(result>upper)result=upper;
    }
    if(!isfinite(result))return false;
    *out=result;return true;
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
static unsigned be16(const unsigned char *p){return (unsigned)p[0]<<8|p[1];}
static float befloat(const unsigned char *p){uint32_t bits32=be32(p);float result;memcpy(&result,&bits32,4);return result;}
static const unsigned char *road_segment(const MwOriginalRoadNetwork *n,unsigned index){return index<n->segment_count?n->segments+index*n->segment_stride:NULL;}
static const unsigned char *road_node(const MwOriginalRoadNetwork *n,unsigned index){return index<n->node_count?n->nodes+index*32:NULL;}
static bool road_context(const MwOriginalRoadNetwork *n,const MwOriginalRoadRoute *r,unsigned segment,unsigned node,MwOriginalRoadBoundContext *c){
    const unsigned char *s=road_segment(n,segment);if(!s||node>1)return false;
    *c=(MwOriginalRoadBoundContext){.segment=s,.nav_type=r->nav_type,.lane_type=r->lane_type,.node_index=node,.vehicle_half_width=r->vehicle_half_width};
    for(unsigned i=0;i<2;i++){
        const unsigned char *p=road_node(n,be16(s+i*2));if(!p)return false;
        for(unsigned j=0;j<3;j++)c->node_position[i][j]=befloat(p+j*4);
        int profile=(int16_t)be16(p+14);
        c->profile[i]=profile<0?n->invalid_profile:(unsigned)profile<n->profile_count?n->profiles+(unsigned)profile*64:NULL;
        if(!c->profile[i])return false;
    }
    return true;
}
static bool attached_directional(const MwOriginalRoadNetwork *n,unsigned node,unsigned except,int *result){
    const unsigned char *p=road_node(n,node);if(!p||p[16]>7)return false;
    *result=-1;
    for(unsigned i=0;i<p[16];i++){
        unsigned index=be16(p+18+i*2);const unsigned char *s=road_segment(n,index);if(!s)return false;
        if(be16(s+8)!=except&&!(be16(s+10)&1u)){*result=(int)index;break;}
    }
    return true;
}
static bool shortcut_number(const MwOriginalRoadNetwork *n,const MwOriginalRoadRoute *r,unsigned *out){
    *out=255;if(!r->valid)return true;
    unsigned index=r->segment;const unsigned char *s=road_segment(n,index);if(!s)return false;
    if(be16(s+10)&1u){
        int other;if(!attached_directional(n,be16(s+r->node_index*2),r->segment,&other))return false;
        if(other<0||!(be16(road_segment(n,(unsigned)other)+10)&0x80))
            if(!attached_directional(n,be16(s+(r->node_index^1)*2),r->segment,&other))return false;
        if(other<0)return true;
        s=road_segment(n,(unsigned)other);
    }
    if(be16(s+10)&0x80){int id=(int16_t)be16(s+6);if(id==-1)return true;if(id<0||(unsigned)id>=n->road_count||!n->roads)return false;*out=n->roads[(unsigned)id*8+4];}
    return true;
}
static float road_random(uint32_t *seed,float limit){
    uint32_t old=*seed,x=old^0x1d872b41u,t=x^(x>>5);*seed=t^(x^(t<<27));
    return f32(limit*f32(f32((float)(old%0x7fffffffu))*4.656612873077393e-10f));
}
static bool shortcut_decision(const MwOriginalRoadNetwork *n,const MwOriginalRoadRoute *r,MwOriginalRoadRouteWorld *w,unsigned number,uint32_t *checked,uint32_t *selected,bool *result){
    *result=true;if(number==255)return true;
    if(r->path_type==4){unsigned current;if(!shortcut_number(n,r,&current))return false;*result=number==current;return true;}
    if(r->path_type!=2)return true;
    uint32_t mask=number<32?1u<<number:0;
    if(*checked&mask){*result=!!(*selected&mask);return true;}
    if(!w->race_parameters_present)return true;
    float minimum,maximum;
    if(!w->shortcut_attributes||!w->shortcut_attributes(w->context,number,&minimum,&maximum)||!isfinite(minimum)||!isfinite(maximum))return false;
    if(minimum>1)minimum=f32(minimum*.009999999776482582f);
    if(maximum>1)maximum=f32(maximum*.009999999776482582f);
    float chance=fmaf(r->shortcut_skill,f32(maximum-minimum),minimum);
    *result=road_random(&w->random_seed,1)<chance;
    if(*result)*selected|=mask;
    *checked|=mask;return true;
}
bool mw_original_road_next_offset(const MwOriginalRoadNetwork *n,MwOriginalRoadRoute *state,MwOriginalRoadRouteWorld *world,const float direction[3],MwOriginalRoadChoice *out){
    if(!n||!state||!world||!direction||!out||!n->nodes||!n->segments||!n->profiles||n->segment_stride<22||state->node_index>1||state->nav_type>3||state->path_type>6||state->lane_type>=8||state->path_count>510||!finite_vector(direction,3)||!isfinite(state->lane_offset)||!isfinite(state->vehicle_half_width)||!isfinite(state->shortcut_skill))return false;
    MwOriginalRoadRoute r=*state;MwOriginalRoadRouteWorld w=*world;
    const unsigned char *current=road_segment(n,r.segment);if(!current)return false;
    unsigned junction=be16(current+r.node_index*2);const unsigned char *node=road_node(n,junction);if(!node||node[16]>7)return false;
    MwOriginalRoadChoice choice={r.segment,r.node_index,true,r.lane_offset};bool path_ended=false;
    if(r.nav_type==3){
        bool found=false;
        if(r.path_segments){
            unsigned at=0;while(at<r.path_count&&r.path_segments[at]!=r.segment)at++;
            if(++at<r.path_count){
                unsigned candidate=r.path_segments[at];const unsigned char *s=road_segment(n,candidate);if(!s)return false;
                bool first=be16(s)==junction,second=be16(s+2)==junction;
                if(!first&&!second){choice.node_index^=1;choice.continuous=false;}
                else{choice.node_index=(uint8_t)first;choice.segment=(uint16_t)candidate;}
                found=true;
            }else path_ended=true;
        }
        if(!found){
            if(r.path_type==3){*out=choice;return true;}
            r.nav_type=2;
        }
    }
    if(r.nav_type==2){
        float desired[3];memcpy(desired,direction,12);unit(desired);
        int attached;if(!attached_directional(n,junction,r.segment,&attached))return false;
        if(node[16]<=1||(attached<0&&(be16(current+10)&1u))){choice.node_index^=1;choice.continuous=false;}
        else if(attached>=0){const unsigned char *s=road_segment(n,(unsigned)attached);choice.segment=(uint16_t)be16(s+8);choice.node_index=(uint8_t)(be16(s)==junction);}
        else{
            uint32_t checked=0,selected=0;unsigned number;
            if(!shortcut_number(n,&r,&number))return false;
            if(number!=255){uint32_t mask=number<32?1u<<number:0;checked|=mask;selected|=mask;}
            float best=2,aim=w.random_direction_enabled?road_random(&w.random_seed,1):1;
            bool restricted=r.path_type!=0&&r.path_type!=5;
            bool forbid_other=r.path_type==2||r.path_type==4||r.path_type==3||r.path_type==6;
            for(unsigned i=0;i<node[16];i++){
                unsigned candidate=be16(node+18+i*2);if(candidate==r.segment)continue;
                unsigned walk=candidate,at_node=junction,steps=0;float cost=0,remaining=100;bool accepted=true;
                for(;;){
                    const unsigned char *s=road_segment(n,walk);if(!s)return false;
                    unsigned flags=be16(s+10);bool first=be16(s)==at_node;
                    if((restricted||forbid_other)&&((flags&0x1000)||(forbid_other&&(flags&0x2000)))){accepted=false;break;}
                    if(r.race_filter&&(!(flags&0x8000)|| (!!(flags&4)!=first))){accepted=false;break;}
                    if(r.traffic_filter&&(flags&2)){accepted=false;break;}
                    if(r.cop_filter&&(!!(flags&2)!=!!(flags&0x20))){accepted=false;break;}
                    if(flags&0x80){
                        int id=(int16_t)be16(s+6);if(id<0||(unsigned)id>=n->road_count||!n->roads)return false;
                        bool admit;if(!shortcut_decision(n,&r,&w,n->roads[(unsigned)id*8+4],&checked,&selected,&admit))return false;
                        if(!admit){accepted=false;break;}
                    }
                    const unsigned char *a=road_node(n,be16(s)),*b=road_node(n,be16(s+2));if(!a||!b)return false;
                    float forward[3];for(unsigned j=0;j<3;j++)forward[j]=f32(befloat(b+j*4)-befloat(a+j*4));unit(forward);
                    if(!first)for(unsigned j=0;j<3;j++)forward[j]=-forward[j];
                    unit(forward);
                    float dot=fmaf(forward[2],desired[2],f32(f32(forward[0]*desired[0])+f32(forward[1]*desired[1])));
                    float error=fabsf(f32(dot-aim));if(error>cost)cost=error;
                    if(cost>=best){accepted=false;break;}
                    remaining=f32(remaining-f32((float)be16(s+4)*.015259021893143654f));
                    if(steps>0&&remaining<=0)break;
                    unsigned opposite=be16(s+(first?2:0));int next;
                    if(!attached_directional(n,opposite,be16(s+8),&next))return false;
                    if(next<0){if(!steps)accepted=false;break;}
                    const unsigned char *next_segment=road_segment(n,(unsigned)next);
                    if(be16(next_segment)!=opposite&&(be16(next_segment+10)&0x40)){accepted=false;break;}
                    if(path_ended)break;
                    steps++;walk=(unsigned)next;at_node=opposite;if(steps>19)break;
                }
                if(accepted&&cost<best){best=cost;choice.segment=(uint16_t)candidate;choice.node_index=(uint8_t)(be16(road_segment(n,candidate))==junction);}
            }
            if(choice.segment==r.segment){choice.node_index^=1;choice.continuous=false;}
        }
    }
    MwOriginalRoadBoundContext context;
    if(!road_context(n,&r,choice.segment,choice.node_index,&context)||!mw_original_road_snap_lane(&context,r.lane_offset,&choice.lane_offset))return false;
    *state=r;*world=w;*out=choice;return true;
}
static bool road_bounds_controls(MwOriginalRoadGeometry *g,const MwOriginalRoadBoundContext *c,bool both,float offset){
    if(!mw_original_road_set_bound(g,c,offset,false))return false;
    if(both&&!mw_original_road_set_bound(g,c,offset,true))return false;
    return mw_original_road_set_control(g,c,true)&&mw_original_road_set_control(g,c,false)&&
        mw_original_road_rebuild(g,(uint16_t)be16(c->segment+10));
}
bool mw_original_road_private_advance(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,MwOriginalRoadRouteWorld *world,float distance,const float direction[3]){
    if(!n||!state||!world||!direction||!isfinite(distance)||!finite_vector(direction,3)||
       (state->route.nav_type!=2&&state->route.nav_type!=3)||!isfinite(state->geometry.parameter))return false;
    MwOriginalRoadNav next=*state;MwOriginalRoadRouteWorld w=*world;
    for(;;){
        MwOriginalRoadGeometry *g=&next.geometry;MwOriginalRoadRoute *r=&next.route;
        MwOriginalRoadBoundContext c;if(!road_context(n,r,r->segment,r->node_index,&c))return false;
        float chord[3];for(unsigned i=0;i<3;i++)chord[i]=f32(g->bounds[0].start[i]-g->bounds[0].end[i]);
        float length=mw_gekko_sqrt_newton1(squared(chord));if(length<.01f)length=.01f;
        float increment=f32(distance/length),end=f32(g->parameter+increment);bool changed;
        if(end<=1){
            g->parameter=end<0?0:end;
            if(!mw_original_road_lane_change(g,distance,&changed))return false;
            r->lane_offset=g->lane_offset;
            if(changed&&!road_bounds_controls(g,&c,true,g->lane_offset))return false;
            if(!mw_original_road_evaluate(g,(uint16_t)be16(c.segment+10)))return false;
            break;
        }
        float old_parameter=g->parameter;
        if(!mw_original_road_lane_change(g,f32(f32(1-old_parameter)*length),&changed))return false;
        r->lane_offset=g->lane_offset;
        unsigned old_segment=r->segment,old_node=r->node_index;
        float desired[3];memcpy(desired,direction,12);
        if(r->nav_type==2&&mw_gekko_sqrt_newton1(squared(direction))==0){
            unsigned at=r->node_index?16:19;float scale=r->node_index?-.007874015718698502f:.007874015718698502f;
            for(unsigned i=0;i<3;i++){desired[i]=f32((float)(int8_t)c.segment[at+i]*scale);if(!r->node_index)desired[i]=-desired[i];}
        }
        MwOriginalRoadChoice choice;
        if(!mw_original_road_next_offset(n,r,&w,desired,&choice))return false;
        r->segment=choice.segment;r->node_index=choice.node_index;
        if(r->segment==old_segment&&r->node_index==old_node)next.dead_end=true;
        if(!road_context(n,r,r->segment,r->node_index,&c))return false;
        if(choice.continuous){
            unsigned count=g->cookie_trail?3:1;
            for(unsigned i=0;i<count;i++)memcpy(g->bounds[i].start,g->bounds[i].end,12);
            if(!road_bounds_controls(g,&c,false,choice.lane_offset))return false;
            g->from_lane_offset=g->lane_offset=g->to_lane_offset=choice.lane_offset;r->lane_offset=choice.lane_offset;
        }else if(!road_bounds_controls(g,&c,true,g->lane_offset))return false;
        memcpy(g->position[0],g->bounds[0].start,12);g->parameter=0;
        float remainder=f32(f32(increment-f32(1-old_parameter))*length);
        if(!isfinite(remainder)||(remainder>=distance&&old_parameter<1))return false;
        distance=remainder;
    }
    *state=next;*world=w;return true;
}
bool mw_original_road_cookie_update(const MwOriginalRoadNav *nav,MwOriginalRoadCookies *state,float spacing){
    if(!nav||!state||!isfinite(spacing)||state->count>32||state->cursor<-1||state->cursor>=32||(!state->count&&state->cursor!=-1))return false;
    if(!nav->route.valid||!nav->geometry.cookie_trail||!state->present)return true;
    const MwOriginalRoadGeometry *g=&nav->geometry;
    for(unsigned i=0;i<3;i++)if(!finite_vector(g->position[i],3))return false;
    if(!isfinite(g->parameter)||!isfinite(g->curvature))return false;
    MwOriginalRoadCookies next=*state;unsigned old_count=state->count;float length=0;
    if(old_count){
        if(state->cursor<0)return false;
        const MwOriginalRoadCookie *last=state->records+state->cursor;
        float delta[3];for(unsigned i=0;i<3;i++)delta[i]=f32(g->position[0][i]-last->centre[i]);
        length=mw_gekko_sqrt_newton1(squared(delta));if(length<spacing)return true;
        float dot=fmaf(delta[0],last->forward[0],f32(delta[2]*last->forward[1]));
        if(dot<-.9900000095367432f){next.count=0;next.cursor=-1;next.navigation_index=0;}
    }
    MwOriginalRoadCookie cookie={0};cookie.length=length;cookie.curvature=g->curvature;
    memcpy(cookie.centre,g->position[0],12);
    float parameter=g->parameter;if(parameter<0)parameter=0;if(parameter>1)parameter=1;
    cookie.segment_parameter=(uint16_t)f32(parameter*65535);cookie.segment_node=(uint16_t)((nav->route.segment<<1)|(nav->route.node_index&1u));
    float left[2],right[2];
    for(unsigned i=0;i<2;i++){
        unsigned axis=i*2;cookie.left[i]=g->position[1][axis];cookie.right[i]=g->position[2][axis];
        left[i]=f32(cookie.left[i]-cookie.centre[axis]);right[i]=f32(cookie.right[i]-cookie.centre[axis]);
    }
    float x=-f32(right[1]-left[1]),z=f32(right[0]-left[0]);
    float normal_length=mw_gekko_sqrt_newton2(fmaf(x,x,f32(z*z)));
    cookie.forward[0]=normal_length==0?1:f32(x/normal_length);cookie.forward[1]=normal_length==0?0:f32(z/normal_length);
    cookie.left_offset=fmaf(left[0],cookie.forward[1],-f32(cookie.forward[0]*left[1]));
    cookie.right_offset=fmaf(right[0],cookie.forward[1],-f32(cookie.forward[0]*right[1]));
    if(!old_count)next.current=cookie;
    if(next.count==32&&next.navigation_index)next.navigation_index--;
    next.cursor=(next.cursor+1)%32;if(next.count<32)next.count++;
    next.records[next.cursor]=cookie;*state=next;return true;
}
bool mw_original_road_advance(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,MwOriginalRoadCookies *cookies,MwOriginalRoadRouteWorld *world,float distance,const float direction[3],float spacing_source){
    if(!n||!state||!cookies||!world||!direction||!isfinite(distance)||!isfinite(spacing_source))return false;
    if(!state->route.valid)return true;
    MwOriginalRoadNav next=*state;MwOriginalRoadCookies trail=*cookies;MwOriginalRoadRouteWorld w=*world;
    float spacing=3;
    if(spacing_source>0){spacing=f32(spacing_source*.03846153989434242f);if(spacing>3)spacing=3;if(spacing<1)spacing=1;}
    if(next.geometry.cookie_trail&&trail.present){
        float maximum=f32(spacing*1.100000023841858f);
        while(distance>0){
            float step=distance<maximum?distance:maximum;
            if(!mw_original_road_private_advance(n,&next,&w,step,direction))return false;
            float remaining=f32(distance-step);if(remaining>=distance)return false;
            distance=remaining;
            if(!mw_original_road_cookie_update(&next,&trail,spacing))return false;
        }
    }else if(!mw_original_road_private_advance(n,&next,&w,distance,direction))return false;
    *state=next;*cookies=trail;*world=w;return true;
}
static uint32_t nav_le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t nav_crc32(const unsigned char *p,size_t count){uint32_t crc=~0u;while(count--){crc^=*p++;for(unsigned i=0;i<8;i++)crc=(crc>>1)^(0xedb88320u&-(crc&1u));}return ~crc;}
bool mw_original_road_network_open(MwOriginalRoadNetwork *out,const void *data,size_t size){
    if(!out||!data||size<128||size>UINT32_MAX)return false;
    const unsigned char *p=data;
    if(memcmp(p,"NRN1",4)||nav_le32(p+4)!=1||nav_le32(p+8)!=size||nav_le32(p+12)!=nav_crc32(p+64,size-64)||nav_le32(p+52)||nav_le32(p+56)||nav_le32(p+60))return false;
    uint32_t counts[5],offsets[5],strides[5]={32,22,64,8,64};
    for(unsigned i=0;i<4;i++){counts[i]=nav_le32(p+16+i*4);offsets[i]=nav_le32(p+32+i*4);if(!counts[i]||counts[i]>32767)return false;}
    counts[4]=1;offsets[4]=nav_le32(p+48);size_t end=64;
    for(unsigned i=0;i<5;i++){
        if(offsets[i]!=(end+15u)/16u*16u||offsets[i]>size||counts[i]>(size-offsets[i])/strides[i])return false;
        for(size_t j=end;j<offsets[i];j++)if(p[j])return false;
        end=offsets[i]+(size_t)counts[i]*strides[i];
    }
    if(end!=size)return false;
    for(unsigned i=0;i<64;i++)if(p[offsets[4]+i])return false;
    MwOriginalRoadNetwork n={p+offsets[0],p+offsets[1],p+offsets[2],p+offsets[3],counts[0],counts[1],counts[2],counts[3],22,p+offsets[4]};
    for(unsigned i=0;i<n.node_count;i++){
        const unsigned char *node=road_node(&n,i);int profile=(int16_t)be16(node+14);
        if(be16(node+12)!=i||node[16]<1||node[16]>7||(profile>=0&&(unsigned)profile>=n.profile_count))return false;
        for(unsigned j=0;j<3;j++)if(!isfinite(befloat(node+j*4)))return false;
        for(unsigned j=0;j<node[16];j++){
            unsigned segment=be16(node+18+j*2);const unsigned char *s=road_segment(&n,segment);if(!s||(be16(s)!=i&&be16(s+2)!=i))return false;
            for(unsigned k=0;k<j;k++)if(be16(node+18+k*2)==segment)return false;
        }
    }
    for(unsigned i=0;i<n.segment_count;i++){
        const unsigned char *s=road_segment(&n,i);unsigned a=be16(s),b=be16(s+2);int road=(int16_t)be16(s+6);
        if(be16(s+8)!=i||a>=n.node_count||b>=n.node_count||a==b||(road>=0&&(unsigned)road>=n.road_count))return false;
        for(unsigned j=0;j<2;j++){
            const unsigned char *node=road_node(&n,j?b:a);bool found=false;
            for(unsigned k=0;k<node[16];k++)if(be16(node+18+k*2)==i)found=true;
            if(!found)return false;
        }
    }
    for(unsigned i=0;i<n.profile_count;i++){const unsigned char *profile=n.profiles+i*64;if(profile[0]>15||profile[1]>profile[0])return false;}
    *out=n;return true;
}
bool mw_original_road_construct(MwOriginalRoadNav *nav,MwOriginalRoadCookies *cookies){
    if(!nav||!cookies)return false;
    MwOriginalRoadNav n={0};n.route.path_type=1;n.route.vehicle_half_width=1;
    MwOriginalRoadCookies c={.cursor=-1};*nav=n;*cookies=c;return true;
}
bool mw_original_road_init_from(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *destination,MwOriginalRoadCookies *cookies,const MwOriginalRoadNav *source,bool reverse){
    if(!n||!destination||!cookies||!source)return false;
    if(destination==source)return true;
    MwOriginalRoadNav next=*destination;MwOriginalRoadCookies trail=*cookies;
    next.route.segment=source->route.segment;next.route.node_index=source->route.node_index;
    next.geometry.parameter=source->geometry.parameter;
    next.lane_index=next.to_lane_index=source->lane_index;
    next.geometry.from_lane_offset=next.geometry.lane_offset=next.geometry.to_lane_offset=source->geometry.lane_offset;
    next.route.lane_offset=next.geometry.lane_offset;next.route.valid=source->route.valid;
    if(reverse){next.route.node_index^=1;next.geometry.parameter=f32(1-next.geometry.parameter);}
    MwOriginalRoadBoundContext c;
    if(!road_context(n,&next.route,next.route.segment,next.route.node_index,&c)||
       !road_bounds_controls(&next.geometry,&c,true,next.geometry.lane_offset)||
       !mw_original_road_evaluate(&next.geometry,(uint16_t)be16(c.segment+10)))return false;
    trail.navigation_index=0;
    if(trail.present){trail.count=0;trail.cursor=-1;}
    if(!mw_original_road_cookie_update(&next,&trail,3))return false;
    *destination=next;*cookies=trail;return true;
}
bool mw_original_road_change_lanes(const MwOriginalRoadNetwork *n,MwOriginalRoadNav *state,float offset,float distance){
    if(!n||!state||!isfinite(offset)||!isfinite(distance))return false;
    MwOriginalRoadNav next=*state;MwOriginalRoadGeometry *g=&next.geometry;
    if(distance>0){
        float previous=g->to_lane_offset;if(!isfinite(previous))return false;
        g->change_increment=0;g->from_lane_offset=previous;g->to_lane_offset=offset;g->change_distance=distance;g->lane_offset=previous;
    }else if(g->lane_offset!=offset){
        g->change_distance=0;g->lane_offset=g->to_lane_offset=g->from_lane_offset=offset;
        MwOriginalRoadBoundContext c;if(!road_context(n,&next.route,next.route.segment,next.route.node_index,&c))return false;
        unsigned flags=be16(c.segment+10);
        if((flags&1)&&next.route.lane_type!=6){
            if(!mw_original_road_set_bound(g,&c,offset,false)||!mw_original_road_set_control(g,&c,false)||!mw_original_road_rebuild(g,(uint16_t)flags))return false;
        }else if(!road_bounds_controls(g,&c,true,offset))return false;
        if(!mw_original_road_evaluate(g,(uint16_t)flags))return false;
    }
    next.route.lane_offset=g->lane_offset;*state=next;return true;
}
