#include "mw_feng_scroller.h"
#include <math.h>
#include <string.h>
static float f32(float v){volatile float r=v;return r;}
static bool valid(const MwFengScroller*s){
    return s&&s->choice_count&&s->choice_count<=MW_FENG_SCROLLER_MAX_SLOTS-4&&s->selected<s->choice_count&&
        isfinite(s->center_x)&&isfinite(s->center_y)&&isfinite(s->width)&&s->width>3&&isfinite(s->spacing)&&
        isfinite(s->fade)&&isfinite(s->fade_max)&&s->fade_max>0&&s->fade>=0&&s->fade<=s->fade_max&&isfinite(s->offset.value);
}
bool mw_feng_scroller_init(MwFengScroller*out,float x,float y,const float*w,const float*h,uint32_t count,uint32_t selected){
    if(!out||!w||!h||!count||count>MW_FENG_SCROLLER_MAX_SLOTS-4||selected>=count||!isfinite(x)||!isfinite(y))return false;
    MwFengScroller s;memset(&s,0,sizeof s);s.center_x=x;s.center_y=y;s.width=350;s.spacing=-5;s.fade_max=9;s.idle_color=0xffffffffu;s.fade_color=0x00ffffffu;s.choice_count=count;s.selected=selected;s.changed=true;s.fading_in=true;s.allow_color=true;s.offset.duration=.2f;s.offset.mode=0;
    float at=0;
    for(uint32_t i=0;i<count+4;i++){
        if(!isfinite(w[i])||!isfinite(h[i])||w[i]<=0||h[i]<=0||w[i]>32767||h[i]>32767)return false;
        s.slots[i]=(MwFengScrollerSlot){at,w[i],h[i],false};at=f32(at+f32(w[i]+s.spacing));if(!isfinite(at))return false;
    }
    s.offset.value=s.offset.target=-s.slots[selected+2].relative_x;*out=s;return true;
}
bool mw_feng_scroller_select(MwFengScroller*s,uint32_t index){
    if(!valid(s)||index>=s->choice_count||index==s->selected||s->slots[index+2].grey)return false;
    s->selected=index;s->changed=true;return true;
}
bool mw_feng_scroller_move(MwFengScroller*s,int direction){
    if(!valid(s)||(direction!=-1&&direction!=1))return false;
    uint32_t next=s->selected;
    if(direction<0){while(next>0){next--;if(!s->slots[next+2].grey)break;}}
    else {while(next+1<s->choice_count){next++;if(!s->slots[next+2].grey)break;}}
    return mw_feng_scroller_select(s,next);
}
bool mw_feng_scroller_set_grey(MwFengScroller*s,uint32_t index,bool grey){if(!valid(s)||index>=s->choice_count)return false;s->slots[index+2].grey=grey;return true;}
bool mw_feng_scroller_fade(MwFengScroller*s,bool in){
    if(!valid(s))return false;
    s->fading_in=in;s->fading_out=!in;s->fade=in?0:s->fade_max;if(in)s->delay=false;return true;
}
static float scale_at(float x,float center,float width){
    float half=f32(width*.5f),low=f32(center-half),high=f32(center+half);
    if(x<low||x>high)return 0;
    if(x>=low&&x<f32(center-1.5f))return f32(f32(x-low)/half);
    if(x<=high&&x>f32(center+1.5f))return f32(f32(high-x)/half);
    return 1;
}
static uint32_t color(uint32_t idle,uint32_t fade,float scale,bool grey){
    uint32_t result=0;float inverse=f32(1-scale);
    for(unsigned i=0;i<4;i++){
        unsigned shift=24-i*8;float a=(float)((idle>>shift)&255),b=(float)((fade>>shift)&255);
        float mix=fmaf(a,scale,f32(b*inverse));uint32_t channel=(uint32_t)(int32_t)mix&255;
        if(!i&&grey)channel=150;
        result|=channel<<shift;
    }
    return result;
}
bool mw_feng_scroller_pose(const MwFengScroller*s,uint32_t index,MwFengScrollerPose*out){
    if(!valid(s)||!out||index>=s->choice_count+4)return false;
    const MwFengScrollerSlot *slot=s->slots+index;
    if(!isfinite(slot->relative_x)||!isfinite(slot->width)||!isfinite(slot->height)||slot->width<=0||slot->height<=0)return false;
    MwFengScrollerPose p;memset(&p,0,sizeof p);
    float x=f32(s->center_x+f32(s->offset.value+slot->relative_x));float scale=scale_at(x,s->center_x,s->width),inverse=f32(1-scale);
    float correction=f32(f32(slot->width*inverse)*inverse);
    if(x<s->center_x)x=fmaf(correction,inverse,x);else x=f32(x-f32(correction*inverse));
    p.visible=!(x<f32(s->center_x-f32(s->width*.5f))||x>f32(s->center_x+f32(s->width*.5f)));
    if(s->fading_in||s->fading_out)scale=f32(scale*f32(s->fade/s->fade_max));
    p.scale=scale;p.width=f32(slot->width*scale);p.height=f32(slot->height*scale);
    float original_top=f32(s->center_y-f32(slot->height*.5f));
    p.top_left_y=fmaf(f32(slot->height-p.height),.5f,original_top);
    /* PositionOption gets top-left after scaling, then sets it again. Keep
     * those source-rounded steps rather than assuming exact cancellation. */
    p.center_x=fmaf(p.width,.5f,f32(x-f32(p.width*.5f)));
    p.center_y=fmaf(p.height,.5f,p.top_left_y);
    if(s->allow_color){p.color_argb=color(s->idle_color,s->fade_color,scale,slot->grey);p.color_valid=true;}
    if(!isfinite(p.center_x)||!isfinite(p.center_y)||!isfinite(p.width)||!isfinite(p.height)||!isfinite(p.scale))return false;
    *out=p;return true;
}
bool mw_feng_scroller_frame(MwFengScroller*state,float seconds,MwFengScrollerPose*out,size_t capacity){
    if(!valid(state)||!out||capacity<state->choice_count+4||!isfinite(seconds)||seconds<0||seconds>1)return false;
    if(state->delay)return true;
    MwFengScroller s=*state;MwFengScrollerPose poses[MW_FENG_SCROLLER_MAX_SLOTS];
    if(s.changed){s.changed=false;if(!mw_original_camera_cubic_target(&s.offset,-s.slots[s.selected+2].relative_x))return false;}
    for(uint32_t i=0;i<s.choice_count+4;i++)if(!mw_feng_scroller_pose(&s,i,poses+i))return false;
    if(s.fading_in){s.fade=f32(s.fade+1);if(s.fade>=s.fade_max){s.fade=s.fade_max;s.fading_in=false;}}
    else if(s.fading_out){s.fade=f32(s.fade-1);if(s.fade<=0)s.fade=0;}
    if(!mw_original_camera_cubic_step(&s.offset,seconds,0,0))return false;
    memcpy(out,poses,(s.choice_count+4)*sizeof *out);*state=s;return true;
}
