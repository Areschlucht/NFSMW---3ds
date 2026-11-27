#include "mw_ai_adaptive_pid.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void){
    MwAiAdaptivePID state;assert(mw_ai_pid_construct(&state,0,.1f));
    assert(state.coefficient_derivative[0].capacity==5&&state.model_error_derivative.capacity==5);
    /* Source tuning is applied by the owning AI; constructor does not invent
       a nonzero coefficient or adapt below its actual term threshold. */
    state.parameters.time_slice=.1f;
    state.parameters.coefficient_clamp[0][0]=.4f;
    state.parameters.coefficient_clamp[1][0]=.01f;
    state.parameters.coefficient_clamp[2][0]=.1f;
    state.terms[0]=1;state.terms[1]=.5f;state.terms[2]=2;
    assert(mw_ai_pid_update(&state,0,2,.02f,-99999,1));
    assert(state.coefficient[0]==.4f&&state.coefficient[1]==0&&state.coefficient[2]==0);
    assert(mw_ai_pid_update(&state,0,2,.02f,-99999,400));assert(state.coefficient[1]==.01f);
    assert(mw_ai_pid_update(&state,0,2,.02f,-99999,800));assert(state.coefficient[2]==.1f);
    float output;assert(mw_ai_pid_output(&state,&output)&&fabsf(output-.605f)<.000001f);
    MwAiAdaptivePID clone=state;
    assert(mw_ai_pid_update(&state,0,-1,.02f,-99999,900));
    assert(mw_ai_pid_update(&clone,0,-1,.02f,-99999,900));assert(!memcmp(&state,&clone,sizeof(state)));
    assert(mw_ai_pid_update(&state,0,1,.02f,-99999,40000));
    for(unsigned i=0;i<3;i++)assert(state.coefficient_derivative[i].count==1);
    assert(state.model_error_derivative.count==1);
    state.parameters.time_slice=0;clone=state;
    assert(!mw_ai_pid_update(&state,0,1,.02f,-99999,40001)&&!memcmp(&state,&clone,sizeof(state)));
    state.parameters.time_slice=.1f;clone=state;
    assert(!mw_ai_pid_update(&state,0,1,NAN,-99999,40001)&&!memcmp(&state,&clone,sizeof(state)));
    assert(!mw_ai_pid_update(&state,0,1,.02f,-99999,-1)&&!memcmp(&state,&clone,sizeof(state)));
    MwAiAdaptivePID untouched=state;assert(!mw_ai_pid_construct(&state,0,2)&&!memcmp(&state,&untouched,sizeof(state)));
    assert(mw_ai_pid_construct(&state,0,.1f));state.parameters.coefficient_clamp[0][0]=.4f;
    state.terms[0]=.001f;assert(mw_ai_pid_update(&state,0,1,.02f,-99999,1));assert(state.coefficient[0]==0);
    for(int i=-1000;i<=1000;i++){
        float x=(float)i/1000;assert(mw_ai_source_asin(x,&output));assert(fabsf(output-asinf(x))<=.000001f);
    }
    assert(mw_ai_source_asin(-0.0f,&output)&&signbit(output));
    output=123;assert(!mw_ai_source_asin(1.01f,&output)&&output==123);
    assert(!mw_ai_source_asin(NAN,&output)&&output==123);
    puts("adaptive PID owned histories, source term scheduling, thresholds, cloning, atomicity and asin boundaries: PASS");
    return 0;
}
