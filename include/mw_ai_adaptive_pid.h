#ifndef MW_AI_ADAPTIVE_PID_H
#define MW_AI_ADAPTIVE_PID_H
#include <stdbool.h>
#include <stdint.h>
/* Native bounded storage. Actual AIVehiclePid uses0.1s ->5 source slots. */
enum {MW_AI_PID_HISTORY=64};
typedef struct {
    float values[MW_AI_PID_HISTORY],times[MW_AI_PID_HISTORY];
    float total,average,window;
    uint32_t capacity,count,cursor,oldest;
} MwAiPIDWindow;
typedef struct {
    float term_clamp[3][2];
    uint32_t adaptation_rule;
    float time_slice,coefficient_clamp[3][2],threshold[3],gain[3],alpha;
} MwAiPIDParameters;
typedef struct {
    MwAiPIDParameters parameters;
    float coefficient[3],model_error;
    MwAiPIDWindow coefficient_derivative[3],model_error_derivative;
    float terms[3]; /* Actual Complicated::CurrentTermValue, supplied by owner. */
} MwAiAdaptivePID;
/* Exact numeric constructors; owns all histories and is safely cloneable.
   Bounded capacity must contain trunc(fma(window,45,0.5)) actual source slots. */
bool mw_ai_pid_construct(MwAiAdaptivePID *,uint32_t adaptation_rule,float window_seconds);
/* Actual signed WorldTimer4000Hz and original dt/external adaptation argument
   are explicit providers. Terms/configuration are actual source owner outputs,
   not native steering gains. Fails atomically on unsupported numeric domains. */
bool mw_ai_pid_update_base(MwAiAdaptivePID *,float model_error,float seconds,
    float external_argument,int32_t source_tick);
bool mw_ai_pid_update(MwAiAdaptivePID *,float setpoint,float measurement,float seconds,
    float external_argument,int32_t source_tick);
bool mw_ai_pid_output(const MwAiAdaptivePID *,float *);
/* Original scalar asinf arithmetic; finite inputs in[-1,1] only. */
bool mw_ai_source_asin(float input,float *output);
#endif
