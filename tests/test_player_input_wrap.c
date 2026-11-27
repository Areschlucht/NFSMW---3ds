#include "mw_original_player_input.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static float f32(float value){volatile float rounded=value;return rounded;}
int main(void){
    MwPlayerSteeringState state;assert(mw_player_steering_init(&state));
    MwPlayerSteeringInput input={.seconds=0.01666666753590107f,.tire_steering=1,.brake=1};
    float time=0,turns=0;
    for(unsigned i=0;i<512;i++){
        input.time=time;input.raw_steering=i<120?0:(i<240?.4f:(i<360?-.4f:0));
        assert(mw_player_steering_step(&state,&input,&turns));
        assert(isfinite(turns)&&state.input_average.capacity==33);
        assert(state.input_average.cursor<33&&state.input_average.oldest<33);
        if(i==33)assert(state.input_average.count==34);
        time=f32(time+input.seconds);
    }
    puts("original steering: zero-clock sentinel/ring wrap retains source byte count34 PASS");
    return 0;
}
