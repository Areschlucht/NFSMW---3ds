#include "mw_race_countdown.h"
#include <string.h>
static float f32(float v){volatile float x=v;return x;}
static float elapsed(uint32_t tick,uint32_t previous){
    uint32_t bits=tick-previous;int32_t signed_ticks;
    memcpy(&signed_ticks,&bits,sizeof(signed_ticks));
    return f32(f32((float)signed_ticks)*0.0002500000118743628f);
}
void mw_race_countdown_init(MwRaceCountdown *s){
    if(s)*s=(MwRaceCountdown){.value=-1};
}
bool mw_race_countdown_begin(MwRaceCountdown *s,MwRaceCountdownCommands *out){
    if(!s||!out)return false;
    s->value=4;
    *out=(MwRaceCountdownCommands){.input_lock_present=true,.input_locked=true};
    return true;
}
bool mw_race_countdown_update(MwRaceCountdown *s,uint32_t tick,bool frontend,
    MwRaceCountdownCommands *out){
    if(!s||!out)return false;
    MwRaceCountdownCommands result={0};
    if(!frontend){*out=result;return true;}
    if(tick==0||tick==INT32_MAX){
        result.animation=0x0016a259;s->second_tick=0;*out=result;return true;
    }
    bool advance=s->value==4;
    if(s->value>0&&s->value!=4)advance=elapsed(tick,s->second_tick)>=1.0f;
    else if(s->value==0)advance=elapsed(tick,s->second_tick)>=6.0f;
    if(!advance){*out=result;return true;}
    s->value--;
    if(s->value==-1){
        result.animation=0x0016a259;s->second_tick=0;
    }else if(s->value==0){
        result.animation=0x00000535;result.go_text=true;result.countdown_done=true;
        result.driver_controls_present=true;result.driver_controls_locked=false;
        result.input_lock_present=true;result.input_locked=false;s->second_tick=tick;
    }else{
        if(s->value==3){
            result.animation=0x03c3c2f7;result.start_sound=true;
            result.driver_controls_present=true;result.driver_controls_locked=true;
        }else if(s->value==2)result.animation=0x0000e479;
        else if(s->value==1)result.animation=0x0000ce01;
        result.number_present=true;result.number=s->value;s->second_tick=tick;
    }
    *out=result;return true;
}
bool mw_race_countdown_seconds(const MwRaceCountdown *s,uint32_t tick,float *out){
    if(!s||!out)return false;
    *out=s->value==4?3.0f:s->value<=0?0.0f:f32(f32((float)s->value)-elapsed(tick,s->second_tick));
    return true;
}
