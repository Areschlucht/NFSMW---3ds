#include "mw_ai_adaptive_pid.h"
#include <math.h>
#include <string.h>
static float f32(float x){volatile float y=x;return y;}
static float clamp(float x,float lo,float hi){float d=f32(x-lo);float y=d>=0?x:lo;return f32(hi-y)>=0?y:hi;}
static float sign(float x){return x==0?0:x>0?1:-1;}
static bool window_valid(const MwAiPIDWindow *w){
    if(!w->capacity||w->capacity>MW_AI_PID_HISTORY||w->count>w->capacity||
       w->cursor>=w->capacity||w->oldest>=w->capacity||!isfinite(w->window)||w->window<=0||
       !isfinite(w->total)||!isfinite(w->average))return false;
    for(unsigned i=0;i<w->capacity;i++)if(!isfinite(w->values[i])||!isfinite(w->times[i]))return false;
    return true;
}
static bool record(MwAiPIDWindow *w,float value,float time){
    unsigned at=w->cursor;
    if(w->values[at]==0&&w->times[at]==0)w->count++;
    else w->total=f32(w->total-w->values[at]);
    w->total=f32(w->total+value);w->values[at]=value;w->times[at]=time;
    unsigned visited=0;
    while(f32(time-w->times[w->oldest])>w->window){
        if(++visited>w->capacity)return false;
        if(w->times[w->oldest]>0){
            w->total=f32(w->total-w->values[w->oldest]);w->values[w->oldest]=0;w->times[w->oldest]=0;
            if(!w->count)return false;
            w->count--;
        }
        if(++w->oldest>=w->capacity)w->oldest=0;
    }
    if(!w->count||w->count>w->capacity)return false;
    w->average=f32(w->total/(float)w->count);
    if(++w->cursor>=w->capacity)w->cursor=0;
    return window_valid(w);
}
bool mw_ai_pid_construct(MwAiAdaptivePID *out,uint32_t rule,float window){
    if(!out||!isfinite(window)||window<=0)return false;
    float slots=fmaf(window,45.0f,.5f);
    if(!isfinite(slots)||slots<1||slots>=MW_AI_PID_HISTORY+1.0f)return false;
    MwAiAdaptivePID state={0};state.parameters.adaptation_rule=rule;
    state.parameters.time_slice=.20000000298023224f;state.parameters.alpha=1;
    for(unsigned i=0;i<3;i++){
        state.parameters.term_clamp[i][0]=-99999;state.parameters.term_clamp[i][1]=99999;
        state.parameters.coefficient_clamp[i][1]=1;
        state.parameters.threshold[i]=.009999999776482582f;state.parameters.gain[i]=4.999999873689376e-5f;
        state.coefficient_derivative[i].capacity=(uint32_t)slots;state.coefficient_derivative[i].window=window;
    }
    state.model_error_derivative.capacity=(uint32_t)slots;state.model_error_derivative.window=window;
    *out=state;return true;
}
static bool valid(const MwAiAdaptivePID *s){
    const MwAiPIDParameters *p=&s->parameters;
    if(!isfinite(p->time_slice)||p->time_slice<=0||!isfinite(p->alpha)||!isfinite(s->model_error)||
       !window_valid(&s->model_error_derivative))return false;
    for(unsigned i=0;i<3;i++)if(!isfinite(p->term_clamp[i][0])||!isfinite(p->term_clamp[i][1])||
       p->term_clamp[i][0]>p->term_clamp[i][1]||!isfinite(p->coefficient_clamp[i][0])||
       !isfinite(p->coefficient_clamp[i][1])||p->coefficient_clamp[i][0]>p->coefficient_clamp[i][1]||
       !isfinite(p->threshold[i])||!isfinite(p->gain[i])||!isfinite(s->coefficient[i])||
       !isfinite(s->terms[i])||!window_valid(&s->coefficient_derivative[i]))return false;
    return true;
}
static float sensitivity(const MwAiAdaptivePID *s,float derivative){
    float model=s->model_error_derivative.average;
    if(fabsf(derivative)>9.999999717180685e-10f)return clamp(f32(model/derivative),-1000,1000);
    if(fabsf(model)<=.0010000000474974513f)return 0;
    return model>0?1:-1;
}
static float derivative(const MwAiAdaptivePID *s,unsigned term,float error,float external){
    const MwAiPIDParameters *p=&s->parameters;
    float gain=p->gain[term],sens=sensitivity(s,s->coefficient_derivative[term].average);
    switch(p->adaptation_rule){
        case 0:return f32(f32(-gain*error)*sens);
        case 1:return f32(f32(f32(-gain*error)*sens)/fmaf(sens,sens,p->alpha));
        case 2:return f32(f32(-gain*sign(error))*sens);
        case 3:return f32(f32(-gain*error)*sign(sens));
        case 4:return f32(f32(-gain*sign(error))*sign(sens));
        case 5:return f32(f32(-gain*external)*error);
        default:return 0;
    }
}
bool mw_ai_pid_update_base(MwAiAdaptivePID *state,float error,float seconds,float external,int32_t tick){
    if(!state||!valid(state)||!isfinite(error)||!isfinite(seconds)||!isfinite(external))return false;
    MwAiAdaptivePID s=*state;float clock=f32(f32((float)tick)*.0002500000118743628f);
    float index=f32(clock/s.parameters.time_slice);
    if(!isfinite(index)||index<0||index>=2147483648.0f)return false;
    unsigned selected=(uint32_t)index%3;float change=0;
    if(fabsf(s.terms[selected])>=s.parameters.threshold[selected]){
        change=derivative(&s,selected,error,external);
        float coefficient=fmaf(change,seconds,s.coefficient[selected]);
        s.coefficient[selected]=clamp(coefficient,s.parameters.coefficient_clamp[selected][0],s.parameters.coefficient_clamp[selected][1]);
        if(!isfinite(change)||!isfinite(s.coefficient[selected]))return false;
    }
    if(!record(&s.coefficient_derivative[selected],change,clock))return false;
    for(unsigned i=0;i<3;i++)if(i!=selected&&!record(&s.coefficient_derivative[i],0,clock))return false;
    float divisor=seconds>=.0010000000474974513f?seconds:.0010000000474974513f;
    float model_derivative=f32(f32(error-s.model_error)/divisor);
    if(!isfinite(model_derivative)||!record(&s.model_error_derivative,model_derivative,clock))return false;
    s.model_error=error;*state=s;return true;
}
bool mw_ai_pid_update(MwAiAdaptivePID *state,float setpoint,float measurement,float seconds,float external,int32_t tick){
    if(!isfinite(setpoint)||!isfinite(measurement))return false;
    return mw_ai_pid_update_base(state,f32(measurement-setpoint),seconds,external,tick);
}
bool mw_ai_pid_output(const MwAiAdaptivePID *s,float *out){
    if(!s||!out||!valid(s))return false;
    float terms[3];for(unsigned i=0;i<3;i++)terms[i]=clamp(s->terms[i],s->parameters.term_clamp[i][0],s->parameters.term_clamp[i][1]);
    float result=fmaf(s->coefficient[0],terms[0],f32(s->coefficient[1]*terms[1]));
    result=fmaf(s->coefficient[2],terms[2],result);if(!isfinite(result))return false;
    *out=result;return true;
}
/* Original scalar sqrtf8031D704 positive-normal integer path. The asin caller
   only reaches this for representable (1-|x|)/2 in(0,.25], so no fabricated
   reciprocal-root lookup, hardware estimate or subnormal path is involved. */
static float source_sqrt(float x){
    uint32_t ix;memcpy(&ix,&x,4);int m=(int)(ix>>23)-127;
    ix=(ix&0x007fffff)|0x00800000;
    if(m&1)ix+=ix;
    m=m>=0?m/2:-((-m+1)/2);ix+=ix;
    uint32_t q=0,s=0,r=0x01000000;
    while(r){uint32_t t=s+r;if(t<=ix){s=t+r;ix-=t;q+=r;}ix+=ix;r>>=1;}
    if(ix)q+=q&1;
    ix=(q>>1)+0x3f000000+((uint32_t)m<<23);float result;memcpy(&result,&ix,4);return result;
}
bool mw_ai_source_asin(float x,float *out){
    if(!out||!isfinite(x)||fabsf(x)>1)return false;
    uint32_t bits;memcpy(&bits,&x,4);uint32_t magnitude=bits&0x7fffffff;
    const float hi=0x1.921fb4p+0f,lo=0x1.4442d0p-24f,quarter=0x1.921fb6p-1f;
    if(magnitude==0x3f800000){*out=fmaf(x,hi,f32(x*lo));return true;}
    if(magnitude<=0x31ffffff){*out=x;return true;}
    float t=magnitude<=0x3effffff?f32(x*x):f32(f32(1-fabsf(x))*.5f);
    float p=fmaf(t,0x1.23de10p-15f,0x1.9efe08p-11f);
    p=fmaf(t,p,-0x1.48228cp-5f);p=fmaf(t,p,0x1.9c1550p-3f);
    p=fmaf(t,p,-0x1.4d6120p-2f);p=fmaf(t,p,0x1.555556p-3f);p=f32(t*p);
    float q=fmaf(t,0x1.3b8c5cp-4f,-0x1.6066c2p-1f);
    q=fmaf(t,q,0x1.02ae5ap+1f);q=fmaf(t,q,-0x1.33a272p+1f);q=fmaf(t,q,1);
    float ratio=f32(p/q);
    if(magnitude<=0x3effffff){*out=fmaf(x,ratio,x);return true;}
    float s=source_sqrt(t),result;
    if(magnitude>0x3f799999){
        float a=fmaf(s,ratio,s);a=f32(a+a);a=f32(a-lo);result=f32(hi-a);
    }else{
        uint32_t sbits;memcpy(&sbits,&s,4);sbits&=0xfffff000;float w;memcpy(&w,&sbits,4);
        float d=f32(f32(t-f32(w*w))/f32(s+w));
        float c=f32(lo-f32(d+d));float a=fmaf(f32(s+s),ratio,-c);
        float b=f32(quarter-f32(w+w));result=f32(quarter-f32(a-b));
    }
    *out=bits&0x80000000?-result:result;return true;
}
