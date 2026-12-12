#include "mw_original_ai_session.h"
#include <string.h>
static bool prepare(void *context,const MwVehicleRuntimeParams *params,
 const MwVehicleRuntimeState *state,const MwVehicleSourceContext *owner,
 const MwVehicleRuntimeInput *input,MwVehicleRuntimeInput *out){
 MwOriginalAISession *a=context;if(!a||!a->bound||a->prepared)return false;
 MwOriginalRaceAISteeringInput observation={0};bool staging=false;
 if(!a->observe(a->context,state,owner,input,&observation,&staging)||
    observation.seconds!=input->seconds||
    !mw_original_ai_physics_prepare(a->driver,&observation,staging,owner,params,state,input,&a->trial))return false;
 a->prepared=true;a->normalized=false;*out=a->trial.input;return true;
}
static bool bind(void *context,const MwVehicleSourceContext *owner,
 const MwVehicleRuntimeState *state,MwVehicleRuntimeProduced *out){
 MwOriginalAISession *a=context;
 if(!a||!a->prepared||a->normalized||!mw_original_ai_physics_bind(&a->trial,owner,state,out))return false;
 a->normalized=true;return true;
}
static void commit(void *context,const MwVehicleRuntimeState *state,const MwVehicleRuntimeOutput *out){
 (void)state;(void)out;MwOriginalAISession *a=context;
 if(a&&a->prepared&&a->normalized)*a->driver=a->trial.next_driver;
 if(a){memset(&a->trial,0,sizeof(a->trial));a->prepared=a->normalized=false;}
}
static void abort_behavior(void *context){
 MwOriginalAISession *a=context;
 if(a){memset(&a->trial,0,sizeof(a->trial));a->prepared=a->normalized=false;}
}
bool mw_original_ai_session_bind(MwOriginalAISession *a,MwDrivingSession *s,
 MwOriginalRaceAIDriverState *driver,MwOriginalAIObservation observe,void *context){
 if(!a||a->bound||!s||!s->opened||!driver||!observe||s->behavior.prepare||
    s->committed.source.input_player_behavior_present||s->committed.source.player_present||
    !s->committed.source.ai_controls_present||
    (s->committed.source.driver_class!=2&&s->committed.source.driver_class!=3))return false;
 MwDrivingSessionBehavior hooks={prepare,bind,commit,abort_behavior,a};
 if(!mw_driving_session_behavior(s,&hooks))return false;
 *a=(MwOriginalAISession){.driver=driver,.observe=observe,.context=context,.bound=true};return true;
}
bool mw_original_ai_session_unbind(MwOriginalAISession *a,MwDrivingSession *s){
 if(!a||!a->bound||!s||s->behavior.context!=a||!mw_driving_session_behavior(s,NULL))return false;
 memset(a,0,sizeof(*a));return true;
}
