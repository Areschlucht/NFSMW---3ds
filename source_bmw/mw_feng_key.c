#include "mw_feng_key.h"
#include <math.h>
#include <string.h>
#include <limits.h>

static float f32(float value){volatile float rounded=value;return rounded;}
static float value(uint32_t word){float out;memcpy(&out,&word,4);return out;}
static uint32_t word(float value){uint32_t out;memcpy(&out,&value,4);return out;}
static int32_t signed_word(uint32_t word){int32_t out;memcpy(&out,&word,4);return out;}
static unsigned dimensions(unsigned type)
{return type==1||type==2?1:type==3?2:type==4?3:type==5||type==6?4:0;}
static void compose(const float base[4],const float delta[4],float out[4])
{
    float x=fmaf(delta[1],base[2],-f32(delta[2]*base[1]));
    float y=fmaf(delta[2],base[0],-f32(delta[0]*base[2]));
    float z=fmaf(delta[0],base[1],-f32(delta[1]*base[0]));
    out[0]=f32(x+fmaf(delta[0],base[3],f32(base[0]*delta[3])));
    out[1]=f32(y+fmaf(delta[1],base[3],f32(base[1]*delta[3])));
    out[2]=f32(z+fmaf(delta[2],base[3],f32(base[2]*delta[3])));
    float dot=fmaf(delta[0],base[0],f32(delta[1]*base[1]));
    dot=fmaf(delta[2],base[2],dot);
    out[3]=fmaf(delta[3],base[3],-dot);
}
static bool supplied(MwFengKeyScalar fn,const MwFengKeyMath *math,float input,float *out)
{return fn&&isfinite(input)&&fn(input,out,math->context)&&isfinite(*out);}
static int quaternion(const uint32_t base_words[4],const uint32_t a_words[4],
    const uint32_t b_words[4],float t,const MwFengKeyMath *math,float output[4])
{
    float base[4],a[4],b[4],q[4];
    for(unsigned i=0;i<4;i++){base[i]=value(base_words[i]);a[i]=value(a_words[i]);b[i]=value(b_words[i]);}
    if(t==0||t==1){compose(base,t==0?a:b,output);return MW_FENG_KEY_OK;}
    if(!math)return MW_FENG_KEY_UNSUPPORTED;
    float dot=fmaf(a[0],b[0],f32(a[1]*b[1]));
    dot=fmaf(a[2],b[2],dot);dot=fmaf(a[3],b[3],dot);
    memcpy(q,b,sizeof q);
    if(dot<0){for(unsigned i=0;i<4;i++)q[i]=-q[i];dot=-dot;}
    if(dot<.9990000128746033f){
        float angle,sine,forward,backward;
        if(!supplied(math->arc_cosine,math,dot,&angle)||
           !supplied(math->sine,math,angle,&sine)||sine==0||
           !supplied(math->sine,math,f32(angle*t),&forward)||
           !supplied(math->sine,math,f32(angle*f32(1-t)),&backward))return MW_FENG_KEY_UNSUPPORTED;
        float reciprocal=f32(1/sine);
        for(unsigned i=0;i<4;i++)q[i]=f32(f32(f32(a[i]*backward)+f32(q[i]*forward))*reciprocal);
    }else{
        /* Original near-aligned branch reads the original second key, not
           the sign-adjusted temporary used by the spherical branch. */
        for(unsigned i=0;i<4;i++)q[i]=f32(a[i]+f32(f32(b[i]-a[i])*t));
        float square=fmaf(q[0],q[0],f32(q[1]*q[1]));
        square=fmaf(q[2],q[2],square);square=fmaf(q[3],q[3],square);
        float length;
        if(!supplied(math->square_root,math,square,&length)||length==0)return MW_FENG_KEY_UNSUPPORTED;
        float reciprocal=f32(1/length);
        if(reciprocal>9.999999747378752e-06f){for(unsigned i=0;i<4;i++)q[i]=f32(q[i]*reciprocal);}
        else{q[0]=q[1]=q[2]=0;q[3]=1;}
    }
    compose(base,q,output);return MW_FENG_KEY_OK;
}
static size_t delta_at(const MwFengKeyTrack *track,int32_t time)
{
    size_t index=1;
    while(index+1<track->key_count&&track->keys[index].time_units<time)index++;
    return index;
}
static int interpolate(const MwFengKeyTrack *track,size_t previous,size_t next,
    float t,const MwFengKeyMath *math,uint32_t output[4])
{
    const uint32_t *base=track->keys[0].words,*a=track->keys[previous].words,*b=track->keys[next].words;
    unsigned type=track->parameter_type,n=dimensions(type);
    if(type==5){
        float result[4];int status=quaternion(base,a,b,t,math,result);
        if(status!=MW_FENG_KEY_OK)return status;
        for(unsigned i=0;i<4;i++){if(!isfinite(result[i]))return MW_FENG_KEY_INVALID;output[i]=word(result[i]);}
    }else for(unsigned i=0;i<n;i++){
        if(type==1||type==6){
            uint32_t selected=t==0?a[i]:b[i],sum=base[i]+selected;
            if(t!=0&&t!=1){
                int32_t difference=signed_word(b[i]-a[i]);
                float step=fmaf((float)difference,t,.5f);
                if(!isfinite(step)||step< -2147483648.f||step>=2147483648.f)return MW_FENG_KEY_INVALID;
                sum=base[i]+a[i]+(uint32_t)(int32_t)step;
            }
            output[i]=sum;
        }else{
            float result;
            if(t==0||t==1)result=f32(value(base[i])+value(t==0?a[i]:b[i]));
            else result=fmaf(f32(value(b[i])-value(a[i])),t,f32(value(base[i])+value(a[i])));
            if(!isfinite(result))return MW_FENG_KEY_INVALID;
            output[i]=word(result);
        }
    }
    return MW_FENG_KEY_OK;
}
int mw_feng_key_evaluate(const MwFengKeyTrack *track,int32_t time,
    const MwFengKeyMath *math,uint32_t output[4])
{
    if(!track||!output||!track->keys||!track->key_count||track->key_count>65536||
       track->length_time_units<0||track->length_time_units>0x7fffff||
       time< -0x7fffff||time>0x7fffff)return MW_FENG_KEY_INVALID;
    unsigned n=dimensions(track->parameter_type);
    if(!n)return MW_FENG_KEY_UNSUPPORTED;
    if(track->parameter_size!=n*4)return MW_FENG_KEY_INVALID;
    if(track->interpolation!=0&&track->interpolation!=1&&track->interpolation!=3)return MW_FENG_KEY_UNSUPPORTED;
    unsigned action=track->action&127;
    if(track->interpolation!=0&&action>1)return MW_FENG_KEY_UNSUPPORTED;
    for(size_t k=0;k<track->key_count;k++){
        const MwFengKey *key=track->keys+k;
        if(key->time_units< -0x7fffff||key->time_units>0x7fffff||
           (k>1&&key->time_units<track->keys[k-1].time_units))return MW_FENG_KEY_INVALID;
        if(track->parameter_type>=2&&track->parameter_type<=5)
            for(unsigned i=0;i<n;i++)if(!isfinite(value(key->words[i])))return MW_FENG_KEY_INVALID;
    }
    uint32_t result[4];memcpy(result,output,sizeof result);
    if(track->interpolation==0){
        int32_t query=time<=track->length_time_units?time:track->length_time_units-time;
        size_t selected=query<0||track->key_count==1?0:delta_at(track,query);
        if(time<=track->length_time_units){
            if(selected>1&&track->keys[selected].time_units>time)selected--;
        }else if(selected>0&&selected+1<track->key_count&&track->keys[selected].time_units<time)selected++;
        memcpy(result,track->keys[selected].words,n*4);
    }else if(track->key_count==1){
        memcpy(result,track->keys[0].words,n*4);
    }else{
        size_t next=delta_at(track,time),previous=next;float t=0;
        int32_t start=0,span=0,elapsed=0;
        if(action==0){
            if(next>1&&time<track->keys[next].time_units){
                previous=next-1;start=track->keys[previous].time_units;
                span=track->keys[next].time_units-start;elapsed=time-start;
            }else t=1;
        }else if(track->keys[next].time_units<time){
            previous=next;next=1;start=track->keys[previous].time_units;
            span=track->length_time_units-start+track->keys[next].time_units;
            elapsed=time-start;
        }else if(track->keys[next].time_units!=time){
            if(next>1){
                previous=next-1;start=track->keys[previous].time_units;
                span=track->keys[next].time_units-start;elapsed=time-start;
            }else{
                previous=delta_at(track,track->length_time_units);
                start=track->keys[previous].time_units;
                span=track->length_time_units-start+track->keys[next].time_units;
                elapsed=time+track->length_time_units-start;
            }
        }
        if(span>0)t=f32((float)elapsed/(float)span);
        int status=interpolate(track,previous,next,t,math,result);
        if(status!=MW_FENG_KEY_OK)return status;
    }
    memcpy(output,result,sizeof result);return MW_FENG_KEY_OK;
}
